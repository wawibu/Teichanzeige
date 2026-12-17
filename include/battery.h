#pragma once

namespace battery {

// Liest den Ladezustand des MAX17048 über I2C.
// Aufruf: einmal pro Anzeigezyklus vor dem Rendern.
// Rückgabe: gerundete 0 bis 100 Prozent oder -1 bei fehlendem Sensor/ungültigem Wert.
int readPercent();

}  // namespace battery
