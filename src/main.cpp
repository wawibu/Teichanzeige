#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <time.h>

#include "app_config.h"
#include "battery.h"
#include "display.h"
#include "network.h"
#include "power.h"

namespace {

RTC_DATA_ATTR time_t rtcLastUpdate = 0;
app::TemperatureData temperatures;
struct tm rtcLocalTime;

time_t buildTimestamp() {
  char month[4] = {};
  char date[32];
  int day = 0;
  int year = 0;
  int hour = 0;
  int minute = 0;
  int second = 0;
  snprintf(date, sizeof(date), "%s %s", __DATE__, __TIME__);
  if (sscanf(date, "%3s %d %d %d:%d:%d",
             month, &day, &year, &hour, &minute, &second) != 6) {
    return 0;
  }

  static const char* months[] = {
      "Jan", "Feb", "Mar", "Apr", "May", "Jun",
      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int monthIndex = -1;
  for (int index = 0; index < 12; ++index) {
    if (strncmp(month, months[index], 3) == 0) {
      monthIndex = index;
      break;
    }
  }
  if (monthIndex < 0) {
    return 0;
  }

  struct tm buildTime = {};
  buildTime.tm_mday = day;
  buildTime.tm_mon = monthIndex;
  buildTime.tm_year = year - 1900;
  buildTime.tm_hour = hour;
  buildTime.tm_min = minute;
  buildTime.tm_sec = second;
  buildTime.tm_isdst = -1;
  return mktime(&buildTime);
}

void setupRtcTime() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  if (rtcLastUpdate == 0) {
    rtcLastUpdate = buildTimestamp();
  }
  if (rtcLastUpdate != 0) {
    timeval now = {};
    now.tv_sec = rtcLastUpdate;
    settimeofday(&now, nullptr);
    localtime_r(&rtcLastUpdate, &rtcLocalTime);
  }
}

#if DEEP_SLEEP_ENABLED
void sleepFor(uint64_t sleepSeconds) {
  const time_t now = time(nullptr);
  if (now > 0) {
    rtcLastUpdate = now + static_cast<time_t>(sleepSeconds);
  }
  power::enterDeepSleep(sleepSeconds);
}

// Ordnet den ESP-IDF-Wakeupgrund dem für den Refresh protokollierten Typ zu.
// Aufruf: einmal in runDeepSleepMode; Rückgabe: klassifizierte Wakeup-Ursache.
display::WakeupCause displayWakeupCause(esp_sleep_source_t source) {
  if (source == ESP_SLEEP_WAKEUP_TIMER) {
    return display::WakeupCause::Timer;
  }
  if (source == ESP_SLEEP_WAKEUP_EXT0) {
    return display::WakeupCause::MenuButton;
  }
  return source == ESP_SLEEP_WAKEUP_UNDEFINED
             ? display::WakeupCause::ColdStart
             : display::WakeupCause::Other;
}

void runDeepSleepMode() {
  const esp_sleep_source_t source = power::wakeSource();
  const display::WakeupCause wakeupCause = displayWakeupCause(source);
  setupRtcTime();

  const bool menuWake = source == ESP_SLEEP_WAKEUP_EXT0;
  const uint32_t otaStartedAt = millis();
  const bool wifiConnected = network::connectWifi();
  struct tm localTime = {};
  const bool timeAvailable = wifiConnected && network::synchronizeTime(localTime);
  if (timeAvailable) {
    rtcLastUpdate = time(nullptr);
    localtime_r(&rtcLastUpdate, &rtcLocalTime);
  }

  if (menuWake) {
    network::startOta();
    if (wifiConnected) {
      network::receiveTemperatures(temperatures);
    }
    display::render(temperatures, rtcLastUpdate ? &rtcLocalTime : nullptr,
                    battery::readPercent(), true, wakeupCause);

    while (static_cast<uint32_t>(millis() - otaStartedAt) < app::OTA_WINDOW_MS) {
      network::update();
      delay(10);
    }
    const time_t now = time(nullptr);
    struct tm afterOtaTime = {};
    const int afterOtaHour =
        now > 0 && localtime_r(&now, &afterOtaTime) != nullptr
            ? afterOtaTime.tm_hour
            : rtcLocalTime.tm_hour;
    sleepFor(afterOtaHour < app::ACTIVE_START_HOUR ||
                     afterOtaHour >= app::ACTIVE_END_HOUR
                 ? power::secondsUntilEight()
                 : power::secondsUntilNextHalfHour());
  }

  const int hour = timeAvailable ? localTime.tm_hour
                                 : (rtcLastUpdate ? rtcLocalTime.tm_hour : 12);
  if (hour < app::ACTIVE_START_HOUR || hour >= app::ACTIVE_END_HOUR) {
    sleepFor(power::secondsUntilEight());
  }

  if (wifiConnected) {
    network::receiveTemperatures(temperatures);
  }

  display::render(temperatures, rtcLastUpdate ? &rtcLocalTime : nullptr,
                  battery::readPercent(), false, wakeupCause);
  sleepFor(timeAvailable ? power::secondsUntilNextHalfHour() : 30 * 60);
}
#else
// Startet WLAN, NTP, MQTT und OTA einmal und rendert danach die Anzeige.
// Aufruf: beim Booten ohne Deep Sleep; Rückgabe: keine.
void runAlwaysOnMode() {
  setupRtcTime();
  struct tm localTime = {};
  const bool wifiConnected = network::connectWifi();
  const bool timeAvailable = wifiConnected &&
                             network::synchronizeTime(localTime);
  if (timeAvailable) {
    rtcLastUpdate = time(nullptr);
    localtime_r(&rtcLastUpdate, &rtcLocalTime);
  }

  network::startOta();
  if (wifiConnected) {
    network::receiveTemperatures(temperatures);
  }

  display::render(temperatures,
                  rtcLastUpdate ? &rtcLocalTime : nullptr,
                  battery::readPercent(),
                  false,
                  display::WakeupCause::ColdStart);
}
#endif

}  // namespace

void setup() {
  Serial0.begin(115200);
  delay(100);
  Serial0.println();
  Serial0.println("[boot] Teichanzeige starting");
  Serial0.flush();

  gpio_deep_sleep_hold_dis();
  gpio_hold_dis(static_cast<gpio_num_t>(app::EPD_POWER_PIN));
  pinMode(app::EPD_POWER_PIN, OUTPUT);
  digitalWrite(app::EPD_POWER_PIN, LOW);

  SPI.begin(app::EPD_CLK_PIN, -1, app::EPD_MOSI_PIN, app::EPD_CS_PIN);

#if DEEP_SLEEP_ENABLED
  Serial0.println("[boot] deep sleep mode enabled");
  runDeepSleepMode();
#else
  Serial0.println("[boot] always-on mode enabled");
  runAlwaysOnMode();
#endif
}

void loop() {
#if DEEP_SLEEP_ENABLED
  power::enterDeepSleep(30 * 60);
#else
  static bool displayUpdatePending = false;
  static uint32_t firstMqttChangeAt = 0;
  static uint32_t lastMqttChangeAt = 0;

  static uint32_t lastDotMs = 0;
  if (millis() - lastDotMs >= 1000) {
    lastDotMs = millis();
    Serial0.print('.');
  }
  if (network::update()) {
    const uint32_t changedAt = millis();
    if (!displayUpdatePending) {
      firstMqttChangeAt = changedAt;
    }
    lastMqttChangeAt = changedAt;
    displayUpdatePending = true;
  }

  const uint32_t nowMs = millis();
  const bool mqttBurstQuiet =
      static_cast<uint32_t>(nowMs - lastMqttChangeAt) >=
      app::MQTT_RENDER_QUIET_MS;
  const bool mqttBurstTimedOut =
      static_cast<uint32_t>(nowMs - firstMqttChangeAt) >=
      app::MQTT_RENDER_MAX_WAIT_MS;
  if (displayUpdatePending && (mqttBurstQuiet || mqttBurstTimedOut)) {
    displayUpdatePending = false;
    const time_t now = time(nullptr);
    if (now > 0) {
      rtcLastUpdate = now;
      localtime_r(&rtcLastUpdate, &rtcLocalTime);
    }
    display::render(temperatures,
                    rtcLastUpdate ? &rtcLocalTime : nullptr,
                    battery::readPercent(),
                    false,
                    display::WakeupCause::Other);
  }
  delay(10);
#endif
}
