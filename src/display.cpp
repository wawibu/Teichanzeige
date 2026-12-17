#include "display.h"

#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {

using PanelDriver = GxEPD2_420_SE0420NQ04;

constexpr int16_t LOGICAL_WIDTH = app::DISPLAY_HEIGHT;
constexpr int16_t LOGICAL_HEIGHT = app::DISPLAY_WIDTH;
constexpr int16_t SIDE_MARGIN = 12;
constexpr int16_t CONTENT_WIDTH = LOGICAL_WIDTH - 2 * SIDE_MARGIN;
constexpr int16_t MAIN_VALUE_CENTER_Y = 134;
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
U8G2_FOR_ADAFRUIT_GFX fonts;

// Zeichnet UTF-8-Text horizontal um die angegebene Mitte.
// Aufruf: von den Renderhelfern; Rückgabe: keine.
void centerText(const char* text, int16_t centerX, int16_t baseline) {
  const int16_t width = fonts.getUTF8Width(text);
  fonts.drawUTF8(centerX - width / 2, baseline, text);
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
  panel.setRotation(1);
  if (partialRefresh) {
    panel.setPartialWindow(0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT);
  } else {
    panel.setFullWindow();
  }
}

// Bereitet den RAM-Framebuffer und die Schrift vor, ohne das Panel einzuschalten.
// Aufruf: vor dem Zeichnen eines neuen Bildes; Rückgabe: keine.
void prepareCanvas() {
  panel.setRotation(1);
  panel.setFullWindow();
  fonts.begin(panel);
  fonts.setFontMode(1);
  fonts.setForegroundColor(GxEPD_BLACK);
  fonts.setBackgroundColor(GxEPD_WHITE);
}

// Zeichnet den aktuellen Messwert in der größten passenden Logisoso-Schrift.
// Aufruf: aus drawPageContents; Rückgabe: keine.
void drawCurrentTemperature(const app::TemperatureData& temperatures) {
  if (!temperatures.hasCurrent) {
    drawMissingValue(LOGICAL_WIDTH / 2, MAIN_VALUE_CENTER_Y, 48, 4);
    return;
  }

  char number[24];
  snprintf(number, sizeof(number), "%.1f", temperatures.current);
  useDecimalComma(number);

  char* decimalComma = strchr(number, ',');
  if (decimalComma == nullptr) {
    drawMissingValue(LOGICAL_WIDTH / 2, MAIN_VALUE_CENTER_Y, 48, 4);
    return;
  }
  *decimalComma = '\0';

  const bool negative = number[0] == '-';
  const char* integerDigits = number + (negative ? 1 : 0);
  const char* fractionalDigit = decimalComma + 1;
  const uint8_t* const candidateFonts[] = {
      u8g2_font_logisoso78_tn,
      u8g2_font_logisoso62_tn,
      u8g2_font_logisoso50_tn,
      u8g2_font_logisoso42_tn,
      u8g2_font_logisoso38_tn};
  const int8_t candidateSizes[] = {78, 62, 50, 42, 38};

  const uint8_t* selectedFont = nullptr;
  int16_t integerWidth = 0;
  int16_t fractionalWidth = 0;
  int16_t minusWidth = 0;
  int16_t fontSize = candidateSizes[0];
  for (size_t index = 0; index < sizeof(candidateFonts) / sizeof(candidateFonts[0]);
       ++index) {
    fonts.setFont(candidateFonts[index]);
    integerWidth = fonts.getUTF8Width(integerDigits);
    fractionalWidth = fonts.getUTF8Width(fractionalDigit);
    minusWidth = negative ? std::max<int16_t>(12, fonts.getUTF8Width("0") / 2) : 0;
    fontSize = candidateSizes[index];

    fonts.setFont(u8g2_font_helvB18_tf);
    const int16_t unitWidth = fonts.getUTF8Width("C") + 12;
    const int16_t totalWidth = minusWidth + integerWidth + 14 +
                               fractionalWidth + 6 + unitWidth;
    if (totalWidth <= CONTENT_WIDTH ||
        index + 1 == sizeof(candidateFonts) / sizeof(candidateFonts[0])) {
      selectedFont = candidateFonts[index];
      break;
    }
  }

  fonts.setFont(selectedFont);
  fonts.setFont(u8g2_font_helvB18_tf);
  const int16_t cWidth = fonts.getUTF8Width("C");
  const int16_t unitWidth = cWidth + 12;
  const int16_t totalWidth = minusWidth + integerWidth + 14 +
                             fractionalWidth + 6 + unitWidth;
  int16_t cursorX = (LOGICAL_WIDTH - totalWidth) / 2;
  fonts.setFont(selectedFont);

  const int16_t baseline = std::min<int16_t>(
      MAIN_VALUE_BOTTOM - 8,
      MAIN_VALUE_CENTER_Y +
          (fonts.getFontAscent() + fonts.getFontDescent()) / 2);
  const int16_t minusThickness = std::max<int16_t>(3, fontSize / 12);
  if (negative) {
    panel.fillRect(cursorX + 2, baseline - fontSize / 3,
                   minusWidth - 4, minusThickness, GxEPD_BLACK);
    cursorX += minusWidth;
  }

  fonts.drawUTF8(cursorX, baseline, integerDigits);
  cursorX += integerWidth;
  panel.fillCircle(cursorX + 4, baseline - 2, 3, GxEPD_BLACK);
  panel.drawLine(cursorX + 6, baseline, cursorX + 2, baseline + 7, GxEPD_BLACK);
  cursorX += 14;
  fonts.drawUTF8(cursorX, baseline, fractionalDigit);
  cursorX += fractionalWidth + 6;

  const int16_t degreeCenterY = baseline - fontSize * 3 / 4;
  panel.drawCircle(cursorX + 3, degreeCenterY, 3, GxEPD_BLACK);
  fonts.setFont(u8g2_font_helvB18_tf);
  fonts.drawUTF8(cursorX + 9, baseline - fontSize * 2 / 5, "C");
}

// Zeichnet eine Temperatur mit Komma und Gradzeichen in einer Spalte.
// Aufruf: für Min- und Max-Wert aus drawPageContents; Rückgabe: keine.
void drawColumnTemperature(bool available,
                           float value,
                           int16_t centerX,
                           int16_t baseline) {
  if (!available) {
    drawMissingValue(centerX, baseline - 8, 28, 3);
    return;
  }

  char text[24];
  snprintf(text, sizeof(text), "%.1f \xC2\xB0" "C", value);
  useDecimalComma(text);

  const uint8_t* const candidateFonts[] = {
      u8g2_font_helvB18_tf, u8g2_font_helvB14_tf, u8g2_font_helvB12_tf};
  for (const uint8_t* font : candidateFonts) {
    fonts.setFont(font);
    if (fonts.getUTF8Width(text) <= CONTENT_WIDTH / 2 - 12) {
      centerText(text, centerX, baseline);
      return;
    }
  }
  centerText(text, centerX, baseline);
}

// Zeichnet Batteriesymbol und Ladezustand; bei Messfehler wird „Akku“ invertiert.
// Aufruf: aus drawPageContents; Rückgabe: keine.
void drawBattery(int batteryPercent) {
  fonts.setFont(u8g2_font_helvB12_tf);
  char label[24];
  if (batteryPercent < 0) {
    snprintf(label, sizeof(label), "Akku");
  } else {
    snprintf(label, sizeof(label), "Akku %d %%", batteryPercent);
  }

  const int16_t textWidth = fonts.getUTF8Width(label);
  const int16_t labelWidth = textWidth + (batteryPercent < 0 ? 8 : 0);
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
    fonts.setForegroundColor(GxEPD_WHITE);
    fonts.drawUTF8(labelX + 4, 369, label);
    fonts.setForegroundColor(GxEPD_BLACK);
  } else {
    fonts.drawUTF8(labelX, 369, label);
  }
}

// Erzeugt den lokalen Zeitstempel dieses Display-Refreshs.
// Aufruf: einmal vor dem Seitenrendern; schreibt das Ergebnis in den Ausgabepuffer.
void formatRefreshTimestamp(const struct tm* localTime,
                            char* text,
                            size_t textSize);

// Zeichnet alle Felder in den RAM-Framebuffer; das Panel bleibt dabei aus.
// Aufruf: vor panel.nextPage(); Rueckgabe: keine.
void drawPageContents(const app::TemperatureData& temperatures,
                      const char* timestampText,
                      int batteryPercent,
                      bool otaActive) {
  panel.fillScreen(GxEPD_WHITE);

  fonts.setFont(u8g2_font_helvB24_tf);
  centerText("Teichtemperatur", LOGICAL_WIDTH / 2, 38);
  if (otaActive) {
    panel.fillRect(LOGICAL_WIDTH - SIDE_MARGIN - 30, 12, 30, 18,
                   GxEPD_BLACK);
    fonts.setFont(u8g2_font_helvB12_tf);
    fonts.setForegroundColor(GxEPD_WHITE);
    centerText("OTA", LOGICAL_WIDTH - SIDE_MARGIN - 15, 26);
    fonts.setForegroundColor(GxEPD_BLACK);
  }

  drawCurrentTemperature(temperatures);
  panel.drawFastHLine(SIDE_MARGIN, 222, CONTENT_WIDTH, GxEPD_BLACK);

  fonts.setFont(u8g2_font_helvB14_tf);
  centerText("Letzte 24 h", LOGICAL_WIDTH / 2, 250);
  fonts.setFont(u8g2_font_helvB12_tf);
  centerText("Min", LOGICAL_WIDTH / 4, 280);
  centerText("Max", LOGICAL_WIDTH * 3 / 4, 280);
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
  fonts.setFont(u8g2_font_helvB10_tf);
  centerText(timestampText, LOGICAL_WIDTH / 2, LOGICAL_HEIGHT - 8);
}

// Erzeugt den lokalen Zeitstempel dieses Display-Refreshs.
// Aufruf: einmal vor dem Seitenrendern; Rückgabe: formatierter Stand-Text.
void formatRefreshTimestamp(const struct tm* localTime,
                           char* text,
                           size_t textSize) {
  struct tm refreshTime = {};
  const struct tm* timestamp = localTime;
  const time_t now = time(nullptr);
  if (now >= 1704067200 && localtime_r(&now, &refreshTime) != nullptr) {
    timestamp = &refreshTime;
  }

  if (timestamp == nullptr) {
    snprintf(text, textSize, "Stand --.--.---- \xC2\xB7 --:--");
    return;
  }
  if (strftime(text, textSize, "Stand %d.%m.%Y \xC2\xB7 %H:%M",
               timestamp) == 0) {
    snprintf(text, textSize, "Stand --.--.---- \xC2\xB7 --:--");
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

  char timestampText[40];
  formatRefreshTimestamp(localTime, timestampText, sizeof(timestampText));
  drawPageContents(temperatures, timestampText, batteryPercent, otaActive);

  const uint32_t refreshStartedAt = millis();
  powerOnDisplay(!partialRefresh, partialRefresh);
  while (panel.nextPage()) {
    drawPageContents(temperatures, timestampText, batteryPercent, otaActive);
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
