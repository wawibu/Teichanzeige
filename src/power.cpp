#include "power.h"

#include <WiFi.h>
#include <esp_sleep.h>
#include <time.h>

#include "app_config.h"

namespace {

constexpr uint64_t US_PER_SECOND = 1000000ULL;

}  // namespace

namespace power {

void enterDeepSleep(uint64_t sleepSeconds) {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  esp_sleep_enable_timer_wakeup(sleepSeconds * US_PER_SECOND);
  enableMenuWake();
  digitalWrite(app::EPD_POWER_PIN, LOW);
  gpio_hold_en(static_cast<gpio_num_t>(app::EPD_POWER_PIN));
  gpio_deep_sleep_hold_en();
  esp_deep_sleep_start();
}

void enableMenuWake() {
  pinMode(app::MENU_WAKE_PIN, INPUT_PULLUP);
  esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(app::MENU_WAKE_PIN), 0);
}

esp_sleep_source_t wakeSource() {
  return esp_sleep_get_wakeup_cause();
}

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
  return target > now ? static_cast<uint64_t>(target - now) : 30 * 60;
}

uint64_t secondsUntilEight() {
  const time_t now = time(nullptr);
  struct tm nextEight;
  localtime_r(&now, &nextEight);
  if (nextEight.tm_hour >= app::ACTIVE_START_HOUR) {
    ++nextEight.tm_mday;
  }
  nextEight.tm_hour = app::ACTIVE_START_HOUR;
  nextEight.tm_min = 0;
  nextEight.tm_sec = 0;
  nextEight.tm_isdst = -1;
  const time_t target = mktime(&nextEight);
  return target > now ? static_cast<uint64_t>(target - now) : 60 * 60;
}

}  // namespace power
