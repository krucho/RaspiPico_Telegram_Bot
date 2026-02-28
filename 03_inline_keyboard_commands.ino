/*
 * telegram_bot_pico V3.0.5 - Inline keyboard and command handlers
 * V3.0.5: teclados cacheados en setup para evitar realloc de String por mensaje.
 */

// ============================================
// TECLADOS INLINE (const char[] - sin allocación en heap)
// ============================================

static const char INLINE_KB[] = "["
  "[{\"text\":\"\xF0\x9F\x94\x93 OPEN\",\"callback_data\":\"/open\"},"
   "{\"text\":\"\xF0\x9F\x94\x92 CLOSE\",\"callback_data\":\"/close\"}],"
  "[{\"text\":\"\xF0\x9F\x93\xA1 PING\",\"callback_data\":\"/ping\"},"
   "{\"text\":\"M\xC3\xA1s\",\"callback_data\":\"/more\"}]"
"]";

static const char CONFIRM_OPEN_KB[] = "["
  "[{\"text\":\"\xE2\x9C\x85 S\xC3\xAD, abrir\",\"callback_data\":\"/confirm_open\"}],"
  "[{\"text\":\"\xE2\x9D\x8C Cancelar\",\"callback_data\":\"/cancel_open\"}]"
"]";

static const char CONFIRM_CLOSE_KB[] = "["
  "[{\"text\":\"\xE2\x9C\x85 S\xC3\xAD, cerrar\",\"callback_data\":\"/confirm_close\"}],"
  "[{\"text\":\"\xE2\x9D\x8C Cancelar\",\"callback_data\":\"/cancel_close\"}]"
"]";

void initKeyboardCache() {
  KB_INLINE.reserve(220);
  KB_OPEN.reserve(120);
  KB_CLOSE.reserve(120);
  KB_INLINE = INLINE_KB;
  KB_OPEN = CONFIRM_OPEN_KB;
  KB_CLOSE = CONFIRM_CLOSE_KB;
}

const String& createInlineKeyboard() {
  return KB_INLINE;
}

const String& createConfirmOpenKeyboard() {
  return KB_OPEN;
}

const String& createConfirmCloseKeyboard() {
  return KB_CLOSE;
}

// ============================================
// COMMAND HANDLERS
// ============================================

String handleStartCommand(String fromName) {
  return "¡Hola " + fromName + "! 👋\n\n"
         "Bot de control GPIO activo.\n"
         "Usa /help para ver los comandos disponibles.\n\n"
         "También puedes usar los botones de abajo para acciones rápidas.";
}

String handleHelpCommand() {
  return "📋 Comandos disponibles:\n\n"
         "/start - Iniciar el bot\n"
         "/status - Ver estado de todas las salidas\n"
         "/ping - Verificar conexión y estado del sistema\n"
         "/on <pin> - Activar GPIO (ej: /on 2)\n"
         "/off <pin> - Desactivar GPIO (ej: /off 2)\n"
         "/open - Ejecutar secuencia OPEN (con confirmación)\n"
         "/close - Ejecutar secuencia CLOSE (con confirmación)\n"
         "/open HHMM - Programar apertura (solo próxima vez, ej: /open900)\n"
         "/close HHMM - Programar cierre (solo próxima vez, ej: /close1830)\n"
         "/cancelar - Cancelar toda la programación\n"
         "/help - Mostrar esta ayuda";
}

String handleMoreCommand() {
  String s;
  s.reserve(400);
  s += "📌 Más opciones\n\n";
  s += "Rápido: /status, /ping\n\n";
  s += "Programados (horario ART, 4 dígitos):\n";
  s += "• /open HHMM — abrir a esa hora, solo la próxima vez (ej: /open900)\n";
  s += "• /close HHMM — cerrar a esa hora, solo la próxima vez (ej: /close1830)\n";
  s += "• /cancelar — cancela apertura y cierre programados\n\n";
  if (scheduledOpenHHMM > 0) {
    int h = scheduledOpenHHMM / 100;
    int m = scheduledOpenHHMM % 100;
    char buf[16];
    sprintf(buf, "%02d:%02d", h, m);
    s += "Apertura programada: " + String(buf) + "\n";
  } else {
    s += "Apertura programada: no\n";
  }
  if (scheduledCloseHHMM > 0) {
    int h = scheduledCloseHHMM / 100;
    int m = scheduledCloseHHMM % 100;
    char buf[16];
    sprintf(buf, "%02d:%02d", h, m);
    s += "Cierre programado: " + String(buf);
  } else {
    s += "Cierre programado: no";
  }
  return s;
}

String handleStatusCommand() {
  DEBUG_PRINTLN("[DEBUG] /status: Consultando estado de GPIO");
  return getGPIOStatus();
}

String handlePingCommand() {
  DEBUG_PRINTLN("[DEBUG] /ping: Verificando conexión");
  String response;
  response.reserve(350);
  response += "📡 PING - Estado del Sistema\n\n";
  if (WiFi.status() == WL_CONNECTED) {
    response += "✅ WiFi: Conectado\n";
    response += "📶 Señal: " + String(WiFi.RSSI()) + " dBm\n";
    response += "🌐 IP: " + WiFi.localIP().toString() + "\n";
  } else {
    response += "❌ WiFi: Desconectado\n";
  }
  response += "\n";
  unsigned long uptimeSeconds = millis() / 1000;
  unsigned long uptimeMinutes = uptimeSeconds / 60;
  unsigned long uptimeHours = uptimeMinutes / 60;
  unsigned long uptimeDays = uptimeHours / 24;
  response += "⏰ Tiempo activo: ";
  if (uptimeDays > 0) response += String(uptimeDays) + "d ";
  if (uptimeHours % 24 > 0) response += String(uptimeHours % 24) + "h ";
  if (uptimeMinutes % 60 > 0) response += String(uptimeMinutes % 60) + "m ";
  response += String(uptimeSeconds % 60) + "s\n\n";
  String ntpTime = getNTPTimeString();
  if (ntpTime.length() > 0) {
    response += "🕐 Hora (NTP): " + ntpTime + "\n\n";
  }
  response += "🧩 Firmware: " + String(FIRMWARE_VERSION) + "\n";
  response += "👥 Usuarios autorizados: " + String(NUM_AUTHORIZED_USERS) + "\n\n";
  response += "✅ Sistema operativo correctamente";
  return response;
}

String handleOnCommand(String command) {
  int spaceIndex = command.indexOf(' ');
  if (spaceIndex == -1) {
    return "❌ Error: Especifica el pin.\nEjemplo: /on 2";
  }
  int pin = command.substring(spaceIndex + 1).toInt();
  if (!isValidPin(pin)) {
    String availablePins = String(GPIO_PINS[0]);
    for (int i = 1; i < NUM_GPIO_PINS; i++) availablePins += ", " + String(GPIO_PINS[i]);
    return "❌ Error: Pin " + String(pin) + " no válido.\nPines disponibles: " + availablePins;
  }
  digitalWrite(pin, HIGH);
  return "✅ GPIO " + String(pin) + " activado";
}

String handleOffCommand(String command) {
  int spaceIndex = command.indexOf(' ');
  if (spaceIndex == -1) {
    return "❌ Error: Especifica el pin.\nEjemplo: /off 2";
  }
  int pin = command.substring(spaceIndex + 1).toInt();
  if (!isValidPin(pin)) {
    String availablePins = String(GPIO_PINS[0]);
    for (int i = 1; i < NUM_GPIO_PINS; i++) availablePins += ", " + String(GPIO_PINS[i]);
    return "❌ Error: Pin " + String(pin) + " no válido.\nPines disponibles: " + availablePins;
  }
  digitalWrite(pin, LOW);
  return "✅ GPIO " + String(pin) + " desactivado";
}

String handleOpenCommand() {
  executeOpenSequence();
  return "✅ Secuencia OPEN ejecutada";
}

String handleCloseCommand() {
  executeCloseSequence();
  return "✅ Secuencia CLOSE ejecutada";
}
