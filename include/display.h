#pragma once

#include <time.h>
#include "app_config.h"

namespace display {

// Liefert den Akkuanteil aus dem Batterieteiler ADC3.
// Aufruf: vor dem Rendern des Displayinhalts.
// Rueckgabe: Akkustand von 0 bis 100 Prozent.
int readBatteryPercent();

// Rendert das 400x300 Querformat mit Temperatur, Min/Max, Datum und Firmware.
// Aufruf: nach WLAN- und MQTT-Aktualisierung.
// Rueckgabe: keine.
void render(const app::TemperatureData& temperatures,
            const struct tm* localTime,
            int batteryPercent,
            bool otaActive);

// Loescht die OTA-Anzeige durch einen Vollbild-Refresh ohne OTA-Titel.
// Aufruf: nach Ablauf des 5-Minuten-OTA-Fensters.
// Rueckgabe: keine.
void clearOtaMarker(const app::TemperatureData& temperatures,
                   const struct tm* localTime,
                   int batteryPercent);

}  // namespace display
