#pragma once

#include <Arduino.h>

namespace app {

constexpr uint8_t EPD_POWER_PIN = 7;
constexpr uint8_t EPD_MOSI_PIN = 11;
constexpr uint8_t EPD_CLK_PIN = 12;
constexpr uint8_t EPD_CS_PIN = 45;
constexpr uint8_t EPD_DC_PIN = 46;
constexpr uint8_t EPD_RST_PIN = 47;
constexpr uint8_t EPD_BUSY_PIN = 48;
constexpr uint8_t BATTERY_SDA_PIN = 8;
constexpr uint8_t BATTERY_SCL_PIN = 14;
constexpr uint8_t MENU_WAKE_PIN = 2;

constexpr uint16_t DISPLAY_WIDTH = 400;
constexpr uint16_t DISPLAY_HEIGHT = 300;
constexpr uint8_t ACTIVE_START_HOUR = 8;
constexpr uint8_t ACTIVE_END_HOUR = 20;

constexpr uint32_t WIFI_TIMEOUT_MS = 10000;
constexpr uint32_t MQTT_TIMEOUT_MS = 5000;
constexpr uint32_t MQTT_RECEIVE_MS = 4000;
constexpr uint32_t MQTT_RENDER_QUIET_MS = 500;
constexpr uint32_t MQTT_RENDER_MAX_WAIT_MS = 2000;
constexpr uint8_t FULL_REFRESH_AFTER_PARTIALS = 20;
constexpr uint32_t OTA_WINDOW_MS = 5 * 60 * 1000;
constexpr uint32_t RSSI_CHECK_INTERVAL_MS = 10000;

constexpr char TOPIC_CURRENT[] = "teich/temperatur/aktuell";
constexpr char TOPIC_MIN_YEAR[] = "teich/temperatur/minyear";
constexpr char TOPIC_MAX_YEAR[] = "teich/temperatur/maxyear";
constexpr char TOPIC_MIN_24H[] = "teich/temperatur/min24h";
constexpr char TOPIC_MAX_24H[] = "teich/temperatur/max24h";

struct TemperatureData {
  float current = 0.0f;
  float minimum24h = 0.0f;
  float maximum24h = 0.0f;
  float minimumYear[12] = {};
  float maximumYear[12] = {};
  bool hasCurrent = false;
  bool hasMinimum24h = false;
  bool hasMaximum24h = false;
};

}  // namespace app
