/*
 * telegram_bot_pico V2.3 - EEPROM persistence
 * Guarda y carga scheduledOpenHHMM / scheduledCloseHHMM para que sobrevivan reinicios.
 *
 * El Pico W no tiene EEPROM real; Arduino-Pico la simula en flash (4KB).
 * Solo usamos 5 bytes, asi que no hay riesgo de desgaste.
 */

// ----------------------------------------------------------------------------
// initEEPROM - Llamar en setup() antes de initNTP()
// Lee magic byte; si es valido, carga programaciones guardadas.
// ----------------------------------------------------------------------------
void initEEPROM() {
  EEPROM.begin(16);  // 16 bytes es mas que suficiente

  uint8_t magic = EEPROM.read(EEPROM_ADDR_MAGIC);
  if (magic == EEPROM_MAGIC_VALUE) {
    // Leer scheduledOpenHHMM (2 bytes, little-endian)
    uint8_t lowOpen  = EEPROM.read(EEPROM_ADDR_OPEN);
    uint8_t highOpen = EEPROM.read(EEPROM_ADDR_OPEN + 1);
    scheduledOpenHHMM = (int16_t)((highOpen << 8) | lowOpen);

    // Leer scheduledCloseHHMM (2 bytes, little-endian)
    uint8_t lowClose  = EEPROM.read(EEPROM_ADDR_CLOSE);
    uint8_t highClose = EEPROM.read(EEPROM_ADDR_CLOSE + 1);
    scheduledCloseHHMM = (int16_t)((highClose << 8) | lowClose);

    DEBUG_PRINT("[EEPROM] Cargado: Open=");
    DEBUG_PRINT(scheduledOpenHHMM);
    DEBUG_PRINT(" Close=");
    DEBUG_PRINTLN(scheduledCloseHHMM);
  } else {
    DEBUG_PRINTLN("[EEPROM] Sin datos validos, programaciones en 0");
    scheduledOpenHHMM = 0;
    scheduledCloseHHMM = 0;
  }
}

// ----------------------------------------------------------------------------
// saveScheduledToEEPROM - Llamar al programar, cancelar o ejecutar
// Escribe magic byte y ambas programaciones.
// ----------------------------------------------------------------------------
void saveScheduledToEEPROM() {
  // Escribir scheduledOpenHHMM (2 bytes, little-endian)
  EEPROM.write(EEPROM_ADDR_OPEN,     (uint8_t)(scheduledOpenHHMM & 0xFF));
  EEPROM.write(EEPROM_ADDR_OPEN + 1, (uint8_t)((scheduledOpenHHMM >> 8) & 0xFF));

  // Escribir scheduledCloseHHMM (2 bytes, little-endian)
  EEPROM.write(EEPROM_ADDR_CLOSE,     (uint8_t)(scheduledCloseHHMM & 0xFF));
  EEPROM.write(EEPROM_ADDR_CLOSE + 1, (uint8_t)((scheduledCloseHHMM >> 8) & 0xFF));

  // Magic byte para indicar datos validos
  EEPROM.write(EEPROM_ADDR_MAGIC, EEPROM_MAGIC_VALUE);

  EEPROM.commit();

  DEBUG_PRINT("[EEPROM] Guardado: Open=");
  DEBUG_PRINT(scheduledOpenHHMM);
  DEBUG_PRINT(" Close=");
  DEBUG_PRINTLN(scheduledCloseHHMM);
}
