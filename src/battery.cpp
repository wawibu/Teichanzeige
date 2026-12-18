#include "battery.h"

#include <Wire.h>
#include <cmath>

#include "app_config.h"

namespace {

constexpr uint8_t MAX17048_ADDRESS = 0x36;
constexpr uint8_t MAX17048_VCELL_REGISTER = 0x02;
constexpr uint8_t MAX17048_SOC_REGISTER = 0x04;
constexpr uint8_t MAX17048_VERSION_REGISTER = 0x08;
constexpr float MAX17048_VCELL_LSB_VOLTS = 0.000078125f;
constexpr float MIN_VALID_CELL_VOLTAGE = 2.5f;
constexpr float MAX_VALID_CELL_VOLTAGE = 4.5f;

bool wireStarted = false;

// Liest ein 16-Bit-Register des MAX17048 in Big-Endian-Reihenfolge.
// Aufruf: für Versions-, Zellspannungs- und SOC-Register.
// Rückgabe: true, wenn beide Datenbytes erfolgreich empfangen wurden.
bool readRegister(uint8_t registerAddress, uint16_t& value) {
  Wire.beginTransmission(MAX17048_ADDRESS);
  if (Wire.write(registerAddress) != 1 ||
      Wire.endTransmission(false) != 0) {
    return false;
  }

  if (Wire.requestFrom(MAX17048_ADDRESS, static_cast<uint8_t>(2)) != 2) {
    while (Wire.available()) {
      Wire.read();
    }
    return false;
  }

  const int highByte = Wire.read();
  const int lowByte = Wire.read();
  if (highByte < 0 || lowByte < 0) {
    return false;
  }

  value = static_cast<uint16_t>((highByte << 8) | lowByte);
  return true;
}

}  // namespace

namespace battery {

// Liest SOC und Zellspannung ohne den MAX17048 zurückzusetzen.
// Aufruf: einmal vor jedem Display-Refresh; Rückgabe: 0 bis 100 Prozent
// oder -1, wenn Sensor, I2C-Kommunikation oder Zellspannung ungültig sind.
int readPercent() {
  if (!wireStarted) {
    wireStarted = Wire.begin(app::BATTERY_SDA_PIN,
                             app::BATTERY_SCL_PIN,
                             100000);
    if (!wireStarted) {
      Serial0.println("[battery] I2C initialization failed");
      return -1;
    }
    Wire.setTimeOut(100);
  }

  uint16_t version = 0;
  if (!readRegister(MAX17048_VERSION_REGISTER, version) ||
      (version & 0xFFF0) != 0x0010) {
    Serial0.printf("[battery] MAX17048 not detected, version=0x%04X\n",
                   version);
    return -1;
  }

  uint16_t rawCellVoltage = 0;
  uint16_t rawStateOfCharge = 0;
  if (!readRegister(MAX17048_VCELL_REGISTER, rawCellVoltage) ||
      !readRegister(MAX17048_SOC_REGISTER, rawStateOfCharge)) {
    Serial0.println("[battery] MAX17048 register read failed");
    return -1;
  }

  const float cellVoltage =
      static_cast<float>(rawCellVoltage) * MAX17048_VCELL_LSB_VOLTS;
  const float stateOfCharge = static_cast<float>(rawStateOfCharge) / 256.0f;
  if (!std::isfinite(cellVoltage) || !std::isfinite(stateOfCharge) ||
      cellVoltage < MIN_VALID_CELL_VOLTAGE ||
      cellVoltage > MAX_VALID_CELL_VOLTAGE ||
      stateOfCharge < 0.0f) {
    Serial0.printf("[battery] invalid reading: cell=%.3fV raw_soc=0x%04X (%.2f%%)\n",
                   cellVoltage, rawStateOfCharge, stateOfCharge);
    return -1;
  }

  const float displayedStateOfCharge = fminf(stateOfCharge, 100.0f);
  const int roundedPercent =
      static_cast<int>(std::lround(displayedStateOfCharge));
  Serial0.printf("[battery] cell=%.3fV raw_soc=0x%04X charge=%.2f%% (%d%% displayed)\n",
                 cellVoltage,
                 rawStateOfCharge,
                 stateOfCharge,
                 roundedPercent);
  return roundedPercent;
}

}  // namespace battery
