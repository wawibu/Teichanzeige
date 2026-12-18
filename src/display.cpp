#include "display.h"

#include <Adafruit_GFX.h>
#include <GxEPD2_BW.h>
#include <cstdio>
#include <cstring>

#include "generated_fonts/EYInterstateBold13.h"
#include "generated_fonts/EYInterstateBold40.h"
#include "generated_fonts/EYInterstateBold46.h"
#include "generated_fonts/EYInterstateBold51.h"
#include "generated_fonts/EYInterstateBold7.h"
#include "generated_fonts/EYInterstateBold9.h"
#include "generated_fonts/EYInterstateRegular5.h"

namespace {

using PanelDriver = GxEPD2_420_SE0420NQ04;

constexpr int16_t LOGICAL_WIDTH = app::DISPLAY_HEIGHT;
constexpr int16_t LOGICAL_HEIGHT = app::DISPLAY_WIDTH;
constexpr int16_t SIDE_MARGIN = 12;
constexpr int16_t CONTENT_WIDTH = LOGICAL_WIDTH - 2 * SIDE_MARGIN;
constexpr int16_t MAIN_VALUE_CENTER_Y = 134;
constexpr int16_t MAIN_VALUE_TOP = 53;
constexpr int16_t MAIN_VALUE_BOTTOM = 215;

#if !DEEP_SLEEP_ENABLED
bool displayReferenceValid = false;
uint8_t partialRefreshCount = 0;
#endif

GxEPD2_BW<PanelDriver, PanelDriver::HEIGHT> panel(
    PanelDriver(app::EPD_CS_PIN,
                app::EPD_DC_PIN,
                app::EPD_RST_PIN,
                app::EPD_BUSY_PIN));

int16_t textWidth(const GFXfont* font, const char* text) {
  panel.setFont(font);
  int16_t x = 0;
  int16_t y = 0;
  uint16_t width = 0;
  uint16_t height = 0;
  panel.getTextBounds(text, 0, 0, &x, &y, &width, &height);
  return static_cast<int16_t>(width);
}

void drawText(const GFXfont* font,
              const char* text,
              int16_t x,
              int16_t baseline,
              uint16_t foreground = GxEPD_BLACK,
              uint16_t background = GxEPD_WHITE) {
  panel.setFont(font);
  panel.setTextColor(foreground, background);
  panel.setCursor(x, baseline);
  panel.print(text);
}

void centerText(const GFXfont* font,
                const char* text,
                int16_t centerX,
                int16_t baseline) {
  panel.setFont(font);
  int16_t x = 0;
  int16_t y = 0;
  uint16_t width = 0;
  uint16_t height = 0;
  panel.getTextBounds(text, 0, baseline, &x, &y, &width, &height);
  drawText(font, text,
           centerX - (x + static_cast<int16_t>(width) / 2), baseline);
}

// Ersetzt das C-Dezimaltrennzeichen durch das im Display gewünschte Komma.
// Aufruf: nach der Temperaturformatierung; Rückgabe: keine.
void useDecimalComma(char* text) {
  char* decimalPoint = strchr(text, '.');
  if (decimalPoint != nullptr) {
    *decimalPoint = ',';
  }
}

// Zeichnet einen fehlenden Temperaturwert als zentrierten Gedankenstrich.
// Aufruf: wenn MQTT keinen gültigen Messwert geliefert hat; Rückgabe: keine.
void drawMissingValue(int16_t centerX,
                      int16_t centerY,
                      int16_t width,
                      int16_t thickness) {
  panel.fillRect(centerX - width / 2, centerY - thickness / 2,
                 width, thickness, GxEPD_BLACK);
}

// Schaltet Panelversorgung ein und initialisiert den UC8276C ohne sichtbare Ausgabe.
// Aufruf: nachdem das vollständige Bild im RAM liegt; Rückgabe: keine.
void powerOnDisplay(bool initial, bool partialRefresh) {
  pinMode(app::EPD_POWER_PIN, OUTPUT);
  digitalWrite(app::EPD_POWER_PIN, HIGH);
  delay(100);

  panel.init(0, initial);
  panel.setRotation(3);
  if (partialRefresh) {
    panel.setPartialWindow(0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT);
  } else {
    panel.setFullWindow();
  }
}

// Bereitet den RAM-Framebuffer und die Schrift vor, ohne das Panel einzuschalten.
// Aufruf: vor dem Zeichnen eines neuen Bildes; Rückgabe: keine.
void prepareCanvas() {
  panel.setRotation(3);
  panel.setFullWindow();
  panel.setFont(nullptr);
  panel.setTextSize(1);
  panel.setTextColor(GxEPD_BLACK, GxEPD_WHITE);
}

void drawTemperatureWithUnit(const char* number,
                             const GFXfont* numberFont,
                             const GFXfont* unitFont,
                             int16_t centerX,
                             int16_t baseline,
                             bool raisedUnit) {
  const int16_t numberWidth = textWidth(numberFont, number);
  const int16_t cWidth = textWidth(unitFont, "C");
  constexpr int16_t DEGREE_DIAMETER = 8;
  constexpr int16_t NUMBER_UNIT_GAP = 5;
  constexpr int16_t DEGREE_C_GAP = 3;
  const int16_t unitWidth = DEGREE_DIAMETER + DEGREE_C_GAP + cWidth;
  const int16_t totalWidth = numberWidth + NUMBER_UNIT_GAP + unitWidth;
  const int16_t numberX = centerX - totalWidth / 2;

  drawText(numberFont, number, numberX, baseline);

  const int16_t degreeX = numberX + numberWidth + NUMBER_UNIT_GAP;
  const int16_t fontHeight = numberFont->yAdvance;
  const int16_t unitBaseline =
      raisedUnit ? baseline - fontHeight * 2 / 5 : baseline;
  const int16_t degreeCenterY =
      raisedUnit ? baseline - fontHeight * 2 / 3 : baseline - 13;
  panel.drawCircle(degreeX + DEGREE_DIAMETER / 2, degreeCenterY, 3,
                   GxEPD_BLACK);
  drawText(unitFont, "C", degreeX + DEGREE_DIAMETER + DEGREE_C_GAP,
           unitBaseline);
}

void drawCurrentTemperature(const app::TemperatureData& temperatures) {
  if (!temperatures.hasCurrent) {
    drawMissingValue(LOGICAL_WIDTH / 2, MAIN_VALUE_CENTER_Y, 48, 4);
    return;
  }

  char number[24];
  snprintf(number, sizeof(number), "%.1f", temperatures.current);
  useDecimalComma(number);

  const GFXfont* const candidates[] = {
      &EYInterstate_Bold51pt7b,
      &EYInterstate_Bold46pt7b,
      &EYInterstate_Bold40pt7b,
  };
  const GFXfont* selectedFont = candidates[2];
  int16_t numberHeight = 0;
  int16_t selectedBoundsY = 0;
  for (const GFXfont* candidate : candidates) {
    panel.setFont(candidate);
    int16_t numberX = 0;
    int16_t candidateBoundsY = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    panel.getTextBounds(number, 0, 0, &numberX, &candidateBoundsY,
                        &width, &height);
    const int16_t totalWidth =
        static_cast<int16_t>(width) + 5 + 8 + 3 +
        textWidth(&EYInterstate_Bold9pt7b, "C");
    selectedFont = candidate;
    numberHeight = static_cast<int16_t>(height);
    selectedBoundsY = candidateBoundsY;
    if (totalWidth <= CONTENT_WIDTH) {
      break;
    }
  }

  const int16_t availableHeight = MAIN_VALUE_BOTTOM - MAIN_VALUE_TOP + 1;
  const int16_t baseline =
      MAIN_VALUE_TOP + (availableHeight - numberHeight) / 2 -
      selectedBoundsY;
  drawTemperatureWithUnit(number, selectedFont, &EYInterstate_Bold9pt7b,
                          LOGICAL_WIDTH / 2, baseline, true);
}

void drawColumnTemperature(bool available,
                           float value,
                           int16_t centerX,
                           int16_t baseline) {
  if (!available) {
    drawMissingValue(centerX, baseline - 8, 28, 3);
    return;
  }

  char text[24];
  snprintf(text, sizeof(text), "%.1f", value);
  useDecimalComma(text);

  drawTemperatureWithUnit(text, &EYInterstate_Bold13pt7b,
                          &EYInterstate_Bold13pt7b,
                          centerX, baseline, false);
}

// Zeichnet Batteriesymbol und Ladezustand; bei Messfehler wird „Akku“ invertiert.
// Aufruf: aus drawPageContents; Rückgabe: keine.
void drawBattery(int batteryPercent) {
  const GFXfont* const font = &EYInterstate_Bold7pt7b;
  char label[24];
  if (batteryPercent < 0) {
    snprintf(label, sizeof(label), "Akku");
  } else {
    snprintf(label, sizeof(label), "Akku %d %%", batteryPercent);
  }

  const int16_t labelTextWidth = textWidth(font, label);
  const int16_t labelWidth =
      labelTextWidth + (batteryPercent < 0 ? 8 : 0);
  constexpr int16_t ICON_WIDTH = 25;
  constexpr int16_t ICON_GAP = 7;
  const int16_t groupWidth = ICON_WIDTH + ICON_GAP + labelWidth;
  const int16_t groupX = (LOGICAL_WIDTH - groupWidth) / 2;
  const int16_t iconY = 357;

  panel.drawRect(groupX, iconY, 21, 12, GxEPD_BLACK);
  panel.fillRect(groupX + 21, iconY + 4, 3, 4, GxEPD_BLACK);
  if (batteryPercent >= 0) {
    const int16_t fillWidth = 17 * constrain(batteryPercent, 0, 100) / 100;
    if (fillWidth > 0) {
      panel.fillRect(groupX + 2, iconY + 2, fillWidth, 8, GxEPD_BLACK);
    }
  }

  const int16_t labelX = groupX + ICON_WIDTH + ICON_GAP;
  if (batteryPercent < 0) {
    panel.fillRect(labelX, 355, labelWidth, 17, GxEPD_BLACK);
    drawText(font, label, labelX + 4, 369, GxEPD_WHITE, GxEPD_BLACK);
  } else {
    drawText(font, label, labelX, 369);
  }
}

void formatRefreshTimestamp(const struct tm* localTime,
                            char* dateText,
                            size_t dateTextSize,
                            char* timeText,
                            size_t timeTextSize);

void drawRefreshTimestamp(const char* dateText, const char* timeText) {
  const GFXfont* const font = &EYInterstate_Regular5pt7b;
  const int16_t dateWidth = textWidth(font, dateText);
  const int16_t timeWidth = textWidth(font, timeText);
  constexpr int16_t DOT_DIAMETER = 3;
  constexpr int16_t DOT_GAP = 7;
  const int16_t totalWidth =
      dateWidth + DOT_GAP + DOT_DIAMETER + DOT_GAP + timeWidth;
  int16_t cursorX = (LOGICAL_WIDTH - totalWidth) / 2;
  drawText(font, dateText, cursorX, LOGICAL_HEIGHT - 8);
  cursorX += dateWidth + DOT_GAP;
  panel.fillCircle(cursorX + DOT_DIAMETER / 2, LOGICAL_HEIGHT - 12,
                   DOT_DIAMETER / 2, GxEPD_BLACK);
  cursorX += DOT_DIAMETER + DOT_GAP;
  drawText(font, timeText, cursorX, LOGICAL_HEIGHT - 8);
}

// Zeichnet alle Felder in den RAM-Framebuffer; das Panel bleibt dabei aus.
// Aufruf: vor panel.nextPage(); Rueckgabe: keine.
void drawPageContents(const app::TemperatureData& temperatures,
                      const char* timestampDate,
                      const char* timestampTime,
                      int batteryPercent,
                      bool otaActive) {
  panel.fillScreen(GxEPD_WHITE);

  centerText(&EYInterstate_Bold13pt7b, "Teichtemperatur",
             LOGICAL_WIDTH / 2, 38);
  if (otaActive) {
    panel.fillRect(LOGICAL_WIDTH - SIDE_MARGIN - 30, 12, 30, 18,
                   GxEPD_BLACK);
    centerText(&EYInterstate_Bold7pt7b, "OTA",
               LOGICAL_WIDTH - SIDE_MARGIN - 15, 26);
  }

  drawCurrentTemperature(temperatures);
  panel.drawFastHLine(SIDE_MARGIN, 222, CONTENT_WIDTH, GxEPD_BLACK);

  centerText(&EYInterstate_Bold13pt7b, "Letzte 24 h",
             LOGICAL_WIDTH / 2, 250);
  centerText(&EYInterstate_Bold7pt7b, "Min", LOGICAL_WIDTH / 4, 280);
  centerText(&EYInterstate_Bold7pt7b, "Max", LOGICAL_WIDTH * 3 / 4, 280);
  panel.drawFastVLine(LOGICAL_WIDTH / 2, 262, 73, GxEPD_BLACK);
  drawColumnTemperature(temperatures.hasMinimum24h,
                        temperatures.minimum24h,
                        LOGICAL_WIDTH / 4,
                        323);
  drawColumnTemperature(temperatures.hasMaximum24h,
                        temperatures.maximum24h,
                        LOGICAL_WIDTH * 3 / 4,
                        323);

  panel.drawFastHLine(SIDE_MARGIN, 345, CONTENT_WIDTH, GxEPD_BLACK);
  drawBattery(batteryPercent);
  drawRefreshTimestamp(timestampDate, timestampTime);
}

void formatRefreshTimestamp(const struct tm* localTime,
                           char* dateText,
                           size_t dateTextSize,
                           char* timeText,
                           size_t timeTextSize) {
  struct tm refreshTime = {};
  const struct tm* timestamp = localTime;
  const time_t now = time(nullptr);
  if (now >= 1704067200 && localtime_r(&now, &refreshTime) != nullptr) {
    timestamp = &refreshTime;
  }

  if (timestamp == nullptr) {
    snprintf(dateText, dateTextSize, "Stand --.--.----");
    snprintf(timeText, timeTextSize, "--:--");
    return;
  }
  if (strftime(dateText, dateTextSize, "Stand %d.%m.%Y", timestamp) == 0) {
    snprintf(dateText, dateTextSize, "Stand --.--.----");
  }
  if (strftime(timeText, timeTextSize, "%H:%M", timestamp) == 0) {
    snprintf(timeText, timeTextSize, "--:--");
  }
}

}  // namespace

namespace display {

// Rendert den RAM-Puffer und führt einen Full- oder Partial-Refresh aus.
// Aufruf: nach Netzwerk- und Zeitaktualisierung.
// Rückgabe: keine.
void render(const app::TemperatureData& temperatures,
            const struct tm* localTime,
            int batteryPercent,
            bool otaActive,
            WakeupCause wakeupCause) {
  bool partialRefresh = false;
  bool periodicFullRefresh = false;
#if !DEEP_SLEEP_ENABLED
  periodicFullRefresh =
      displayReferenceValid &&
      partialRefreshCount >= app::FULL_REFRESH_AFTER_PARTIALS;
  partialRefresh = displayReferenceValid && !periodicFullRefresh;
#endif

  prepareCanvas();
  panel.firstPage();

  char timestampDate[24];
  char timestampTime[8];
  formatRefreshTimestamp(localTime, timestampDate, sizeof(timestampDate),
                         timestampTime, sizeof(timestampTime));
  drawPageContents(temperatures, timestampDate, timestampTime, batteryPercent,
                   otaActive);

  const uint32_t refreshStartedAt = millis();
  powerOnDisplay(!partialRefresh, partialRefresh);
  while (panel.nextPage()) {
    drawPageContents(temperatures, timestampDate, timestampTime,
                     batteryPercent, otaActive);
  }

#if DEEP_SLEEP_ENABLED
  panel.hibernate();
  digitalWrite(app::EPD_POWER_PIN, LOW);
#else
  panel.powerOff();
  displayReferenceValid = true;
  partialRefreshCount = partialRefresh
                            ? partialRefreshCount + 1
                            : 0;
#endif

  const char* wakeupName = "OTHER";
  const char* refreshReason = "controller reference unavailable";
  switch (wakeupCause) {
    case WakeupCause::ColdStart:
      wakeupName = "COLD_START";
      refreshReason = "no valid controller reference after power-up";
      break;
    case WakeupCause::Timer:
      wakeupName = "TIMER";
      refreshReason = "hibernate and GPIO7 power-off discard controller RAM";
      break;
    case WakeupCause::MenuButton:
      wakeupName = "MENU";
      refreshReason = "controller hibernated and panel supply was removed";
      break;
    case WakeupCause::Other:
      break;
  }
  if (partialRefresh) {
    refreshReason = "controller reference retained; partial waveform";
  } else if (periodicFullRefresh) {
    refreshReason = "periodic full refresh after partial updates";
  }
  Serial0.printf("[display] wake=%s mode=%s reason=%s duration_ms=%lu\n",
                 wakeupName,
                 partialRefresh ? "PARTIAL" : "FULL",
                 refreshReason,
                 static_cast<unsigned long>(millis() - refreshStartedAt));
}

}  // namespace display
