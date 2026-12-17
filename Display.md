# Teichtemperaturanzeige auf dem CrowPanel 4,2″ V1.2

## Auftrag an GitHub Copilot

Setze das folgende Hochkant-Layout für die Teichtemperaturanzeige im bestehenden Projekt um. Prüfe zuerst die vorhandene Displayinitialisierung, die Rendering-Funktionen und die Datenquellen. Verwende den vorhandenen Treiber für die Hardware-Revision V1.2 und stelle die Ausrichtung über die vorhandene Displaybibliothek ein. Das Layout verwendet nach der Drehung **300 × 400 logische Pixel** in Schwarz-Weiß.

## Layout von oben nach unten

Die Pixelbereiche sind Startwerte. Der Koordinatenursprung liegt oben links. Verwende links und rechts etwa 12 px Rand. Zeichne schwarze Schrift auf weißem Hintergrund und richte die Hauptbereiche horizontal mittig aus.

| Bereich | Y-Bereich | Inhalt und Anordnung |
| --- | --- | --- |
| Titel | 14–44 | **Teichtemperatur**, zentriert und fett, etwa 24 px sichtbare Texthöhe |
| Aktueller Wert | 53–215 | Sehr große, fette und möglichst schmale Ziffern. **°C** kleiner oben rechts neben dem Zahlenwert. Zahl und Einheit als Gruppe zentrieren. |
| Erste Trennlinie | 222 | Horizontale schwarze Linie zwischen den Seitenrändern |
| Zeitraum | 232–255 | **Letzte 24 h**, zentriert |
| Min und Max | 262–337 | Zwei gleich breite Spalten. Links **Min**, rechts **Max**, jeweils mit dem Wert darunter. Kurze senkrechte Trennlinie zwischen den Spalten. Die Werte deutlich größer als die Spaltenüberschriften setzen. |
| Zweite Trennlinie | 345 | Horizontale schwarze Linie zwischen den Seitenrändern |
| Akkustand | 355–371 | Batteriesymbol mit anteiliger Füllung und **Akku 78 %** als zentrierte Gruppe |
| Letzte Aktualisierung | 379–393 | **Stand 14.12.2026 · 16:30**, zentriert |

## Werte und Formatierung

| Feld | Beispiel | Vorgabe |
| --- | --- | --- |
| Aktuelle Temperatur | `8,4 °C` | Eine Nachkommastelle mit Dezimalkomma. Die Einheit separat zeichnen, um den Zahlenwert möglichst groß darzustellen. |
| Minimum | `7,1 °C` | Niedrigster verfügbarer Messwert im rollierenden 24-Stunden-Fenster |
| Maximum | `9,2 °C` | Höchster verfügbarer Messwert im selben Zeitraum |
| Akku | `Akku 78 %` | Ladezustand vom MAX17048 als gerundete ganze Prozentzahl. Füllstand des Symbols an denselben Wert koppeln. |
| Aktualisierung | `Stand 14.12.2026 · 16:30` | Lokales Datum und Uhrzeit der Displayaktualisierung im Format `TT.MM.JJJJ · HH:MM`, Zeitzone Europe/Berlin |

Die Beispielwerte dienen der Vorschau. Beziehe die tatsächlichen Temperaturen aus den vorhandenen MQTT-Daten beziehungsweise dem bereits vorhandenen Datenmodell. Verwende verfügbare Min-/Max-Werte aus dem Projekt. Falls ein Wert fehlt, zeige im jeweiligen Feld `–` an. Der MAX17048 wird mit SDA an GPIO 8 und SCL an GPIO 14 gelesen; der I2C-Zugriff hat ein begrenztes Timeout. Bei fehlendem Sensor oder ungültigem Ladezustand bleibt das Batteriesymbol ungefüllt und das Wort **Akku** wird invertiert (weiße Schrift auf schwarzem Grund) angezeigt. Der Zeitstempel im angezeigten Bild gehört zum Display-Refresh. Der Eingang einer MQTT-Nachricht allein ändert ihn nicht.

## Akkubetrieb und Refresh-Verhalten

- Der Betriebsmodus wird über `DEEP_SLEEP_ENABLED` in `platformio.ini` gewählt. Bei `1` ist Deep Sleep aktiv: Das Zeitfenster ist 08:00 bis 20:00 Uhr; außerhalb davon schläft der ESP32 bis 08:00 Uhr, tagsüber bis zum nächsten 30-Minuten-Zeitpunkt. Bei `0` bleibt der ESP32 aktiv und bedient WLAN/MQTT/OTA fortlaufend.
- Der Renderpfad zeichnet das vollständige fertige Bild zuerst in den GxEPD2-RAM-Framebuffer. `fillScreen()` leert nur diesen RAM-Puffer und erzeugt kein sichtbares Weißbild. Anschließend erfolgt genau ein sichtbarer Hardware-Refresh; die Rückkehr aus `nextPage()` wartet auf das Ende des Refreshs.
- Der verwendete GxEPD2-Treiber `GxEPD2_420_SE0420NQ04` schaltet beim `hibernate()` die Panel-Hochspannung ab und sendet danach den UC8276C-Deep-Sleep-Befehl. Vor dem ESP32-Schlaf wird zusätzlich GPIO 7 auf LOW gesetzt. Beim Timer-Aufwachen werden Controller-RAM und Refresh-Referenz daher nicht als gültig vorausgesetzt; GxEPD2 initialisiert den nächsten Zyklus als initialen Refresh. Kaltstart und Timer-Aufwachen verwenden deshalb je einen FULL-Refresh direkt mit dem fertigen Bild, keine sichtbaren Clear-/Weißbilder und keinen zweiten Refresh.
- Pro Hardware-Refresh wird genau eine serielle Zeile mit Aufweckursache, Modus, Begründung und Dauer ausgegeben. Die Zeit umfasst Panelinitialisierung, Refresh-Wartezeit und Hibernation.
- **Getrennte Alternative, derzeit nicht aktiviert:** Panelversorgung GPIO 7 im ESP32-Deep-Sleep dauerhaft HIGH lassen, `panel.hibernate()` durch `panel.powerOff()` ersetzen und den Treiber nach dem Aufwachen mit `panel.init(0, false)` für Partial Refresh erneut initialisieren. Die GxEPD2-API sieht `initial=false` ausdrücklich für den Fall vor, dass die Panelversorgung erhalten blieb. Das ist nur sinnvoll, wenn der Controllerzustand und die Referenz nach mehreren echten Timer-Aufwachzyklen nachweislich erhalten bleiben. Vor einer Aktivierung den Ruhestrom ohne USB messen und die Energie für einen vollständigen 30-Minuten-Zyklus sowie die gesamte Nachtpause vergleichen: `mAh = Integral(I_mA * Zeit_s) / 3600`. Die aktuelle Auswahl schaltet die Panelversorgung im Schlaf aus, um keinen ungeprüften Controller-Ruhestrom über Tag und Nacht zu tragen. Der Gesamtenergievergleich muss am konkreten Gerät gemessen werden.
- Die OTA-Markierung wird bei einem Menu-Wakeup mit dem einzigen Refresh dieses Zyklus angezeigt. Sie bleibt im E-Paper-Bild erhalten, bis der nächste geplante Refresh sie mit dem regulären Bild ersetzt; ein zweiter sichtbarer Refresh zum Löschen wird vermieden.

## Umsetzung und Prüfung

- Ermittle die verfügbare Breite über die Textgrenzen der verwendeten Schrift. Wähle für den aktuellen Messwert die größtmögliche Schriftgröße, bei der Zahlenwert und Einheit vollständig in den Bereich passen. Verkleinere bei Bedarf für längere Werte wie `18,4 °C` oder `−10,2 °C`.
- Prüfe, ob die vorhandenen Schriften Dezimalkomma, Gradzeichen, Mittel­punkt und Minus korrekt darstellen. Verwende bei fehlendem typografischem Minus das normale ASCII-Minus.
- Nutze den bestehenden Render- und Refresh-Pfad. Erhalte die vorhandene MQTT-, Zeitplan- und Schlaflogik.
- Prüfe die Darstellung mit dem Beispiel aus dem Mockup, einer zweistelligen und einer negativen Temperatur, Akku bei 0 % und 100 % sowie fehlenden Werten. Alle Texte müssen innerhalb der aktiven Fläche liegen und sich ohne Überlappung lesen lassen.