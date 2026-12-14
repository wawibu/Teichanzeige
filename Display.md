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
| Akku | `Akku 78 %` | Ladezustand des Displays als ganze Prozentzahl. Füllstand des Symbols an denselben Wert koppeln. |
| Aktualisierung | `Stand 14.12.2026 · 16:30` | Lokales Datum und Uhrzeit der Displayaktualisierung im Format `TT.MM.JJJJ · HH:MM`, Zeitzone Europe/Berlin |

Die Beispielwerte dienen der Vorschau. Beziehe die tatsächlichen Temperaturen aus den vorhandenen MQTT-Daten beziehungsweise dem bereits vorhandenen Datenmodell. Verwende verfügbare Min-/Max-Werte aus dem Projekt. Falls ein Wert fehlt, zeige im jeweiligen Feld `–` an. Bei unbekanntem Ladestand zeige `Akku –` ohne Füllstand. Der Zeitstempel im angezeigten Bild gehört zum Display-Refresh. Der Eingang einer MQTT-Nachricht allein ändert ihn nicht.

## Umsetzung und Prüfung

- Ermittle die verfügbare Breite über die Textgrenzen der verwendeten Schrift. Wähle für den aktuellen Messwert die größtmögliche Schriftgröße, bei der Zahlenwert und Einheit vollständig in den Bereich passen. Verkleinere bei Bedarf für längere Werte wie `18,4 °C` oder `−10,2 °C`.
- Prüfe, ob die vorhandenen Schriften Dezimalkomma, Gradzeichen, Mittel­punkt und Minus korrekt darstellen. Verwende bei fehlendem typografischem Minus das normale ASCII-Minus.
- Nutze den bestehenden Render- und Refresh-Pfad. Erhalte die vorhandene MQTT-, Zeitplan- und Schlaflogik.
- Prüfe die Darstellung mit dem Beispiel aus dem Mockup, einer zweistelligen und einer negativen Temperatur, Akku bei 0 % und 100 % sowie fehlenden Werten. Alle Texte müssen innerhalb der aktiven Fläche liegen und sich ohne Überlappung lesen lassen.