#pragma once

#include <time.h>
#include "app_config.h"

namespace display {

enum class WakeupCause {
  ColdStart,
  Timer,
  MenuButton,
  Other
};

// Rendert das 300x400 Hochformat mit Temperaturen, Akku und Aktualisierungszeit.
// Aufruf: nach WLAN-/MQTT-Aktualisierung; protokolliert genau einen Hardwarerefresh.
// Rueckgabe: keine.
void render(const app::TemperatureData& temperatures,
            const struct tm* localTime,
            int batteryPercent,
            bool otaActive,
            WakeupCause wakeupCause);

}  // namespace display
