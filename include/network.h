#pragma once

#include <time.h>
#include "app_config.h"

namespace network {

// Verbindet das WLAN per DHCP und startet bei Fehler den Recovery-AP.
// Aufruf: einmal in setup sowie nach WLAN-Verlust.
// Rueckgabe: true, wenn das WLAN verbunden ist.
bool connectWifi();

// Synchronisiert die Ortszeit per NTP mit der Zeitzone Europe/Berlin.
// Aufruf: nach erfolgreicher WLAN-Verbindung bei jedem Start oder Aufwachen.
// Rueckgabe: true, wenn eine gueltige Ortszeit verfuegbar ist.
bool synchronizeTime(struct tm& localTime);

// Verbindet MQTT, abonniert alle Temperaturtopics und empfaengt Retained-Werte.
// Aufruf: bei jedem Aktualisierungszyklus.
// Rueckgabe: true, wenn die Verbindung und alle benoetigten Abos eingerichtet sind.
bool receiveTemperatures(app::TemperatureData& temperatures);

// Fuehrt regelmaessige MQTT-, OTA- und WLAN-Pruefungen aus.
// Aufruf: wiederholt aus loop im nicht-deep-sleep-Modus.
// Rueckgabe: true, wenn neue gueltige sichtbare Temperaturdaten empfangen wurden.
bool update();

// Startet ArduinoOTA mit dem konfigurierten OTA-Passwort.
// Aufruf: nach dem Start und beim Menutasten-Wakeup.
// Rueckgabe: keine.
void startOta();

// Liefert den aktuellsten RSSI-Wert in dBm.
// Aufruf: fuer Diagnosen und WLAN-Schwellenpruefung.
// Rueckgabe: negativen RSSI oder 0, wenn WLAN nicht verbunden ist.
int rssi();

}  // namespace network
