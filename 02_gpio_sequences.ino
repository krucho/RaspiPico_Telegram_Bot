/*
 * telegram_bot_pico V2.1 - GPIO and OPEN/CLOSE sequences
 * setupGPIO(), isValidPin(), getGPIOStatus(), executeOpenSequence(), executeCloseSequence().
 */

// ============================================
// FUNCIONES DE CONTROL GPIO Y SECUENCIAS
// ============================================

void setupGPIO() {
  for (int i = 0; i < NUM_GPIO_PINS; i++) {
    pinMode(GPIO_PINS[i], OUTPUT);
    digitalWrite(GPIO_PINS[i], LOW);
  }
}

bool isValidPin(int pin) {
  for (int i = 0; i < NUM_GPIO_PINS; i++) {
    if (GPIO_PINS[i] == pin) {
      return true;
    }
  }
  return false;
}

String getGPIOStatus() {
  String status;
  status.reserve(200);
  status = "Estado de GPIO:\n\n";
  for (int i = 0; i < NUM_GPIO_PINS; i++) {
    int pin = GPIO_PINS[i];
    int state = digitalRead(pin);
    status += "GPIO " + String(pin) + ": " + (state == HIGH ? "ON" : "OFF") + "\n";
  }
  return status;
}

void executeOpenSequence() {
  DEBUG_PRINTLN("[DEBUG] executeOpenSequence: Iniciando secuencia OPEN");
  digitalWrite(9, HIGH);
  delay(500);
  digitalWrite(9, LOW);
  delay(2000);
  digitalWrite(11, HIGH);
  delay(500);
  digitalWrite(11, LOW);
  DEBUG_PRINTLN("[DEBUG] executeOpenSequence: Secuencia OPEN completada");
}

void executeCloseSequence() {
  DEBUG_PRINTLN("[DEBUG] executeCloseSequence: Iniciando secuencia CLOSE");
  digitalWrite(9, HIGH);
  delay(500);
  digitalWrite(9, LOW);
  delay(2000);

  digitalWrite(10, HIGH);
  delay(500);
  digitalWrite(10, LOW);

  delay(50000);

  digitalWrite(8, HIGH);
  delay(500);
  digitalWrite(8, LOW);
  DEBUG_PRINTLN("[DEBUG] executeCloseSequence: Secuencia CLOSE completada");
}
