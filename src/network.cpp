#include "network.h"

#include <ArduinoOTA.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "secrets.h"

namespace {

WiFiClient mqttTransport;
PubSubClient mqttClient(mqttTransport);
app::TemperatureData* mqttTemperatures = nullptr;
uint32_t lastRssiCheckMs = 0;
uint32_t lowRssiCount = 0;
bool otaStarted = false;
uint32_t lastMqttReconnectMs = 0;
bool mqttTemperatureChanged = false;

bool parseTemperature(const uint8_t* payload, unsigned int length, float& value) {
  if (length == 0 || length >= 32) {
    return false;
  }
  char text[32];
  memcpy(text, payload, length);
  text[length] = '\0';
  char* end = nullptr;
  value = strtof(text, &end);
  if (end == text || !std::isfinite(value)) {
    return false;
  }
  while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') {
    ++end;
  }
  return *end == '\0';
}

void parseYearValues(const uint8_t* payload, unsigned int length, float* values) {
  char text[192];
  if (length == 0 || length >= sizeof(text)) {
    return;
  }
  memcpy(text, payload, length);
  text[length] = '\0';

  char* cursor = text;
  for (uint8_t index = 0; index < 12 && cursor != nullptr; ++index) {
    while (*cursor == '[' || *cursor == ' ' || *cursor == ',') {
      ++cursor;
    }
    if (*cursor == '\0' || *cursor == ']') {
      break;
    }
    char* end = nullptr;
    const float value = strtof(cursor, &end);
    if (end == cursor) {
      break;
    }
    values[index] = value;
    cursor = end;
  }
}

void mqttCallback(char* topic, uint8_t* payload, unsigned int length) {
#if !DEEP_SLEEP_ENABLED
  Serial0.printf("MQTT %s: ", topic);
  Serial0.write(payload, length);
  Serial0.println();
#endif
  if (mqttTemperatures == nullptr) {
    return;
  }

  if (strcmp(topic, app::TOPIC_CURRENT) == 0) {
    float value = 0.0f;
    if (parseTemperature(payload, length, value)) {
      mqttTemperatures->current = value;
      mqttTemperatures->hasCurrent = true;
      mqttTemperatureChanged = true;
    }
  } else if (strcmp(topic, app::TOPIC_MIN_24H) == 0) {
    float value = 0.0f;
    if (parseTemperature(payload, length, value)) {
      mqttTemperatures->minimum24h = value;
      mqttTemperatures->hasMinimum24h = true;
      mqttTemperatureChanged = true;
    }
  } else if (strcmp(topic, app::TOPIC_MAX_24H) == 0) {
    float value = 0.0f;
    if (parseTemperature(payload, length, value)) {
      mqttTemperatures->maximum24h = value;
      mqttTemperatures->hasMaximum24h = true;
      mqttTemperatureChanged = true;
    }
  } else if (strcmp(topic, app::TOPIC_MIN_YEAR) == 0) {
    parseYearValues(payload, length, mqttTemperatures->minimumYear);
  } else if (strcmp(topic, app::TOPIC_MAX_YEAR) == 0) {
    parseYearValues(payload, length, mqttTemperatures->maximumYear);
  }
}

bool isConfigured(const char* value) {
  return value[0] != '\0' && strncmp(value, "YOUR_", 5) != 0;
}

}  // namespace

namespace network {

bool connectWifi() {
  if (!isConfigured(secrets::wifiSsid)) {
    Serial0.println("[wifi] credentials are not configured");
    return false;
  }
  Serial0.println("[wifi] connecting");
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(secrets::wifiSsid, secrets::wifiPassword);

  const uint32_t startedAt = millis();
  while (WiFi.status() != WL_CONNECTED &&
         static_cast<uint32_t>(millis() - startedAt) < app::WIFI_TIMEOUT_MS) {
    delay(100);
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial0.printf("[wifi] connected, RSSI %d dBm\n", WiFi.RSSI());
    Serial0.printf("[wifi] IP-Address: %s\n",
                      WiFi.localIP().toString().c_str());
    return true;
  }

  Serial0.println("[wifi] connection failed; starting recovery AP if configured");
  const size_t passwordLength = strlen(secrets::recoveryApPassword);
  if (passwordLength >= 8 && passwordLength <= 63) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP("Teichanzeige-Recovery", secrets::recoveryApPassword);
  }
  return false;
}

bool synchronizeTime(struct tm& localTime) {
  Serial0.println("[time] synchronizing with NTP");
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org");
  const uint32_t startedAt = millis();
  while (static_cast<uint32_t>(millis() - startedAt) < 5000) {
    if (getLocalTime(&localTime, 250)) {
      Serial0.println("[time] synchronized");
      return true;
    }
  }
  Serial0.println("[time] NTP synchronization failed");
  return false;
}

bool receiveTemperatures(app::TemperatureData& temperatures) {
  mqttTemperatureChanged = false;
  mqttTemperatures = &temperatures;
  temperatures = app::TemperatureData{};
  if (WiFi.status() != WL_CONNECTED ||
      !isConfigured(secrets::mqttBroker) ||
      secrets::mqttPort == 0) {
    Serial0.println("[mqtt] unavailable: check WiFi and broker configuration");
    return false;
  }

  mqttClient.setServer(secrets::mqttBroker, secrets::mqttPort);
  mqttClient.setCallback(mqttCallback);

  char clientId[32];
  snprintf(clientId, sizeof(clientId), "Teichanzeige-%06llX",
           static_cast<unsigned long long>(ESP.getEfuseMac() & 0xFFFFFF));
  bool connected = false;
  if (secrets::mqttUsername[0] != '\0') {
    connected = mqttClient.connect(clientId,
                                   secrets::mqttUsername,
                                   secrets::mqttPassword);
  } else {
    connected = mqttClient.connect(clientId);
  }
  if (!connected) {
    Serial0.printf("[mqtt] connect failed, state %d\n", mqttClient.state());
    return false;
  }
  Serial0.println("[mqtt] connected; waiting for retained values");

  mqttClient.subscribe(app::TOPIC_CURRENT);
  mqttClient.subscribe(app::TOPIC_MIN_YEAR);
  mqttClient.subscribe(app::TOPIC_MAX_YEAR);
  mqttClient.subscribe(app::TOPIC_MIN_24H);
  mqttClient.subscribe(app::TOPIC_MAX_24H);

  const uint32_t startedAt = millis();
  while (static_cast<uint32_t>(millis() - startedAt) < app::MQTT_RECEIVE_MS &&
         !(temperatures.hasCurrent &&
           temperatures.hasMinimum24h &&
           temperatures.hasMaximum24h)) {
    mqttClient.loop();
    delay(10);
  }
  const bool received = temperatures.hasCurrent &&
                        temperatures.hasMinimum24h &&
                        temperatures.hasMaximum24h;
  mqttTemperatureChanged = false;
  Serial0.printf("[mqtt] required values %s\n", received ? "received" : "incomplete");
  return received;
}

void startOta() {
  if (otaStarted) {
    return;
  }
  ArduinoOTA.setPassword(secrets::otaPassword);
  ArduinoOTA.begin();
  otaStarted = true;
}

bool update() {
  mqttTemperatureChanged = false;
  if (otaStarted) {
    ArduinoOTA.handle();
  }
  if (mqttClient.connected()) {
    mqttClient.loop();
  } else if (WiFi.status() == WL_CONNECTED &&
             millis() - lastMqttReconnectMs >= app::MQTT_TIMEOUT_MS) {
    lastMqttReconnectMs = millis();
    char clientId[32];
    snprintf(clientId, sizeof(clientId), "Teichanzeige-%06llX",
             static_cast<unsigned long long>(ESP.getEfuseMac() & 0xFFFFFF));
    if (secrets::mqttUsername[0] != '\0') {
      mqttClient.connect(clientId,
                         secrets::mqttUsername,
                         secrets::mqttPassword);
    } else {
      mqttClient.connect(clientId);
    }
    if (mqttClient.connected()) {
      mqttClient.subscribe(app::TOPIC_CURRENT);
      mqttClient.subscribe(app::TOPIC_MIN_YEAR);
      mqttClient.subscribe(app::TOPIC_MAX_YEAR);
      mqttClient.subscribe(app::TOPIC_MIN_24H);
      mqttClient.subscribe(app::TOPIC_MAX_24H);
    }
  }

  if (WiFi.status() != WL_CONNECTED) {
    lowRssiCount = 0;
    if (millis() - lastRssiCheckMs >= app::RSSI_CHECK_INTERVAL_MS) {
      lastRssiCheckMs = millis();
      connectWifi();
    }
    const bool temperaturesChanged = mqttTemperatureChanged;
    mqttTemperatureChanged = false;
    return temperaturesChanged;
  }

  if (millis() - lastRssiCheckMs >= app::RSSI_CHECK_INTERVAL_MS) {
    lastRssiCheckMs = millis();
    if (WiFi.RSSI() < -80) {
      ++lowRssiCount;
      if (lowRssiCount >= 3) {
        lowRssiCount = 0;
        WiFi.disconnect(true);
        connectWifi();
      }
    } else {
      lowRssiCount = 0;
    }
  }
  const bool temperaturesChanged = mqttTemperatureChanged;
  mqttTemperatureChanged = false;
  return temperaturesChanged;
}

int rssi() {
  return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0;
}

}  // namespace network
