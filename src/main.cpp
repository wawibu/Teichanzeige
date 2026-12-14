#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <time.h>

#include "app_config.h"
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

void sleepFor(uint64_t sleepSeconds) {
  const time_t now = time(nullptr);
  if (now > 0) {
    rtcLastUpdate = now + static_cast<time_t>(sleepSeconds);
  }
  power::enterDeepSleep(sleepSeconds);
}

void runDeepSleepMode() {
  setupRtcTime();
  pinMode(app::EPD_POWER_PIN, OUTPUT);
  digitalWrite(app::EPD_POWER_PIN, HIGH);

  const bool menuWake = power::wakeSource() == ESP_SLEEP_WAKEUP_EXT0;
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
    display::render(temperatures, rtcLastUpdate ? &rtcLocalTime : nullptr,
                    display::readBatteryPercent(), true);

    while (static_cast<uint32_t>(millis() - otaStartedAt) < app::OTA_WINDOW_MS) {
      network::update();
      delay(10);
    }
    display::clearOtaMarker(temperatures,
                            rtcLastUpdate ? &rtcLocalTime : nullptr,
                            display::readBatteryPercent());
    sleepFor(rtcLastUpdate ? power::secondsUntilNextHalfHour() : 30 * 60);
  }

  const int hour = timeAvailable ? localTime.tm_hour
                                 : (rtcLastUpdate ? rtcLocalTime.tm_hour : 12);
  if (hour < 7 || hour >= 22) {
    sleepFor(power::secondsUntilSeven());
  }

  if (wifiConnected) {
    network::receiveTemperatures(temperatures);
  }

  display::render(temperatures, rtcLastUpdate ? &rtcLocalTime : nullptr,
                  display::readBatteryPercent(), false);
  sleepFor(timeAvailable ? power::secondsUntilNextHalfHour() : 30 * 60);
}

void runAlwaysOnMode() {
  struct tm localTime = {};
  Serial0.println("[boot] showing startup screen before network setup");
  display::render(temperatures, nullptr, 0, false);

  const bool wifiConnected = network::connectWifi();
  const bool timeAvailable = wifiConnected &&
                             network::synchronizeTime(localTime);
  network::startOta();

  if (wifiConnected) {
    network::receiveTemperatures(temperatures);
  }
  display::render(temperatures,
                  timeAvailable ? &localTime : nullptr,
                  display::readBatteryPercent(),
                  false);
}

}  // namespace

void setup() {
  Serial0.begin(115200);
  delay(100);
  Serial0.println();
  Serial0.println("[boot] Teichanzeige starting");
  Serial0.flush();

  // Elecrow schaltet die Displayversorgung ein, bevor Display-GPIO initialisiert wird.
  pinMode(app::EPD_POWER_PIN, OUTPUT);
  digitalWrite(app::EPD_POWER_PIN, HIGH);
  delay(100);

  pinMode(app::BATTERY_ADC_PIN, INPUT);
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
  static uint32_t lastDotMs = 0;
  if (millis() - lastDotMs >= 1000) {
    lastDotMs = millis();
    Serial0.print('.');
  }
  network::update();
#endif
}
