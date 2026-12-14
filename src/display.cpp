#include "display.h"

#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <cstdio>

namespace {

using PanelDriver = GxEPD2_420_SE0420NQ04;

GxEPD2_BW<PanelDriver, PanelDriver::HEIGHT> panel(
    PanelDriver(app::EPD_CS_PIN,
                app::EPD_DC_PIN,
                app::EPD_RST_PIN,
                app::EPD_BUSY_PIN));
U8G2_FOR_ADAFRUIT_GFX fonts;

void centerText(const char* text, int16_t centerX, int16_t baseline) {
  const int16_t width = fonts.getUTF8Width(text);
  fonts.drawUTF8(centerX - width / 2, baseline, text);
}

void powerOnDisplay() {
  pinMode(app::EPD_POWER_PIN, OUTPUT);
  digitalWrite(app::EPD_POWER_PIN, HIGH);
  delay(100);

  Serial0.println("[display] initializing UC8276C panel");
  panel.init(0);
  panel.setRotation(0);
  panel.setFullWindow();
  fonts.begin(panel);
  fonts.setFontMode(1);
  fonts.setForegroundColor(GxEPD_BLACK);
  fonts.setBackgroundColor(GxEPD_WHITE);
}

void renderPage(const app::TemperatureData& temperatures,
                const struct tm* localTime,
                int batteryPercent,
                bool otaActive) {
  panel.firstPage();
  do {
    panel.fillScreen(GxEPD_WHITE);

    char currentText[24] = "--.-";
    if (temperatures.hasCurrent) {
      snprintf(currentText, sizeof(currentText), "%.1f", temperatures.current);
    }
    fonts.setFont(u8g2_font_logisoso78_tn);
    int16_t textWidth = fonts.getUTF8Width(currentText);
    if (textWidth > 290) {
      fonts.setFont(u8g2_font_logisoso62_tn);
      textWidth = fonts.getUTF8Width(currentText);
    }
    const int16_t startX = (app::TEMPERATURE_WIDTH - textWidth) / 2;
    fonts.drawUTF8(startX, 170, currentText);
    const int16_t unitX = startX + textWidth + 3;
    panel.drawCircle(unitX + 3, 113, 3, GxEPD_BLACK);
    fonts.setFont(u8g2_font_helvB14_tf);
    fonts.drawUTF8(unitX + 8, 133, "C");

    if (otaActive) {
      panel.fillRect(app::TEMPERATURE_WIDTH, 0, app::INFO_WIDTH, 40,
                     GxEPD_BLACK);
      fonts.setFont(u8g2_font_helvB14_tf);
      fonts.setForegroundColor(GxEPD_WHITE);
      centerText("OTA", app::TEMPERATURE_WIDTH + app::INFO_WIDTH / 2, 27);
      fonts.setForegroundColor(GxEPD_BLACK);
    }

    fonts.setFont(u8g2_font_helvB18_tf);
    centerText("Min", app::TEMPERATURE_WIDTH + app::INFO_WIDTH / 2, 82);
    if (temperatures.hasMinimum24h) {
      char value[16];
      snprintf(value, sizeof(value), "%.1f\xC2\xB0" "C",
               temperatures.minimum24h);
      centerText(value, app::TEMPERATURE_WIDTH + app::INFO_WIDTH / 2, 112);
    } else {
      centerText("--.-\xC2\xB0" "C",
                 app::TEMPERATURE_WIDTH + app::INFO_WIDTH / 2, 112);
    }

    centerText("Max", app::TEMPERATURE_WIDTH + app::INFO_WIDTH / 2, 172);
    if (temperatures.hasMaximum24h) {
      char value[16];
      snprintf(value, sizeof(value), "%.1f\xC2\xB0" "C",
               temperatures.maximum24h);
      centerText(value, app::TEMPERATURE_WIDTH + app::INFO_WIDTH / 2, 202);
    } else {
      centerText("--.-\xC2\xB0" "C",
                 app::TEMPERATURE_WIDTH + app::INFO_WIDTH / 2, 202);
    }

    fonts.setFont(u8g2_font_4x6_tf);
    char timestamp[24] = "--.--- -- - --:--";
    if (localTime != nullptr) {
      strftime(timestamp, sizeof(timestamp), "%d.%b %y - %H:%M", localTime);
    }
    char dateText[32];
    snprintf(dateText, sizeof(dateText), "%s - %d%%",
             timestamp, batteryPercent);
    centerText(dateText, app::TEMPERATURE_WIDTH + app::INFO_WIDTH / 2, 248);

    char firmwareText[32];
    snprintf(firmwareText, sizeof(firmwareText), "FW %s %s", __DATE__, __TIME__);
    centerText(firmwareText,
               app::TEMPERATURE_WIDTH + app::INFO_WIDTH / 2, 291);
  } while (panel.nextPage());

  panel.hibernate();
  digitalWrite(app::EPD_POWER_PIN, LOW);
  Serial0.println("[display] refresh complete");
}

}  // namespace

namespace display {

int readBatteryPercent() {
  analogReadResolution(12);
  analogSetPinAttenuation(app::BATTERY_ADC_PIN, ADC_11db);
  uint32_t totalMillivolts = 0;
  for (uint8_t sample = 0; sample < 8; ++sample) {
    totalMillivolts += analogReadMilliVolts(app::BATTERY_ADC_PIN);
    delay(5);
  }
  const float adcVoltage =
      static_cast<float>(totalMillivolts) / 8.0f / 1000.0f;
  const float batteryVoltage = adcVoltage * 2.0f;
  const int percent = static_cast<int>(
      (batteryVoltage - 3.3f) * 100.0f / 0.9f + 0.5f);
  return constrain(percent, 0, 100);
}

void render(const app::TemperatureData& temperatures,
            const struct tm* localTime,
            int batteryPercent,
            bool otaActive) {
  Serial0.println("[display] rendering");
  powerOnDisplay();
  renderPage(temperatures, localTime, batteryPercent, otaActive);
}

void clearOtaMarker(const app::TemperatureData& temperatures,
                    const struct tm* localTime,
                    int batteryPercent) {
  render(temperatures, localTime, batteryPercent, false);
}

}  // namespace display
