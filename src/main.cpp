#include <Arduino.h>
#include <GxEPD2_BW.h>
#include <PubSubClient.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <time.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "secrets.h"

#define BOARD_REV_V1_0
// #define BOARD_REV_V1_2

#if defined(BOARD_REV_V1_0) && defined(BOARD_REV_V1_2)
#error "Select only one CrowPanel board revision"
#elif !defined(BOARD_REV_V1_0) && !defined(BOARD_REV_V1_2)
#error "Select BOARD_REV_V1_0 or BOARD_REV_V1_2"
#endif

namespace {

constexpr uint8_t EPD_POWER_PIN = 7;
constexpr uint8_t EPD_MOSI_PIN = 11;
constexpr uint8_t EPD_CLK_PIN = 12;
constexpr uint8_t EPD_CS_PIN = 45;
constexpr uint8_t EPD_DC_PIN = 46;
constexpr uint8_t EPD_RST_PIN = 47;
constexpr uint8_t EPD_BUSY_PIN = 48;
constexpr uint8_t BATTERY_ADC_PIN = 3;

constexpr uint16_t DISPLAY_WIDTH = 400;
constexpr uint32_t WIFI_TIMEOUT_MS = 10000;
constexpr uint32_t NTP_TIMEOUT_MS = 5000;
constexpr uint32_t MQTT_TIMEOUT_MS = 5000;
constexpr uint32_t MQTT_RECEIVE_BUDGET_MS = MQTT_TIMEOUT_MS - 1000;
constexpr uint64_t US_PER_SECOND = 1000000ULL;

constexpr char TOPIC_CURRENT[] = "esphome/esp32-teich-temp/sensor/temperature/state";
constexpr char TOPIC_MIN_24H[] = "teich/temperatur/min24h";
constexpr char TOPIC_MAX_24H[] = "teich/temperatur/max24h";

constexpr char TIME_ZONE[] = "CET-1CEST,M3.5.0,M10.5.0/3";
constexpr char NTP_SERVER[] = "pool.ntp.org";

#if defined(BOARD_REV_V1_0)
using PanelDriver = GxEPD2_420_GDEY042T81;
#else
using PanelDriver = GxEPD2_420_GYE042A87;
#endif

GxEPD2_BW<PanelDriver, PanelDriver::HEIGHT> display(
    PanelDriver(EPD_CS_PIN, EPD_DC_PIN, EPD_RST_PIN, EPD_BUSY_PIN));
U8G2_FOR_ADAFRUIT_GFX u8g2Fonts;

WiFiClient mqttTransport;
PubSubClient mqttClient(mqttTransport);

struct TemperatureData {
  float current = 0.0f;
  float minimum = 0.0f;
  float maximum = 0.0f;
  bool hasCurrent = false;
  bool hasMinimum = false;
  bool hasMaximum = false;
};

TemperatureData temperatures;

// Prüft einen MQTT-Payload auf eine gültige endliche Zahl.
// Aufruf: durch handleMqttMessage; Rückgabe: true bei gültigem Zahlenwert.
bool parseTemperature(const uint8_t* payload, unsigned int length, float& value) {
  if (length == 0 || length >= 32) {
    return false;
  }

  char text[32];
  memcpy(text, payload, length);
  text[length] = '\0';

  char* end = nullptr;
  const float parsed = strtof(text, &end);
  if (end == text || !std::isfinite(parsed)) {
    return false;
  }
  while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') {
    ++end;
  }
  if (*end != '\0') {
    return false;
  }

  value = parsed;
  return true;
}

// Übernimmt einen empfangenen Retained-Wert in den passenden Temperaturplatz.
// Aufruf: als PubSubClient-Callback; Rückgabe: keine.
void handleMqttMessage(char* topic, uint8_t* payload, unsigned int length) {
  float value = 0.0f;
  if (!parseTemperature(payload, length, value)) {
    return;
  }

  if (strcmp(topic, TOPIC_CURRENT) == 0) {
    temperatures.current = value;
    temperatures.hasCurrent = true;
  } else if (strcmp(topic, TOPIC_MIN_24H) == 0) {
    temperatures.minimum = value;
    temperatures.hasMinimum = true;
  } else if (strcmp(topic, TOPIC_MAX_24H) == 0) {
    temperatures.maximum = value;
    temperatures.hasMaximum = true;
  }
}

// Prüft, ob ein Konfigurationswert gesetzt und kein Vorlagenwert ist.
// Aufruf: vor WLAN- oder MQTT-Verbindungen; Rückgabe: true bei nutzbarem Wert.
bool isConfigured(const char* value) {
  return value[0] != '\0' && strncmp(value, "YOUR_", 5) != 0;
}

// Verbindet WLAN mit optionaler statischer IP innerhalb des WLAN-Timeouts.
// Aufruf: einmal in setup; Rückgabe: true bei erfolgreicher Verbindung.
bool connectWifi(char* status, size_t statusSize) {
  if (!isConfigured(secrets::wifiSsid)) {
    snprintf(status, statusSize, "WLAN nicht konfiguriert");
    return false;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);

  if (secrets::useStaticIp) {
    IPAddress ip;
    IPAddress gateway;
    IPAddress subnet;
    IPAddress dns1;
    IPAddress dns2;
    if (!ip.fromString(secrets::staticIp) ||
        !gateway.fromString(secrets::gateway) ||
        !subnet.fromString(secrets::subnet) ||
        !dns1.fromString(secrets::dns1) ||
        !dns2.fromString(secrets::dns2) ||
        !WiFi.config(ip, gateway, subnet, dns1, dns2)) {
      snprintf(status, statusSize, "IP-Konfiguration ungueltig");
      return false;
    }
  }

  WiFi.begin(secrets::wifiSsid, secrets::wifiPassword);
  const uint32_t startedAt = millis();
  while (WiFi.status() != WL_CONNECTED &&
         static_cast<uint32_t>(millis() - startedAt) < WIFI_TIMEOUT_MS) {
    delay(100);
  }

  if (WiFi.status() != WL_CONNECTED) {
    snprintf(status, statusSize, "WLAN nicht erreichbar");
    return false;
  }

  return true;
}

// Synchronisiert die Ortszeit per NTP mit der konfigurierten Zeitzone.
// Aufruf: nach erfolgreicher WLAN-Verbindung; Rückgabe: true bei gültiger Zeit.
bool synchronizeTime(struct tm& localTime) {
  configTzTime(TIME_ZONE, NTP_SERVER);
  const uint32_t startedAt = millis();
  while (static_cast<uint32_t>(millis() - startedAt) < NTP_TIMEOUT_MS) {
    if (getLocalTime(&localTime, 250) && localTime.tm_year >= (2020 - 1900)) {
      return true;
    }
  }
  return false;
}

// Abonniert die drei Temperatur-Topics und wartet begrenzt auf ihre Werte.
// Aufruf: tagsüber nach WLAN-Verbindung; Rückgabe: true, wenn alle Abos klappen.
// Die Ausgaben zeigen getrennt, ob Brokerdaten konfiguriert und verbunden sind.
bool receiveMqttTemperatures(bool& configured, bool& connected) {
  configured = false;
  connected = false;
  if (!isConfigured(secrets::mqttBroker) || secrets::mqttPort == 0) {
    return false;
  }
  configured = true;

  temperatures = TemperatureData{};
  mqttClient.setServer(secrets::mqttBroker, secrets::mqttPort);
  mqttClient.setCallback(handleMqttMessage);
  mqttClient.setSocketTimeout(1);
  mqttClient.setKeepAlive(5);

  const uint32_t startedAt = millis();
  if (!mqttTransport.connect(secrets::mqttBroker, secrets::mqttPort, 1000)) {
    return false;
  }

  char clientId[32];
  snprintf(clientId, sizeof(clientId), "Teichanzeige-%06llX",
           static_cast<unsigned long long>(ESP.getEfuseMac() & 0xFFFFFF));

  bool mqttSessionConnected = false;
  if (secrets::mqttUsername[0] != '\0') {
    mqttSessionConnected =
        mqttClient.connect(clientId, secrets::mqttUsername, secrets::mqttPassword);
  } else {
    mqttSessionConnected = mqttClient.connect(clientId);
  }
  if (!mqttSessionConnected) {
    mqttTransport.stop();
    return false;
  }
  connected = true;

  const bool subscribed =
      mqttClient.subscribe(TOPIC_CURRENT) &&
      mqttClient.subscribe(TOPIC_MIN_24H) &&
      mqttClient.subscribe(TOPIC_MAX_24H);

  while (subscribed &&
         static_cast<uint32_t>(millis() - startedAt) < MQTT_RECEIVE_BUDGET_MS &&
         !(temperatures.hasCurrent && temperatures.hasMinimum && temperatures.hasMaximum)) {
    mqttClient.loop();
    delay(10);
  }

  mqttClient.disconnect();
  mqttTransport.stop();
  return subscribed;
}

// Misst den Akku mehrfach und rechnet die Spannung des Teilers in Prozent um.
// Aufruf: vor dem Display-Refresh; Rückgabe: Akkustand zwischen 0 und 100.
int readBatteryPercent() {
  analogReadResolution(12);
  analogSetPinAttenuation(BATTERY_ADC_PIN, ADC_11db);

  uint32_t totalMillivolts = 0;
  constexpr uint8_t SAMPLE_COUNT = 8;
  for (uint8_t sample = 0; sample < SAMPLE_COUNT; ++sample) {
    totalMillivolts += analogReadMilliVolts(BATTERY_ADC_PIN);
    delay(5);
  }

  const float adcVoltage = static_cast<float>(totalMillivolts) / SAMPLE_COUNT / 1000.0f;
  const float batteryVoltage = adcVoltage * 2.0f;
  const int percent = static_cast<int>(
      (batteryVoltage - 3.3f) * 100.0f / (4.2f - 3.3f) + 0.5f);
  return constrain(percent, 0, 100);
}

// Zeichnet einen UTF-8-Text horizontal um die angegebene Mitte.
// Aufruf: beim Aufbau des Displays; Rückgabe: keine.
void drawCentered(const char* text, int16_t centerX, int16_t baseline) {
  const int16_t width = u8g2Fonts.getUTF8Width(text);
  u8g2Fonts.drawUTF8(centerX - width / 2, baseline, text);
}

// Zeichnet die aktuelle Temperatur groß oder bei fehlenden Daten einen Hinweis.
// Aufruf: aus drawDisplay für jeden Display-Seiten-Durchlauf; Rückgabe: keine.
void drawTemperature(const TemperatureData& data) {
  if (!data.hasCurrent) {
    u8g2Fonts.setFont(u8g2_font_helvB24_tf);
    drawCentered("Keine Daten", DISPLAY_WIDTH / 2, 145);
    return;
  }

  char value[20];
  snprintf(value, sizeof(value), "%.1f", data.current);
  u8g2Fonts.setFont(u8g2_font_logisoso78_tn);
  int16_t valueWidth = u8g2Fonts.getUTF8Width(value);
  if (valueWidth > 345) {
    u8g2Fonts.setFont(u8g2_font_logisoso62_tn);
    valueWidth = u8g2Fonts.getUTF8Width(value);
  }

  const int16_t unitWidth = 31;
  const int16_t startX = (DISPLAY_WIDTH - valueWidth - unitWidth) / 2;
  u8g2Fonts.drawUTF8(startX, 145, value);
  const int16_t unitX = startX + valueWidth + 5;
  display.drawCircle(unitX + 4, 76, 4, GxEPD_BLACK);
  u8g2Fonts.setFont(u8g2_font_helvB18_tf);
  u8g2Fonts.drawUTF8(unitX + 11, 99, "C");
}

// Rendert Status, Temperaturwerte, Akkustand und Zeit als vollständigen Refresh.
// Aufruf: tagsüber nach Netzwerkabfragen; Rückgabe: keine.
void drawDisplay(const char* status, const struct tm* localTime, int batteryPercent) {
  char minimumText[24];
  char maximumText[24];
  char batteryText[24];
  char updatedText[40];

  if (temperatures.hasMinimum) {
    snprintf(minimumText, sizeof(minimumText), "Min: %.1f C", temperatures.minimum);
  } else {
    snprintf(minimumText, sizeof(minimumText), "Min: --.- C");
  }
  if (temperatures.hasMaximum) {
    snprintf(maximumText, sizeof(maximumText), "Max: %.1f C", temperatures.maximum);
  } else {
    snprintf(maximumText, sizeof(maximumText), "Max: --.- C");
  }
  snprintf(batteryText, sizeof(batteryText), "Akku: %d%%", batteryPercent);
  if (localTime != nullptr) {
    char timestamp[24];
    strftime(timestamp, sizeof(timestamp), "%d.%m.%Y %H:%M", localTime);
    snprintf(updatedText, sizeof(updatedText), "Aktualisiert: %s", timestamp);
  } else {
    snprintf(updatedText, sizeof(updatedText), "Zeit nicht verfuegbar");
  }

  display.init(0);
  display.setRotation(0);
  display.setFullWindow();
  u8g2Fonts.begin(display);
  u8g2Fonts.setFontMode(1);
  u8g2Fonts.setForegroundColor(GxEPD_BLACK);

  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    drawTemperature(temperatures);

    u8g2Fonts.setFont(u8g2_font_helvB18_tf);
    drawCentered(minimumText, DISPLAY_WIDTH / 4, 196);
    drawCentered(maximumText, DISPLAY_WIDTH * 3 / 4, 196);

    display.drawFastHLine(14, 224, DISPLAY_WIDTH - 28, GxEPD_BLACK);
    if (status[0] != '\0') {
      u8g2Fonts.setFont(u8g2_font_helvB14_tf);
      drawCentered(status, DISPLAY_WIDTH / 2, 247);
    }

    u8g2Fonts.setFont(u8g2_font_helvB12_tf);
    u8g2Fonts.drawUTF8(14, 273, batteryText);
    drawCentered(updatedText, DISPLAY_WIDTH / 2, 294);
  } while (display.nextPage());

  display.hibernate();
}

// Berechnet vom aktuellen Ortszeitpunkt die verbleibenden Sekunden bis 08:00.
// Aufruf: nachts nach NTP-Abgleich; Rückgabe: Schlafdauer in Sekunden.
uint64_t secondsUntilNextEight() {
  const time_t now = time(nullptr);
  struct tm nextEight;
  localtime_r(&now, &nextEight);
  const int currentHour = nextEight.tm_hour;
  nextEight.tm_hour = 8;
  nextEight.tm_min = 0;
  nextEight.tm_sec = 0;
  nextEight.tm_isdst = -1;
  if (currentHour >= 20) {
    ++nextEight.tm_mday;
  }

  const time_t target = mktime(&nextEight);
  if (target <= now) {
    return 8 * 60 * 60;
  }
  return static_cast<uint64_t>(target - now);
}

// Berechnet die Sekunden bis zum nächsten halbstündigen Weckzeitpunkt.
// Aufruf: tagsüber nach Display-Refresh; Rückgabe: Schlafdauer in Sekunden.
uint64_t secondsUntilNextHalfHour() {
  const time_t now = time(nullptr);
  struct tm nextWake;
  localtime_r(&now, &nextWake);
  nextWake.tm_sec = 0;
  if (nextWake.tm_min < 30) {
    nextWake.tm_min = 30;
  } else {
    nextWake.tm_min = 0;
    ++nextWake.tm_hour;
  }
  nextWake.tm_isdst = -1;

  const time_t target = mktime(&nextWake);
  if (target <= now) {
    return 30 * 60;
  }
  return static_cast<uint64_t>(target - now);
}

// Trennt Funkverbindungen, schaltet GPIO 7 LOW und startet den Timer-Deep-Sleep.
// Aufruf: am Ende eines Nacht- oder Tageslaufs; Rückgabe: keine (schläft dauerhaft).
void enterDeepSleep(uint64_t seconds) {
  const uint32_t startedAt = millis();
  mqttClient.disconnect();
  mqttTransport.stop();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  const uint64_t elapsedMicroseconds =
      static_cast<uint64_t>(millis() - startedAt) * 1000ULL;
  const uint64_t requestedMicroseconds = seconds * US_PER_SECOND;
  const uint64_t sleepMicroseconds =
      requestedMicroseconds > elapsedMicroseconds
          ? requestedMicroseconds - elapsedMicroseconds
          : US_PER_SECOND;
  esp_sleep_enable_timer_wakeup(sleepMicroseconds);
  digitalWrite(EPD_POWER_PIN, LOW);
  gpio_hold_en(static_cast<gpio_num_t>(EPD_POWER_PIN));
  gpio_deep_sleep_hold_en();
  esp_deep_sleep_start();
}

}  // namespace

// Initialisiert Hardware, führt Netzwerk-/Displayablauf aus und schläft danach.
// Aufruf: automatisch einmalig durch Arduino nach dem Start; Rückgabe: keine.
void setup() {
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis(static_cast<gpio_num_t>(EPD_POWER_PIN));
  pinMode(EPD_POWER_PIN, OUTPUT);
  digitalWrite(EPD_POWER_PIN, HIGH);
  Serial.begin(115200);
  pinMode(BATTERY_ADC_PIN, INPUT);
  SPI.begin(EPD_CLK_PIN, -1, EPD_MOSI_PIN, EPD_CS_PIN);

  char status[48] = "";
  const bool wifiConnected = connectWifi(status, sizeof(status));

  struct tm localTime;
  const bool timeAvailable = wifiConnected && synchronizeTime(localTime);
  if (wifiConnected && !timeAvailable) {
    snprintf(status, sizeof(status), "Zeitabgleich fehlgeschlagen");
  }

  if (timeAvailable &&
      (localTime.tm_hour < 8 || localTime.tm_hour >= 20)) {
    const uint64_t sleepSeconds = secondsUntilNextEight();
    enterDeepSleep(sleepSeconds);
  }

  if (wifiConnected) {
    bool mqttConfigured = false;
    bool mqttConnected = false;
    const bool subscribed =
        receiveMqttTemperatures(mqttConfigured, mqttConnected);
    const bool allReceived = temperatures.hasCurrent && temperatures.hasMinimum &&
                             temperatures.hasMaximum;
    if (!mqttConfigured) {
      snprintf(status, sizeof(status), "MQTT nicht konfiguriert");
    } else if (!mqttConnected) {
      snprintf(status, sizeof(status), "MQTT nicht erreichbar");
    } else if (!subscribed || !allReceived) {
      snprintf(status, sizeof(status), "MQTT-Werte unvollstaendig");
    } else if (!timeAvailable) {
      snprintf(status, sizeof(status), "Zeitabgleich fehlgeschlagen");
    }
  }

  if (timeAvailable) {
    const time_t now = time(nullptr);
    localtime_r(&now, &localTime);
  }
  const int batteryPercent = readBatteryPercent();
  drawDisplay(status, timeAvailable ? &localTime : nullptr, batteryPercent);

  const uint64_t sleepSeconds = timeAvailable ? secondsUntilNextHalfHour() : 30 * 60;
  enterDeepSleep(sleepSeconds);
}

// Arduino-Hauptschleife; nach setup wird sie durch den Deep-Sleep nicht benötigt.
// Aufruf: wiederholt durch Arduino; Rückgabe: keine.
void loop() {}