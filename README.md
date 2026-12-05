# Projekt: Teichanzeige (E-Ink Küche)

## Ziel & Funktion
Batteriebetriebenes E-Ink-Display für die Küche zur Anzeige der aktuellen Teichtemperatur.
- **Aktive Zeit:** 08:00 bis 20:00 Uhr (Aktualisierung alle 30 Minuten).
- **Nachtmodus:** 20:00 bis 08:00 Uhr kompletter Deep Sleep (12 Stunden).
- **Anzeigeinhalte:**
  - Aktuelle Teichtemperatur (sehr große Schrift, aus 5 Metern Entfernung gut lesbar, z. B. U8g2-Font `u8g2_font_logisoso78_tn` oder `u8g2_font_inb63_mn`).
  - Min- und Max-Temperatur der letzten 24 Stunden (mittelgroß).
  - Akkustand in Prozent (%) sowie Datum & Uhrzeit der letzten Aktualisierung (normale Schriftgröße).

## Hardware: Elecrow CrowPanel ESP32-S3 4.2" E-Paper HMI
- **MCU:** ESP32-S3
- **Display:** 4,2 Zoll Schwarz/Weiß (400 x 300 Pixel), SPI-Interface.
- **Display-Treiber (GxEPD2):**
  - Board-Revision **V1.0**: `GxEPD2_420_GDEY042T81` (Controller SSD1683)
  - Board-Revision **V1.2**: `GxEPD2_420_GYE042A87` / `GxEPD2_420` (Controller UC8276C)
  *(Hinweis: Treiber-Definition im Code leicht umschaltbar halten!)*

## Exakte Pin-Belegung (CrowPanel 4.2")
- **E-Paper Power Enable:** `GPIO 7` -> MUSS vor Display-Init auf `HIGH` gesetzt und vor dem Deep Sleep zwingend auf `LOW` geschaltet werden!
- **SPI MOSI (DIN):** `GPIO 11`
- **SPI CLK:** `GPIO 12`
- **SPI CS:** `GPIO 45`
- **E-Paper DC:** `GPIO 46`
- **E-Paper RST:** `GPIO 47`
- **E-Paper BUSY:** `GPIO 48`
- **Akku-Spannungsmessung (ADC):** `GPIO 3` (über externen 1:1 Spannungsteiler 100k/100k an 2000mAh LiPo, Umrechnung 3.3V = 0% bis 4.2V = 100%).

## Netzwerk, Zeit & MQTT-Spezifikation
- **WLAN & Zeit:** Schneller Verbindungsaufbau (statische IP optional), Zeitabgleich per NTP (`pool.ntp.org`, Zeitzone `CET-1CEST,M3.5.0,M10.5.0/3`).
- **MQTT:** Verbindung zum lokalen Broker (Port 1883). Alle Topics sind auf dem Broker als **Retained** gespeichert, damit beim kurzen Aufwachen sofort Werte empfangen werden (Timeout max. 5 Sekunden, falls Broker nicht erreichbar).
  - Topic Aktuell: `teich/temperatur/aktuell`
  - Topic 24h Min: `teich/temperatur/min24h`
  - Topic 24h Max: `teich/temperatur/max24h`
- **Stromspar-Logik:**
  1. Aufwachen -> `GPIO 7` HIGH -> WLAN & NTP verbinden.
  2. Ist Uhrzeit zwischen 20:00 und 07:55 Uhr -> Display nicht aktualisieren, `GPIO 7` LOW, exakte Sekunden bis 08:00 Uhr berechnen und `esp_deep_sleep_start()`.
  3. Tagsüber (08:00–20:00 Uhr): MQTT-Werte abholen, Akku-ADC lesen, Display im Full-Refresh aktualisieren, `display.hibernate()`, `GPIO 7` LOW, für exakt 30 Minuten (oder bis zur nächsten vollen/halben Stunde) in den Deep Sleep gehen.

### Konfiguration
WLAN-Zugangsdaten, optionale statische IP-Adresse und MQTT-Broker-Zugangsdaten stehen in `include/secrets.h`. Die Datei ist von Git ausgeschlossen. Als Vorlage dient `include/secrets.example.h`; die Werte aus der Vorlage in `secrets.h` übernehmen und an das eigene Netzwerk anpassen. Bei `useStaticIp = false` werden IP-Adresse, Gateway, Subnetzmaske und DNS automatisch bezogen. Ohne gültige Zugangsdaten zeigt das Gerät eine kurze Fehlermeldung und schläft anschließend weiter.

Die Board-Revision wird am Anfang von `src/main.cpp` ausgewählt. Standardmäßig ist `BOARD_REV_V1_0` aktiviert; für die Revision V1.2 stattdessen `BOARD_REV_V1_2` aktivieren.