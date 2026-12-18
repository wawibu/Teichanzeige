# Teichtemperaturanzeige auf dem CrowPanel 4,2″ V1.2

## Auftrag an GitHub Copilot

Setze das folgende Hochkant-Layout für die Teichtemperaturanzeige im bestehenden Projekt um. Prüfe zuerst die vorhandene Displayinitialisierung, die Rendering-Funktionen und die Datenquellen. Verwende den vorhandenen Treiber für die Hardware-Revision V1.2 und stelle die Ausrichtung über die vorhandene Displaybibliothek ein. Das Panel wird gegenüber der bisherigen Ausrichtung um 180° gedreht. Das Layout
verwendet weiterhin **300 × 400 logische Pixel** in Schwarz-Weiß.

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
- Im Always-on-Modus werden sichtbare MQTT-Änderungen gebündelt: Das Display wird 500 ms nach der letzten relevanten Nachricht aktualisiert, spätestens 2 Sekunden nach der ersten Nachricht eines Bursts. Die Batterie wird erst vor dem zusammengefassten Refresh gelesen.
- Der Renderpfad zeichnet das vollständige fertige Bild zuerst in den GxEPD2-RAM-Framebuffer. `fillScreen()` leert nur diesen RAM-Puffer und erzeugt kein sichtbares Weißbild. Anschließend erfolgt genau ein sichtbarer Hardware-Refresh; die Rückkehr aus `nextPage()` wartet auf das Ende des Refreshs.
- Der Treiber `GxEPD2_420_SE0420NQ04` unterstützt Full- und Partial-Refresh. Im Always-on-Modus wird nach dem ersten FULL-Refresh die Panelversorgung an GPIO 7 gehalten. Weitere Updates verwenden `panel.init(0, false)` und einen Partial-Refresh über die volle Bildfläche; nach 20 Partial-Refreshes erfolgt ein FULL-Refresh gegen Ghosting. `panel.powerOff()` schaltet nur die Panel-Hochspannung ab, der UC8276C bleibt versorgt. Diese Funktion setzt voraus, dass die Panelversorgung zwischen den Updates erhalten bleibt; Ruhestrom und Bildqualität müssen am Gerät geprüft werden.
- Im Deep-Sleep-Modus hiberniert der Treiber den UC8276C und schaltet vor dem ESP32-Schlaf zusätzlich GPIO 7 auf LOW. Controller-RAM und Refresh-Referenz werden beim Timer-Aufwachen daher nicht als gültig vorausgesetzt. Jeder Kaltstart und jedes Timer-Aufwachen nutzt einen FULL-Refresh direkt mit dem fertigen Bild, ohne sichtbares Clear-/Weißbild oder zweiten Refresh.
- Pro Hardware-Refresh wird genau eine serielle Zeile mit Aufweckursache, Modus, Begründung und Dauer ausgegeben. Die Zeit umfasst Panelinitialisierung, Refresh-Wartezeit und das jeweilige Abschalten der Panel-Hochspannung beziehungsweise Hibernation.
- Im Deep-Sleep-Modus bleibt Partial Refresh deaktiviert: Der Controller wird absichtlich nicht dauerhaft versorgt. Der Ruhestrom im Always-on-Modus mit gehaltener Panelversorgung muss am konkreten Gerät ohne USB gemessen werden.
- Die OTA-Markierung wird bei einem Menu-Wakeup mit dem einzigen Refresh dieses Zyklus angezeigt. Sie bleibt im E-Paper-Bild erhalten, bis der nächste geplante Refresh sie mit dem regulären Bild ersetzt; ein zweiter sichtbarer Refresh zum Löschen wird vermieden.

## Umsetzung und Prüfung

- Ermittle die verfügbare Breite über die Textgrenzen der verwendeten Schrift. Wähle für den aktuellen Messwert die größtmögliche Schriftgröße, bei der Zahlenwert und Einheit vollständig in den Bereich passen. Verkleinere bei Bedarf für längere Werte wie `18,4 °C` oder `−10,2 °C`.
- Prüfe, ob die vorhandenen Schriften Dezimalkomma, Gradzeichen, Mittel­punkt und Minus korrekt darstellen. Verwende bei fehlendem typografischem Minus das normale ASCII-Minus.
- Nutze den bestehenden Render- und Refresh-Pfad. Erhalte die vorhandene MQTT-, Zeitplan- und Schlaflogik.
- Prüfe die Darstellung mit dem Beispiel aus dem Mockup, einer zweistelligen und einer negativen Temperatur, Akku bei 0 % und 100 % sowie fehlenden Werten. Alle Texte müssen innerhalb der aktiven Fläche liegen und sich ohne Überlappung lesen lassen.