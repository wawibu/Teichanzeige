# Teichanzeige

Der Akkustand wird über einen MAX17048-Ladungsmesser per I2C ermittelt:
SDA an GPIO 8, SCL an GPIO 14. Bei fehlendem oder ungültigem Messwert wird
„Akku“ auf dem Display weiß auf schwarzem Grund dargestellt.

Der Betriebsmodus wird in `platformio.ini` über `DEEP_SLEEP_ENABLED` gewählt:
`1` aktiviert den Deep-Sleep-Zeitplan, `0` hält den ESP32 aktiv und bedient
WLAN/MQTT/OTA weiter.

Die Anforderungen für Display, Layout und Darstellung stehen in [Display.md](Display.md).

## Display-Schriftarten

Das Display verwendet die EY-Interstate-Familie. Die Original-TTF-Dateien liegen
lokal unter `font/` und werden von Git ignoriert. Für den Firmware-Build liegen
die daraus erzeugten monochromen Adafruit-GFX-Fontdaten in
`include/generated_fonts/`; die TTF-Dateien werden zum Kompilieren nicht benötigt.
Zum erneuten Erzeugen der Fontdaten werden die entsprechenden TTF-Schnitte und
Adafruits `fontconvert` mit FreeType benötigt.
