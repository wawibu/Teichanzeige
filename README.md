# Projekt: Teichanzeige (E-Ink Küche)

Firmware für ein ESP32 CrowPanel E-Ink 4.2" Display, welches die Wassertemperatur des Schwimmteiches anzeigt.

## Hardware
- Mikrocontroller: ESP32-S3-WROOM-1-N8R8, 8MB Flash, 8MB PSRAM
- Display-Modul: Elecrow CrowPanel 4.2" E-Paper HMI Display (Hardware-Revision V1.2)
- Display-Typ: Active Matrix Electrophoretic Display (AM EPD), reflektierend (ohne Hintergrundbeleuchtung)
- Display-Größe & Auflösung: 4,2 Zoll, 400 × 300 Pixel (Querformat)
- Aktiver Anzeigebereich: 84,8 × 63,6 mm (Pixelabstand: 0,212 × 0,212 mm)
- Farben & Refresh: Schwarz/Weiß, unterstützt Full Refresh und Partial Refresh (Waveforms im OTP-Speicher des Treibers)
- Display-Controller: UC8276C (Paneltyp SE0420NQ04)
- Display-Ansteuerung: GxEPD2-Treiber `GxEPD2_420_SE0420NQ04` über Hardware-SPI
- Display-Pinbelegung (intern):
  - `EPD_POWER` (Display-Stromversorgung): GPIO 7 (muss vor Initialisierung auf `HIGH` gesetzt und vor Deep Sleep auf `LOW` geschaltet werden)
  - `SPI_SCK`: GPIO 12
  - `SPI_MOSI`: GPIO 11
  - `EPD_CS`: GPIO 45
  - `EPD_DC`: GPIO 46
  - `EPD_RST`: GPIO 47
  - `EPD_BUSY`: GPIO 48
  - BUSY-Signal des UC8276C: Active-Low
- Stromversorgung, Akkumessung & Betriebsbereich:
  - USB Type-C (5 V, Programmierung & Betrieb) oder Batterieanschluss BAT (JST SH1.0-2P, 2,2 – 3,7 V LiPo)
  - Akkustand-Messung: Externer Spannungsteiler (z. B. 2× 100 kΩ, Verhältnis 1:2) von `VBAT` auf einen freien ADC1-fähigen GPIO der 2×10-Pin-Leiste (z. B. GPIO 3 oder GPIO 8)
  - Betriebstemperatur: 0 °C bis 50 °C (Lagertemperatur: -25 °C bis 70 °C)
- Interface: UART0, BAT (JST SH1.0-2P), 2×10-Pin GPIO-Leiste, TF/MicroSD-Kartensteckplatz
- Buttons & Pinbelegung (alle Active-Low / RTC-fähig):
  - Exit Button: GPIO 1
  - Menu Button (für Deep-Sleep-Wakeup): GPIO 2
  - Rotary Switch Down: GPIO 4
  - Rotary Switch Press (OK): GPIO 5
  - Rotary Switch Up: GPIO 6
  - Weitere Tasten: 1× RESET Button, 1× BOOT Button


## Funktion
- Die Firmware-Version wird aus dem Build-Zeitstempel gebildet
- Deep Sleep kann in platformio.ini als define konfiguriert werden. Dieses ist am Anfang auf FALSE und somit ist der DeepSleep nicht aktiviert.
- Ist Deep Sleep aktiviert, gelten folgende Regeln:
  - Aktive Zeit: 07:00 bis 22:00 Uhr (Aktualisierung alle 30 Minuten).
  - Nachtmodus: 22:00 bis 07:00 Uhr kompletter Deep Sleep
  - Anzeigeinhalte:
    - Aktuelle Teichtemperatur (sehr große Schrift, aus 5 Metern Entfernung gut lesbar)
    - Min- und Max-Temperatur der letzten 24 Stunden (mittelgroß).
    - Akkustand in Prozent (%) sowie Datum & Uhrzeit der letzten Aktualisierung (normale Schriftgröße).
    - Firmware Version in normaler Schriftgöße.
  - NTP wird bei jedem Aufwachen zur Zeitsynchronisation abgefragt
  - kein OTA im regulären Wake-up-Zyklus
  - Wake Up über Taste Menu möglich. In dem Falle bleibt der ESP 5 Minuten an und ermöglicht ein OTA Update. In dieser Zeit wird auf dem Display oben rechts 'OTA' angezeigt. Geht der ESP nach 5 Minuten wieder in den DeepSleep wird die Anzeige OTA auf dem Display wieder gelöscht.
- Ist Deep Sleep nicht aktiviert, wird an der seriellen Konsole jede Sekunde ein Punkt ausgegeben. Ebenso werden beim Empfang neuer MQTT NAchrichten diese über die Serielle Schnittstelle ausgegeben
- WLAN-Verbindung über DHCP. Bei Verbindungsverlust erfolgen erneute, nicht blockierende Verbindungsversuche. Liegt der RSSI drei Prüfungen hintereinander (je 10 Sekunden) unter −80 dBm, wird WLAN getrennt und neu verbunden. Prüfung erfolgt nur ohne DeepSleep.
- NTP wird immer (mit und ohne DeepSleep) verwendet, Zeitzone ist Europe/Berlin
- MQTT Werte werden vom Broker abgeholt und angezeigt
- OTA wird nach dem Start aktiviert (ohne DeepSleep dauerhaft, mit DeepSleep nach Wake-up über die Menu-Taste). Das konfigurierte OTA-Passwort ist leer, daher ist OTA im lokalen Netzwerk **nicht authentifiziert**. Verwende es nur in einem vertrauenswürdigen Netzwerk.


## Display Design
- Display wird im Querformat genutzt
- Alle Temperaturwerte werden im Format ##.#°C angezeigt. Negative Werte entsprechend mit Minus
- Die aktuelle Temperatur belegt 300px x 300px (linker Bereich des Display) und wird in schwarzer Schrift angezeigt
Der rechte Bereich (100px Breite) gliedert sich wie folgt von oben nach unten
- Anzeige OTA in weißer Schrift auf schwarzen Untergrund (Höhe 40 px)
- Min Temp in schwarzer Schrift (Höhe 90 px)
- Max Temp in schwarzer Schrift (Höhe 90 px)
- Datum / Uhrzeit / Akkustand im Format DD.MMM YY - HH:MM - xxx% in schwarzer Schrift (Höhe 40 px)
- Firmware in schwarzer Schrift (Höhe 40 px)

## MQTT-Schnittstelle

Alle MQTT-Werte sind Strings und wurden retianed veröffentlicht. Temperaturwerte haben zwei Nachkommastellen.

| Topic | Inhalt |
| --- | --- |
| `teich/temperatur/aktuell` | Aktuelle Temperatur in °C |
| `teich/temperatur/minyear` | JSON-Array mit Monatsminima in °C, Reihenfolge Januar bis Dezember; fehlende Monate sind `-999` |
| `teich/temperatur/maxyear` | JSON-Array mit Monatsmaxima in °C, Reihenfolge Januar bis Dezember; fehlende Monate sind `-999` |
| `teich/temperatur/min24h` | Minimum der letzten 720 Messungen in °C |
| `teich/temperatur/max24h` | Maximum der letzten 720 Messungen in °C |

Der Broker kann ohne Zugangsdaten oder mit Benutzername und Passwort verwendet werden. Ein MQTT-Client erhält eine eindeutige ID aus der Chip-ID.
Die Monats-Minima und -Maxima werden zunächst nur empfangen und zwischengespeichert; eine Monatsansicht ist späterer Entwicklungsstand.

## Zugangsdaten

`include/secrets.h` enthält die lokale Konfiguration und wird nicht versioniert.
Kopiere für eine neue Installation `include/secrets.example.h` nach `include/secrets.h` und trage dort WLAN- und MQTT-Daten ein. Die Datei enthält auch `OTA_PASSWORD` und `RECOVERY_AP_PASSWORD`. Ein leeres `OTA_PASSWORD` entspricht einer OTA-Installation ohne Passwort. Für den Recovery-AP muss `RECOVERY_AP_PASSWORD` vor der Nutzung gesetzt werden; 8 bis 63 Zeichen sind erforderlich.
Bei WLAN-Verbindungsverlust startet die Firmware automatisch einen Recovery-AP.

## Bauen und Flashen

Das Projekt verwendet Visual Studio Code mit PlatformIO. Die Bibliotheken werden über `platformio.ini` installiert.

1. Konfiguriere `include/secrets.h`.
2. Baue mit `pio run -e teichanzeige`.

Der serielle Monitor verwendet 115200 Baud und ist mit UART0 zu verbinden. Die Startmeldungen zeigen, ob die Firmware beim Display-Start, WLAN, NTP oder MQTT stehen bleibt.

## Goldene Regel
- Jede Funktion enthält in der Header Datei eine Beschreibung in DE.
- Im Code gibt es saubere und logische Dokumentationen
- Es werden keine Annahmen getroffen. Wenn Punkte unklar sind, werden diese erfragt und anschließen hier ins Readme.md übernommen.
- Der Code soll so simpel und einfach wie möglich sein. Keine Unnötige Komplezität in den Code einbauen.
- Funktionen werden sinnvoll unter ./include/ mit eigenen Headerdateien ausgelagert
