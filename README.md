# Teichanzeige

Die Teichanzeige zeigt aktuelle sowie minimale und maximale Wassertemperaturen
auf einem 4,2-Zoll-E-Paper-Display an. Die Temperaturwerte werden über MQTT
empfangen; der Ladezustand kommt vom MAX17048-Akkumesssensor. Datum und Uhrzeit
werden per NTP synchronisiert. Je nach Betriebsmodus bleibt das Gerät dauerhaft
aktiv oder aktualisiert die Anzeige in Intervallen und wechselt dazwischen in
den Deep Sleep, um Energie zu sparen.

## Funktionen

- Hochformatdarstellung mit 300 × 400 logischen Pixeln; das Display ist um
  180° gedreht.
- Anzeige der aktuellen Temperatur sowie der MQTT-Werte für Minimum und
  Maximum der letzten 24 Stunden.
- Akkustandsanzeige über den MAX17048. Bei fehlendem oder ungültigem Messwert
  bleibt das Batteriesymbol leer und „Akku“ wird invertiert dargestellt.
- Anzeige des lokalen Aktualisierungszeitpunkts in der Zeitzone
  Europe/Berlin.
- Verbindung mit WLAN, NTP und MQTT. WLAN-Verbindungsversuche sind zeitlich
  begrenzt; fehlen WLAN oder MQTT-Daten, wird die Anzeige trotzdem aktualisiert
  und das Gerät kann regulär weiterarbeiten.
- OTA-Firmware-Updates über WLAN.
- Ein Deep-Sleep-Zeitplan mit Anzeigeaktualisierung tagsüber. Außerhalb des
  Zeitfensters schläft das Gerät bis zum nächsten Startzeitpunkt.
- Die Menu-Taste (GPIO 2) kann das Gerät aus dem Deep Sleep wecken und einen
  OTA-Zeitraum von bis zu fünf Minuten starten. Die Exit-Taste ist derzeit
  nicht als Wake-up-Eingang eingerichtet.

## Hardware

Das Projekt ist für ein CrowPanel ESP32-S3 mit 4,2-Zoll-E-Paper-Display und
400 × 300 Panelauflösung ausgelegt.

| Funktion | Anschluss |
| --- | --- |
| Displayversorgung | GPIO 7 |
| Display SPI MOSI / CLK | GPIO 11 / GPIO 12 |
| Display CS / DC / RST / BUSY | GPIO 45 / GPIO 46 / GPIO 47 / GPIO 48 |
| MAX17048 SDA / SCL | GPIO 8 / GPIO 14 |
| Menu-Wake-up-Taste | GPIO 2, aktiv LOW |

Der Firmware-Build verwendet den für die verbaute Displayrevision konfigurierten
GxEPD2-Treiber. Änderungen an Pins oder Panelrevision müssen mit der konkreten
Hardware abgeglichen werden.

## Projekt konfigurieren

1. Erstelle die lokale Konfigurationsdatei:

   ```sh
   cp include/secrets.example.h include/secrets.h
   ```

2. Trage in `include/secrets.h` WLAN-SSID und -Passwort, MQTT-Broker, Port,
   Zugangsdaten sowie optional OTA- und Recovery-AP-Passwörter ein.
3. `include/secrets.h` wird von Git ignoriert und darf keine Zugangsdaten
   enthalten, die veröffentlicht werden sollen.

Die Beispielkonfiguration enthält auch Felder für eine statische IP-Adresse.
Der aktuelle Netzwerkcode verwendet DHCP; diese statischen IP-Felder werden
derzeit nicht angewendet.

Die MQTT-Daten werden von diesen Topics gelesen:

| Topic | Verwendung |
| --- | --- |
| `teich/temperatur/aktuell` | Aktuelle Temperatur |
| `teich/temperatur/min24h` | Minimum der letzten 24 Stunden |
| `teich/temperatur/max24h` | Maximum der letzten 24 Stunden |
| `teich/temperatur/minyear` | Jahres-Minimalwerte |
| `teich/temperatur/maxyear` | Jahres-Maximalwerte |

Die drei für die Hauptanzeige benötigten Werte werden beim Start aus MQTT
empfangen. Für die Anzeige des 24-Stunden-Bereichs werden `aktuell`, `min24h`
und `max24h` verwendet.

## Betriebsmodi

Der Modus wird über `DEEP_SLEEP_ENABLED` in `platformio.ini` gewählt. Im
aktuellen Projektstand ist Deep Sleep aktiviert (`1`).

### Deep Sleep aktiviert

Bei `DEEP_SLEEP_ENABLED=1` verbindet sich das Gerät bei jedem Aufwachen mit dem
WLAN, synchronisiert wenn möglich die Uhrzeit, empfängt MQTT-Werte, liest den
Akkustand und aktualisiert das Display. Tagsüber ist das aktive Zeitfenster
08:00 bis 20:00 Uhr; die regulären Aktualisierungen erfolgen jeweils zum
nächsten 30-Minuten-Zeitpunkt. Außerhalb des Fensters schläft das Gerät bis
08:00 Uhr. Wenn keine gültige Uhrzeit verfügbar ist, wird als Rückfallintervall
30 Minuten verwendet.

Beim Menu-Wake-up wird zusätzlich OTA gestartet. Die fünf Minuten werden ab
dem Start dieses Wake-up-Zyklus gezählt, also einschließlich WLAN- und
Zeitsynchronisierung.

Vor dem Deep Sleep wird der E-Paper-Controller in den Hibernate-Modus versetzt
und die Panelversorgung über GPIO 7 abgeschaltet. Nach einem Deep-Sleep-
Aufwachen erfolgt deshalb ein vollständiger Display-Refresh.

### Deep Sleep deaktiviert

Bei `DEEP_SLEEP_ENABLED=0` bleibt der ESP32 aktiv. MQTT und OTA werden
fortlaufend bedient. Relevante MQTT-Änderungen werden gebündelt: Das Display
wird nach 500 ms ohne weitere Änderung aktualisiert, spätestens jedoch zwei
Sekunden nach Beginn einer Änderungsserie. Der Akkustand wird unmittelbar vor
dem zusammengefassten Refresh neu gelesen.

In diesem Modus wird nach dem initialen vollständigen Refresh ein Partial
Refresh verwendet. Nach 20 partiellen Aktualisierungen wird ein vollständiger
Refresh ausgeführt. Die Panelversorgung bleibt für diese Funktion aktiv; der
Ruhestrom und die Bildqualität sollten an der verwendeten Hardware geprüft
werden.

## Display und Schriftarten

Das Display verwendet eine lokal bereitgestellte TTF-Familie. Die Original-
TTF-Dateien gehören in den ignorierten Ordner `font/` und werden nicht in Git
eingecheckt. Die für die Firmware benötigten monochromen Fontdaten liegen in
`include/generated_fonts/`; die TTF-Dateien werden zum Kompilieren nicht
benötigt.

Die Anzeige wird in `src/display.cpp` gezeichnet. Temperaturwerte verwenden
Dezimalkommas; Gradzeichen und typografischer Mittelpunkt werden separat
gezeichnet. Die aktuelle Temperatur nutzt die größte passende verfügbare
Größe und wird bei Bedarf verkleinert, damit Wert und Einheit in die
Anzeigefläche passen.

## Build und Upload

Benötigt werden PlatformIO Core oder die PlatformIO-Erweiterung für Visual
Studio Code.

Firmware bauen:

```sh
pio run -e teichanzeige
```

Firmware auf das angeschlossene Board laden:

```sh
pio run -e teichanzeige -t upload
```

Serielle Ausgabe mit 115200 Baud öffnen:

```sh
pio device monitor -e teichanzeige
```

Der PlatformIO-Build-Ordner `.pio/` ist lokal und wird von Git ignoriert.
