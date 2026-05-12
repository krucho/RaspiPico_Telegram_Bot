/*
 * telegram_bot_pico V3.1 - handleNewMessages(), setup(), loop()
 * V3.1: arranque tolerante a WiFi/Internet caido, drenaje seguro de cola
 * Telegram post-reinicio y programados marcados antes de ejecutar.
 */

/**
 * Procesa los mensajes recibidos.
 * Controles de duplicados: filtro por update_id, filtro por antigüedad (NTP si disponible), marcado inmediato.
 * Debug [SKIP] en todos los mensajes ignorados.
 */
void handleNewMessages(int numNewMessages) {
  DEBUG_PRINTLN("\n[DEBUG] === Procesando Batch ===");
  DEBUG_PRINT("[DEBUG] Mensajes en batch: ");
  DEBUG_PRINTLN(numNewMessages);

  unsigned long maxMessageTimeInBatch = 0;
  for (int j = 0; j < numNewMessages; j++) {
    if (bot.messages[j].date.length() > 0) {
      unsigned long t = (unsigned long)atol(bot.messages[j].date.c_str());
      if (t > maxMessageTimeInBatch) maxMessageTimeInBatch = t;
    }
  }

  time_t currentEpoch = getCurrentEpochTime();
  bool useNTPForAge = (currentEpoch > 0);

  bool actionExecutedInThisBatch = false;
  unsigned long batchStartTime = millis();

  for (int i = 0; i < numNewMessages; i++) {
    long currentUpdateId = (long)bot.messages[i].update_id;
    unsigned long messageTime = 0;
    if (bot.messages[i].date.length() > 0) {
      messageTime = (unsigned long)atol(bot.messages[i].date.c_str());
    }

    // B. FILTRO DE DUPLICADOS (offset / At-Least-Once)
    if (currentUpdateId <= lastProcessedUpdateId) {
      DEBUG_PRINTLN("[SKIP] Update duplicado: " + String(currentUpdateId));
      continue;
    }

    // B2. V2.3: FILTRO AGRESIVO POST-REINICIO (ignora mensajes anteriores al arranque)
    if (bootEpoch > 0 && messageTime > 0 && (time_t)messageTime < bootEpoch) {
      DEBUG_PRINTLN("[SKIP] Mensaje anterior al arranque (bootEpoch=" + String((long)bootEpoch) + ", msgTime=" + String((long)messageTime) + ")");
      continue;
    }

    // C. FILTRO DE OBSOLESCENCIA (edad real con NTP si está listo, si no fallback al batch)
    unsigned long messageAgeSeconds = 0;
    if (useNTPForAge && messageTime > 0) {
      messageAgeSeconds = (unsigned long)(currentEpoch - (time_t)messageTime);
    } else if (maxMessageTimeInBatch > 0 && messageTime > 0) {
      messageAgeSeconds = maxMessageTimeInBatch - messageTime;
    }
    if (messageAgeSeconds > MESSAGE_MAX_AGE_SECONDS) {
      DEBUG_PRINTLN("[SKIP] Mensaje antiguo: " + String(messageAgeSeconds) + " s de antigüedad");
      continue;
    }

    // D. MARCAR COMO PROCESADO ANTES de cualquier operación de red
    lastProcessedUpdateId = currentUpdateId;

    unsigned long timeSinceBatchStart = millis() - batchStartTime;
    if (timeSinceBatchStart > MESSAGE_MAX_AGE_MS) {
      DEBUG_PRINTLN("[SKIP] TIMEOUT batch: ignorando mensajes restantes");
      break;
    }

    String chatId = bot.messages[i].chat_id;
    String text = bot.messages[i].text;
    String fromName = bot.messages[i].from_name;
    long long userId = atoll(chatId.c_str());

    DEBUG_PRINTLN("\n[DEBUG] --- Mensaje #" + String(i + 1) + " (update_id " + String(currentUpdateId) + ") ---");
    DEBUG_PRINT("[DEBUG] Texto: ");
    DEBUG_PRINTLN(text);

    if (!isUserAuthorized(userId)) {
      DEBUG_PRINTLN("[DEBUG] Mensaje ignorado - Usuario no autorizado");
      sendSecurityAlert(userId, fromName, text);
      continue;
    }

    bool isCallback = (bot.messages[i].type == "callback_query");
    if (isCallback) {
      DEBUG_PRINTLN("[DEBUG] Tipo: Callback query (botón presionado)");
      if (bot.messages[i].query_id.length() > 0) {
        bot.answerCallbackQuery(bot.messages[i].query_id);
      }
    }

    String response = "";
    String commandName = "";

    if (text.startsWith("/start")) {
      commandName = "/start";
      response = handleStartCommand(fromName);
    }
    else if (text.startsWith("/help")) {
      commandName = "/help";
      response = handleHelpCommand();
    }
    else if (text.startsWith("/status")) {
      commandName = "/status";
      response = handleStatusCommand();
    }
    else if (text.startsWith("/ping") || text == "/ping") {
      commandName = "/ping";
      response = handlePingCommand();
    }
    else if (text.startsWith("/on")) {
      commandName = "/on";
      if (actionExecutedInThisBatch) {
        DEBUG_PRINTLN("[SKIP] Ya se ejecutó una acción en este batch");
        response = "⏳ Tu mensaje llegó, pero ya se ejecutó una acción en este envío. No se ejecutó nada más.";
      } else if (millis() - lastActionTime < ACTION_DEBOUNCE_MS) {
        unsigned long remaining = (ACTION_DEBOUNCE_MS - (millis() - lastActionTime)) / 1000;
        DEBUG_PRINTLN("[SKIP] Tap ignorado (debounce)");
        response = "⏳ Cooldown activo. Espera " + String(remaining) + " s antes de repetir (tu mensaje llegó, no se ejecutó nada).";
      } else {
        actionExecutedInThisBatch = true;
        lastActionTime = millis();
        response = handleOnCommand(text);
      }
    }
    else if (text.startsWith("/off")) {
      commandName = "/off";
      if (actionExecutedInThisBatch) {
        DEBUG_PRINTLN("[SKIP] Ya se ejecutó una acción en este batch");
        response = "⏳ Tu mensaje llegó, pero ya se ejecutó una acción en este envío. No se ejecutó nada más.";
      } else if (millis() - lastActionTime < ACTION_DEBOUNCE_MS) {
        unsigned long remaining = (ACTION_DEBOUNCE_MS - (millis() - lastActionTime)) / 1000;
        DEBUG_PRINTLN("[SKIP] Tap ignorado (debounce)");
        response = "⏳ Cooldown activo. Espera " + String(remaining) + " s antes de repetir (tu mensaje llegó, no se ejecutó nada).";
      } else {
        actionExecutedInThisBatch = true;
        lastActionTime = millis();
        response = handleOffCommand(text);
      }
    }
    else if (text == "/open") {
      commandName = "/open";
      response = "⚠️ ¿Estás seguro de que deseas ejecutar la secuencia OPEN?\n\n";
      if (lastOpenEpoch > 0) {
        response += "Última Apertura: " + formatEpochAsART(lastOpenEpoch);
      } else {
        response += "Última Apertura: Ninguna aún.";
      }
    }
    else if (text.startsWith("/open") && text.length() > 5) {
      commandName = "scheduled_open";
      String rest = text.substring(5);
      while (rest.length() > 0 && rest[0] == ' ') rest = rest.substring(1);
      int hhmm = rest.toInt();
      if (hhmm >= 0 && hhmm <= 2359 && (hhmm % 100) < 60) {
        scheduledOpenHHMM = hhmm;
        saveScheduledToEEPROM();  // V2.3: Persistencia
        if (hhmm == 0) {
          response = "✅ Apertura programada cancelada.";
        } else {
          char buf[16];
          sprintf(buf, "%02d:%02d", hhmm / 100, hhmm % 100);
          response = "✅ Apertura programada a las " + String(buf) + " (ART). Se ejecutará solo la próxima vez que coincida la hora.";
        }
      } else {
        response = "❌ Horario no válido. Usa 4 dígitos HHMM (ej: /open 900 o /open900). /cancelar para quitar todo.";
      }
    }
    else if (text == "/close") {
      commandName = "/close";
      response = "⚠️ ¿Estás seguro de que deseas ejecutar la secuencia CLOSE?\n\n";
      if (lastCloseEpoch > 0) {
        response += "Último Cierre: " + formatEpochAsART(lastCloseEpoch);
      } else {
        response += "Último Cierre: Ninguno aún.";
      }
    }
    else if (text.startsWith("/close") && text.length() > 6) {
      commandName = "scheduled_close";
      String rest = text.substring(6);
      while (rest.length() > 0 && rest[0] == ' ') rest = rest.substring(1);
      int hhmm = rest.toInt();
      if (hhmm >= 0 && hhmm <= 2359 && (hhmm % 100) < 60) {
        scheduledCloseHHMM = hhmm;
        saveScheduledToEEPROM();  // V2.3: Persistencia
        if (hhmm == 0) {
          response = "✅ Cierre programado cancelado.";
        } else {
          char buf[16];
          sprintf(buf, "%02d:%02d", hhmm / 100, hhmm % 100);
          response = "✅ Cierre programado a las " + String(buf) + " (ART). Se ejecutará solo la próxima vez que coincida la hora.";
        }
      } else {
        response = "❌ Horario no válido. Usa 4 dígitos HHMM (ej: /close 1830 o /close1830). /cancelar para quitar todo.";
      }
    }
    else if (text == "/cancelar") {
      commandName = "/cancelar";
      scheduledOpenHHMM = 0;
      scheduledCloseHHMM = 0;
      saveScheduledToEEPROM();  // V2.3: Persistencia
      response = "✅ Toda la programación cancelada (apertura y cierre).";
    }
    else if (text == "/confirm_open") {
      commandName = "/confirm_open";
      if (actionExecutedInThisBatch) {
        DEBUG_PRINTLN("[SKIP] Ya se ejecutó una acción en este batch");
        response = "⏳ Tu mensaje llegó, pero ya se ejecutó una acción en este envío. No se ejecutó nada más.";
      } else if (millis() - lastActionTime < SEQUENCE_COOLDOWN_MS) {
        unsigned long remaining = (SEQUENCE_COOLDOWN_MS - (millis() - lastActionTime)) / 1000;
        DEBUG_PRINTLN("[SKIP] OPEN: cooldown activo (evita doble ejecución)");
        response = "⏳ Cooldown activo. Espera " + String(remaining) + " s antes de volver a ejecutar OPEN. Tu mensaje llegó, no se ejecutó nada.";
      } else {
        actionExecutedInThisBatch = true;
        pendingAction = PENDING_OPEN;
        pendingChatId = chatId;
        response = "⏳ Ejecutando OPEN...";
      }
    }
    else if (text == "/confirm_close") {
      commandName = "/confirm_close";
      if (actionExecutedInThisBatch) {
        DEBUG_PRINTLN("[SKIP] Ya se ejecutó una acción en este batch");
        response = "⏳ Tu mensaje llegó, pero ya se ejecutó una acción en este envío. No se ejecutó nada más.";
      } else if (millis() - lastActionTime < SEQUENCE_COOLDOWN_MS) {
        unsigned long remaining = (SEQUENCE_COOLDOWN_MS - (millis() - lastActionTime)) / 1000;
        DEBUG_PRINTLN("[SKIP] CLOSE: cooldown activo (evita doble ejecución)");
        response = "⏳ Cooldown activo. Espera " + String(remaining) + " s antes de volver a ejecutar CLOSE. Tu mensaje llegó, no se ejecutó nada.";
      } else {
        actionExecutedInThisBatch = true;
        pendingAction = PENDING_CLOSE;
        pendingChatId = chatId;
        response = "⏳ Ejecutando CLOSE...";
      }
    }
    else if (text == "/cancel_open") {
      commandName = "/cancel_open";
      response = "❌ Acción OPEN cancelada.";
    }
    else if (text == "/cancel_close") {
      commandName = "/cancel_close";
      response = "❌ Acción CLOSE cancelada.";
    }
    else if (text == "/more") {
      commandName = "/more";
      response = handleMoreCommand();
    }
    else {
      DEBUG_PRINT("[DEBUG] Comando no reconocido: ");
      DEBUG_PRINTLN(text);
      response = "❓ Comando no reconocido.\nUsa /help para ver los comandos disponibles.";
    }

    if (response.length() > 0) {
      bool sent = false;
      if (commandName == "/confirm_open" || commandName == "/confirm_close") {
        sent = bot.sendMessage(chatId, response, "");
      } else {
        const String& keyboard = (commandName == "/open") ? createConfirmOpenKeyboard()
                                 : (commandName == "/close") ? createConfirmCloseKeyboard()
                                 : createInlineKeyboard();
        sent = bot.sendMessageWithInlineKeyboard(chatId, response, "", keyboard);
      }
      if (sent) {
        DEBUG_PRINTLN("[DEBUG] ✓ Mensaje enviado exitosamente");
      } else {
        DEBUG_PRINTLN("[DEBUG] ✗ Error al enviar mensaje");
      }
    } else {
      DEBUG_PRINTLN("[DEBUG] No hay respuesta para enviar");
    }
  }

  if (numNewMessages > 0) {
    long maxUpdateId = bot.messages[0].update_id;
    for (int i = 1; i < numNewMessages; i++) {
      if (bot.messages[i].update_id > maxUpdateId) maxUpdateId = bot.messages[i].update_id;
    }
    bot.last_message_received = maxUpdateId;
    DEBUG_PRINT("[DEBUG] Offset actualizado a update_id ");
    DEBUG_PRINTLN(maxUpdateId);
  }

  DEBUG_PRINTLN("[DEBUG] ========================================\n");
}

// ============================================
// SETUP Y LOOP
// ============================================

int drainTelegramBacklog(const char* reason, bool forceDrain) {
  if (!forceDrain && telegramStartupBacklogDrained) {
    return 0;
  }

  DEBUG_PRINT("[SAFEBOOT] Drenando cola de Telegram: ");
  DEBUG_PRINTLN(reason);

  int totalDrained = 0;
  long highestUpdateId = bot.last_message_received;

  const int MAX_DRAIN_PAGES = 10;

  // getUpdates puede devolver la cola paginada; limitamos ciclos para no quedar
  // atrapados si Telegram o la red estan inestables.
  for (int page = 0; page < MAX_DRAIN_PAGES; page++) {
    int pendingMsgs = bot.getUpdates(bot.last_message_received + 1);
    if (pendingMsgs < 0) {
      DEBUG_PRINTLN("[SAFEBOOT] No se pudo consultar Telegram; drenaje pendiente");
      return -1;
    }
    if (pendingMsgs == 0) {
      break;
    }

    totalDrained += pendingMsgs;
    for (int j = 0; j < pendingMsgs; j++) {
      if (bot.messages[j].update_id > highestUpdateId) {
        highestUpdateId = bot.messages[j].update_id;
      }
      DEBUG_PRINT("[SAFEBOOT] Ignorado update ");
      DEBUG_PRINT(bot.messages[j].update_id);
      DEBUG_PRINT(" de ");
      DEBUG_PRINT(bot.messages[j].from_name);
      DEBUG_PRINT(": ");
      DEBUG_PRINTLN(bot.messages[j].text);
    }

    bot.last_message_received = highestUpdateId;
    lastProcessedUpdateId = highestUpdateId;
    delay(100);

    if (page == MAX_DRAIN_PAGES - 1) {
      DEBUG_PRINTLN("[SAFEBOOT] Cola grande; se continuara drenando antes de operar");
      return -1;
    }
  }

  telegramStartupBacklogDrained = true;
  DEBUG_PRINT("[SAFEBOOT] Updates drenados: ");
  DEBUG_PRINTLN(totalDrained);
  return totalDrained;
}

void sendRebootAlertIfNeeded() {
  if (rebootAlertSent || rebootAlertMessage.length() == 0 || !internetOnline || WiFi.status() != WL_CONNECTED) {
    return;
  }

  int sentCount = 0;
  for (int i = 0; i < NUM_REBOOT_ALERT_USERS; i++) {
    char chatIdStr[21];
    sprintf(chatIdStr, "%lld", REBOOT_ALERT_USERS[i]);
    bool sent = bot.sendMessage(String(chatIdStr), rebootAlertMessage, "");
    if (sent) {
      sentCount++;
    }
    delay(100);
  }

  if (sentCount > 0) {
    rebootAlertSent = true;
    DEBUG_PRINTLN("[SETUP] Alerta de reinicio enviada");
  } else {
    DEBUG_PRINTLN("[SETUP] Alerta de reinicio pendiente (Telegram no respondio)");
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  // V3.0.5: Detectar causa del reinicio con API de alto nivel
  RP2040::resetReason_t resetReason = rp2040.getResetReason();
  
  static const char* resetReasonText[] = {
    "Desconocido",
    "Power On / Brownout",
    "Run pin (reset fisico)",
    "Software (reboot)",
    "Watchdog Timer (cuelgue)",
    "Debug reset"
  };
  
  static const char* resetReasonEmoji[] = {
    "❓", "🔌", "🔘", "🔄", "⚠️", "🔧"
  };

  int resetReasonIndex = (int)resetReason;
  if (resetReasonIndex < 0 || resetReasonIndex > 5) {
    resetReasonIndex = 0;
  }

  DEBUG_PRINTLN("\n=== Bot de Telegram para Raspberry Pi Pico W - V3.1 ===");
  DEBUG_PRINT("[SETUP] Causa de reinicio: ");
  DEBUG_PRINTLN(resetReasonText[resetReasonIndex]);

  pinMode(16, OUTPUT);
  digitalWrite(16, LOW);
  setupGPIO();

  DEBUG_PRINT("Conectando a WiFi: ");
  DEBUG_PRINTLN(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    DEBUG_PRINT(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    DEBUG_PRINTLN("\n[SETUP] WiFi conectado!");
    DEBUG_PRINT("[SETUP] IP: ");
    DEBUG_PRINTLN(WiFi.localIP());
    lastInternetCheck = millis() - INTERNET_CHECK_INTERVAL_MS - 1;

    int bootPing = WiFi.ping(PING_TARGET);
    internetOnline = (bootPing >= 0);
    if (!internetOnline) {
      wasDisconnected = true;
      disconnectedAtMillis = millis();
      disconnectCause = DISCONNECT_INTERNET;
      DEBUG_PRINTLN("[SETUP] WiFi conectado, pero internet todavia no responde");
    }
  } else {
    DEBUG_PRINTLN("\n[SETUP] WiFi no disponible al arranque; se seguira reintentando desde loop()");
    wasDisconnected = true;
    internetOnline = false;
    disconnectedAtMillis = millis();
    disconnectCause = DISCONNECT_WIFI;
  }

  // V2.3: Cargar programaciones desde EEPROM antes de NTP
  initEEPROM();

  if (WiFi.status() == WL_CONNECTED && internetOnline) {
    initNTP();
  } else {
    lastNTPResync = millis();
    DEBUG_PRINTLN("[SETUP] NTP omitido: internet no disponible");
  }

  // V2.3: Guardar epoch de arranque para filtro agresivo post-reinicio
  bootEpoch = getCurrentEpochTime();
  DEBUG_PRINT("[SETUP] bootEpoch: ");
  DEBUG_PRINTLN((long)bootEpoch);

  client.setInsecure();

  // V3.0: Timeout del cliente TLS (evita cuelgue indefinido en handshake)
  client.setTimeout(15000);

  // V3.0: Long polling - reduce ~10x las conexiones TLS
  bot.longPoll = 10;
  DEBUG_PRINTLN("[SETUP] Long polling: 10s");

  // V3.0.5: Construir teclados una sola vez para evitar churn de heap
  initKeyboardCache();

  // V3.0.5: Alerta de reinicio con causa diagnosticada (rp2040.getResetReason)
  rebootAlertMessage.reserve(220);
  rebootAlertMessage += resetReasonEmoji[resetReasonIndex];
  rebootAlertMessage += " Sistema reiniciado: ";
  rebootAlertMessage += resetReasonText[resetReasonIndex];
  rebootAlertMessage += "\nFirmware: ";
  rebootAlertMessage += FIRMWARE_VERSION;
  rebootAlertMessage += "\nHora: ";
  String bootTimeText = getNTPTimeString();
  rebootAlertMessage += (bootTimeText.length() > 0) ? bootTimeText : "NTP pendiente";

  if (WiFi.status() == WL_CONNECTED && internetOnline) {
    drainTelegramBacklog("arranque", false);
    sendRebootAlertIfNeeded();
  } else {
    DEBUG_PRINTLN("[SETUP] Alerta de reinicio pendiente hasta recuperar internet");
  }

  // V3.0: Inicializar watchdog + timer HW (debe ser lo ultimo de setup)
  initWatchdog();

  DEBUG_PRINTLN("[SETUP] Bot iniciado. Esperando comandos...");
  DEBUG_PRINT("[SETUP] Usuarios autorizados: ");
  DEBUG_PRINTLN(NUM_AUTHORIZED_USERS);
  DEBUG_PRINTLN("[SETUP] ========================================\n");
}

void loop() {
  if (millis() - lastBotCheck > BOT_CHECK_INTERVAL) {
    
    // ========================================
    // V2.3: Detección de conectividad (WiFi + Internet)
    // ========================================
    
    // Paso 1: Verificar conexión WiFi al router
    if (WiFi.status() != WL_CONNECTED) {
      if (!wasDisconnected) {
        wasDisconnected = true;
        internetOnline = false;
        disconnectedAtMillis = millis();
        disconnectCause = DISCONNECT_WIFI;
        DEBUG_PRINTLN("[WARNING] WiFi desconectado del router!");
      }
      
      // Intentar reconectar con varios intentos (como en setup)
      DEBUG_PRINTLN("[WARNING] Intentando reconectar WiFi...");
      client.stop();
      WiFi.disconnect();
      delay(100);
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
      
      int attempts = 0;
      while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        DEBUG_PRINT(".");
        attempts++;
      }
      
      if (WiFi.status() == WL_CONNECTED) {
        DEBUG_PRINTLN("\n[INFO] WiFi reconectado al router!");
        DEBUG_PRINT("[INFO] IP: ");
        DEBUG_PRINTLN(WiFi.localIP());
        // Marcar internet como potencialmente online para forzar ping check
        lastInternetCheck = millis() - INTERNET_CHECK_INTERVAL_MS - 1;
      } else {
        DEBUG_PRINTLN("\n[WARNING] No se pudo reconectar, reintentando en el proximo ciclo...");
        lastBotCheck = millis();
        return;  // Salir, reintentar en el próximo ciclo
      }
    }
    
    // Paso 2: WiFi OK - Verificar internet con ping periódico
    if (millis() - lastInternetCheck > INTERNET_CHECK_INTERVAL_MS) {
      lastInternetCheck = millis();
      
      // Hacer hasta 3 intentos de ping (sin TTL = usa default 128)
      int pingResult = -1;
      for (int attempt = 0; attempt < 3 && pingResult < 0; attempt++) {
        if (attempt > 0) {
          DEBUG_PRINT("[PING] Reintento ");
          DEBUG_PRINTLN(attempt + 1);
          delay(500);
        }
        pingResult = WiFi.ping(PING_TARGET);  // Sin TTL, usa default
      }
      
      bool pingOK = (pingResult >= 0);
      
      DEBUG_PRINT("[PING] 8.8.8.8 -> ");
      if (pingOK) {
        DEBUG_PRINT(pingResult);
        DEBUG_PRINTLN(" ms");
        consecutivePingFails = 0;  // Resetear contador
      } else {
        consecutivePingFails++;
        DEBUG_PRINT("FALLO codigo=");
        DEBUG_PRINT(pingResult);
        DEBUG_PRINT(" (consecutivos: ");
        DEBUG_PRINT(consecutivePingFails);
        DEBUG_PRINTLN(")");
      }
      
      // Si hay muchos fallos consecutivos, resetear WiFi para limpiar stack
      // Backoff progresivo: 3, 6, 12, 24, 48, 60(tope) -> evita reset cada 90s durante horas
      if (consecutivePingFails >= pingFailsForNextReset) {
        DEBUG_PRINT("[WARNING] Ping fails=");
        DEBUG_PRINT(consecutivePingFails);
        DEBUG_PRINT(" (umbral=");
        DEBUG_PRINT(pingFailsForNextReset);
        DEBUG_PRINTLN("), reseteando WiFi...");
        client.stop();
        WiFi.disconnect();
        delay(500);
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        
        int attempts = 0;
        while (WiFi.status() != WL_CONNECTED && attempts < 20) {
          delay(500);
          DEBUG_PRINT(".");
          attempts++;
        }
        
        if (WiFi.status() == WL_CONNECTED) {
          DEBUG_PRINTLN("\n[INFO] WiFi reconectado tras reset");
          consecutivePingFails = 0;
          // Backoff: duplicar umbral para el proximo reset
          pingFailsForNextReset = min((int)(pingFailsForNextReset * 2), (int)MAX_PING_BACKOFF_LIMIT);
          DEBUG_PRINT("[INFO] Proximo reset tras ");
          DEBUG_PRINT(pingFailsForNextReset);
          DEBUG_PRINTLN(" fallos");
          delay(1000);
          pingResult = WiFi.ping(PING_TARGET);
          pingOK = (pingResult >= 0);
          DEBUG_PRINT("[PING] Post-reset: ");
          DEBUG_PRINTLN(pingOK ? String(pingResult) + " ms" : "FALLO");
        } else {
          DEBUG_PRINTLN("\n[WARNING] No se pudo reconectar WiFi");
          consecutivePingFails = 0;
          pingFailsForNextReset = min((int)(pingFailsForNextReset * 2), (int)MAX_PING_BACKOFF_LIMIT);
        }
      }
      
      // Detectar pérdida de internet
      if (!pingOK && internetOnline) {
        internetOnline = false;
        if (!wasDisconnected) {
          wasDisconnected = true;
          disconnectedAtMillis = millis();
          disconnectCause = DISCONNECT_INTERNET;
          DEBUG_PRINTLN("[WARNING] Internet perdido (WiFi OK pero sin salida)!");
        }
      }
      
      // Detectar recuperación de internet
      if (pingOK && !internetOnline) {
        internetOnline = true;
        pingFailsForNextReset = MAX_PING_FAILS_BEFORE_RESET;  // Resetear backoff
        DEBUG_PRINTLN("[INFO] Internet restaurado!");
      }
    }
    
    // Paso 3: Procesar reconexión si estábamos desconectados y ahora hay internet
    if (wasDisconnected && internetOnline) {
      DEBUG_PRINTLN("[INFO] Conexion restaurada, esperando estabilizacion...");
      delay(2000);
      
      // Verificar que sigue online
      int pingCheck = WiFi.ping(PING_TARGET);  // Sin TTL
      if (pingCheck < 0) {
        DEBUG_PRINTLN("[WARNING] Internet inestable, esperando...");
        internetOnline = false;
      } else {
        wasDisconnected = false;
        
        // Reinicializar cliente SSL (limpieza completa)
        client.stop();
        delay(500);
        client.setInsecure();
        client.setTimeout(15000);
        delay(500);
        
        // Re-sync NTP (reloj puede haber derivado tras horas offline)
        if (bootEpoch == 0) {
          initNTP();
        } else {
          maybeResyncNTP();
        }
        if (bootEpoch == 0) {
          bootEpoch = getCurrentEpochTime();
          DEBUG_PRINT("[INFO] bootEpoch actualizado tras reconexion: ");
          DEBUG_PRINTLN((long)bootEpoch);
        }
        
        unsigned long offlineSeconds = (millis() - disconnectedAtMillis) / 1000;
        
        // Descartar mensajes acumulados durante el corte antes de volver a operar.
        int pendingMsgs = drainTelegramBacklog("reconexion", true);
        if (pendingMsgs < 0) {
          wasDisconnected = true;
          internetOnline = false;
          DEBUG_PRINTLN("[WARNING] No se pudo drenar Telegram; se reintentara antes de operar");
          lastBotCheck = millis();
          return;
        }
        sendRebootAlertIfNeeded();
        
        // Enviar alerta con causa y reintentos
        String causeStr = (disconnectCause == DISCONNECT_WIFI) ? "WiFi (router)" : "Internet (sin salida)";
        String msg = "Conexion restaurada.\nCausa: " + causeStr + "\nOffline: " + String(offlineSeconds) + "s\nHora: " + getNTPTimeString();
        if (pendingMsgs > 0) {
          msg += "\nMensajes en cola: " + String(pendingMsgs);
        }
        
        for (int i = 0; i < NUM_REBOOT_ALERT_USERS; i++) {
          char chatIdStr[21];
          sprintf(chatIdStr, "%lld", REBOOT_ALERT_USERS[i]);
          
          bool sent = false;
          for (int retry = 0; retry < 3 && !sent; retry++) {
            if (retry > 0) {
              DEBUG_PRINT("[INFO] Reintento ");
              DEBUG_PRINTLN(retry);
              delay(1000);
            }
            sent = bot.sendMessage(String(chatIdStr), msg, "");
          }
          
          DEBUG_PRINT("[INFO] Alerta reconexion a ");
          DEBUG_PRINT(chatIdStr);
          DEBUG_PRINTLN(sent ? " OK" : " FALLO (3 intentos)");
          delay(200);
        }
        DEBUG_PRINTLN("[INFO] Proceso de reconexion completado");
      }
    }

    maybeResyncNTP();

    // Ejecución programada (ART): una vez por minuto cuando coincide el horario
    int currentHHMM = getCurrentART_HHMM();
    time_t nowEpoch = getCurrentEpochTime();
    long thisMinute = (nowEpoch > 0) ? (long)(nowEpoch / 60) : -1;
    if (scheduledOpenHHMM != 0 && currentHHMM == scheduledOpenHHMM && thisMinute >= 0 && thisMinute != lastScheduledOpenMinute) {
      lastScheduledOpenMinute = thisMinute;
      if (nowEpoch > 0) lastOpenEpoch = nowEpoch;
      DEBUG_PRINTLN("[DEBUG] loop: Ejecutando OPEN programado (única vez)");
      scheduledOpenHHMM = 0;
      saveScheduledToEEPROM();  // V3.1: marcar como consumido antes de mover salidas
      for (int i = 0; i < NUM_AUTHORIZED_USERS; i++) {
        char chatIdStr[21];
        sprintf(chatIdStr, "%lld", AUTHORIZED_USERS[i]);
        bot.sendMessage(String(chatIdStr), "⏳ Ejecutando OPEN...", "");
        delay(100);
      }
      executeOpenSequence();
      for (int i = 0; i < NUM_AUTHORIZED_USERS; i++) {
        char chatIdStr[21];
        sprintf(chatIdStr, "%lld", AUTHORIZED_USERS[i]);
        bot.sendMessageWithInlineKeyboard(String(chatIdStr), "✅ Secuencia OPEN ejecutada", "", createInlineKeyboard());
        delay(100);
      }
    }
    if (scheduledCloseHHMM != 0 && currentHHMM == scheduledCloseHHMM && thisMinute >= 0 && thisMinute != lastScheduledCloseMinute) {
      lastScheduledCloseMinute = thisMinute;
      if (nowEpoch > 0) lastCloseEpoch = nowEpoch;
      DEBUG_PRINTLN("[DEBUG] loop: Ejecutando CLOSE programado (única vez)");
      scheduledCloseHHMM = 0;
      saveScheduledToEEPROM();  // V3.1: marcar como consumido antes de mover salidas
      for (int i = 0; i < NUM_AUTHORIZED_USERS; i++) {
        char chatIdStr[21];
        sprintf(chatIdStr, "%lld", AUTHORIZED_USERS[i]);
        bot.sendMessage(String(chatIdStr), "⏳ Ejecutando CLOSE...", "");
        delay(100);
      }
      executeCloseSequence();
      for (int i = 0; i < NUM_AUTHORIZED_USERS; i++) {
        char chatIdStr[21];
        sprintf(chatIdStr, "%lld", AUTHORIZED_USERS[i]);
        bot.sendMessageWithInlineKeyboard(String(chatIdStr), "✅ Secuencia CLOSE ejecutada", "", createInlineKeyboard());
        delay(100);
      }
    }

    // Solo consultar Telegram si hay internet confirmado
    if (internetOnline) {
      if (!telegramStartupBacklogDrained) {
        int drained = drainTelegramBacklog("primer ciclo online", false);
        if (drained < 0) {
          internetOnline = false;
          lastBotCheck = millis();
          return;
        }
        sendRebootAlertIfNeeded();
      }

      // V3.0: Cerrar conexión TLS antes de getUpdates para limpiar zombis
      client.stop();
      
      int numNewMessages = bot.getUpdates(bot.last_message_received + 1);
      Serial.print("New msj: ");
      Serial.println(numNewMessages);
      digitalWrite(16, !digitalRead(16));

      if (numNewMessages > 0) {
        handleNewMessages(numNewMessages);
      }
    } else {
      // Sin internet: solo parpadear LED para indicar que el loop corre
      static unsigned long lastOfflineBlink = 0;
      if (millis() - lastOfflineBlink > 2000) {
        digitalWrite(16, !digitalRead(16));
        lastOfflineBlink = millis();
      }
    }

    if (pendingAction == PENDING_OPEN) {
      pendingAction = PENDING_NONE;
      String chatId = pendingChatId;
      pendingChatId = "";
      lastActionTime = millis();
      DEBUG_PRINTLN("[DEBUG] loop: Ejecutando secuencia OPEN (diferida)");
      time_t nowEpoch = getCurrentEpochTime();
      if (nowEpoch > 0) lastOpenEpoch = nowEpoch;
      executeOpenSequence();
      if (chatId.length() > 0) {
        bot.sendMessageWithInlineKeyboard(chatId, "✅ Secuencia OPEN ejecutada", "", createInlineKeyboard());
      }
    } else if (pendingAction == PENDING_CLOSE) {
      pendingAction = PENDING_NONE;
      String chatId = pendingChatId;
      pendingChatId = "";
      lastActionTime = millis();
      DEBUG_PRINTLN("[DEBUG] loop: Ejecutando secuencia CLOSE (diferida)");
      time_t nowEpoch = getCurrentEpochTime();
      if (nowEpoch > 0) lastCloseEpoch = nowEpoch;
      executeCloseSequence();
      if (chatId.length() > 0) {
        bot.sendMessageWithInlineKeyboard(chatId, "✅ Secuencia CLOSE ejecutada", "", createInlineKeyboard());
      }
    }

    lastBotCheck = millis();
  }

  // V3.0.5: Heartbeat para watchdog con clock de Pico SDK (IRQ-safe)
  lastLoopHeartbeat = nowMs();
}
