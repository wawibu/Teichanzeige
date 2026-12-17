#pragma once

#include <Arduino.h>

namespace power {

// Schaltet das Display aus und startet den ESP32-Deep-Sleep.
// Aufruf: am Ende eines Deep-Sleep-Aktualisierungszyklus.
// Rueckgabe: keine.
void enterDeepSleep(uint64_t sleepSeconds);

// Aktiviert die Menutaste als Low-Active-Ext0-Wakeupquelle.
// Aufruf: vor enterDeepSleep.
// Rueckgabe: keine.
void enableMenuWake();

// Liefert die aufgewachte Quelle des ESP32.
// Aufruf: einmalig zu Beginn von setup.
// Rueckgabe: ESP_SLEEP_WAKEUP_UNDEFINED oder ESP_SLEEP_WAKEUP_EXT0/TIMER.
esp_sleep_source_t wakeSource();

// Berechnet die Schlafdauer bis zum naechsten 30-Minuten-Zeitpunkt.
// Aufruf: tagsueber nach dem Aktualisieren.
// Rueckgabe: Sekunden bis zum naechsten 30-Minuten-Zeitpunkt.
uint64_t secondsUntilNextHalfHour();

// Berechnet die Schlafdauer bis zur konfigurierten Startzeit (08:00 Uhr).
// Aufruf: außerhalb des aktiven Zeitfensters nach Ermittlung der Ortszeit.
// Rueckgabe: Sekunden bis 08:00 Uhr.
uint64_t secondsUntilEight();

}  // namespace power
