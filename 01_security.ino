/*
 * telegram_bot_pico V2.1 - Security
 * isUserAuthorized(), sendSecurityAlert().
 */

// ============================================
// FUNCIONES DE SEGURIDAD
// ============================================

bool isUserAuthorized(long long userId) {
  for (int i = 0; i < NUM_AUTHORIZED_USERS; i++) {
    if (AUTHORIZED_USERS[i] == userId) {
      return true;
    }
  }
  return false;
}

void sendSecurityAlert(long long unauthorizedUserId, String userName, String attemptedCommand) {
  if (!ENABLE_SECURITY_ALERTS) {
    DEBUG_PRINTLN("[SECURITY] Alertas deshabilitadas - Intento ignorado");
    return;
  }
  unsigned long currentTime = millis();
  bool shouldAlert = false;
  if (unauthorizedUserId != lastUnauthorizedUserId) {
    shouldAlert = true;
  } else if (currentTime - lastUnauthorizedAlert > ALERT_COOLDOWN) {
    shouldAlert = true;
  }
  if (!shouldAlert) {
    DEBUG_PRINTLN("[SECURITY] Alerta suprimida - Cooldown activo para este usuario");
    return;
  }
  lastUnauthorizedAlert = currentTime;
  lastUnauthorizedUserId = unauthorizedUserId;

  DEBUG_PRINTLN("\n[SECURITY] ========================================");
  DEBUG_PRINTLN("[SECURITY] ⚠️ Intento de acceso no autorizado detectado!");
  DEBUG_PRINT("[SECURITY] User ID: ");
  DEBUG_PRINTLN(unauthorizedUserId);
  DEBUG_PRINT("[SECURITY] Nombre: ");
  DEBUG_PRINTLN(userName.length() > 0 ? userName : "Desconocido");
  DEBUG_PRINT("[SECURITY] Comando intentado: ");
  DEBUG_PRINTLN(attemptedCommand.length() > 0 ? attemptedCommand : "N/A");
  DEBUG_PRINTLN("[SECURITY] Enviando alertas a usuarios autorizados...");

  String alertMessage = "🚨 ALERTA DE SEGURIDAD 🚨\n\n";
  alertMessage += "Intento de acceso no autorizado detectado:\n\n";
  alertMessage += "👤 Usuario: " + (userName.length() > 0 ? userName : "Desconocido") + "\n";
  char userIdStr[21];
  sprintf(userIdStr, "%lld", unauthorizedUserId);
  alertMessage += "🆔 User ID: " + String(userIdStr) + "\n";
  if (attemptedCommand.length() > 0) {
    alertMessage += "📝 Comando: " + attemptedCommand + "\n";
  }
  alertMessage += "\n⏰ " + String(millis() / 1000) + "s desde inicio";

  int alertsSent = 0;
  for (int i = 0; i < NUM_AUTHORIZED_USERS; i++) {
    char chatIdStr[21];
    sprintf(chatIdStr, "%lld", AUTHORIZED_USERS[i]);
    String authorizedChatId = String(chatIdStr);
    bool sent = bot.sendMessage(authorizedChatId, alertMessage, "");
    if (sent) {
      alertsSent++;
      DEBUG_PRINT("[SECURITY] ✓ Alerta enviada a usuario autorizado #");
      DEBUG_PRINTLN(i + 1);
    } else {
      DEBUG_PRINT("[SECURITY] ✗ Error al enviar alerta a usuario #");
      DEBUG_PRINTLN(i + 1);
    }
    delay(100);
  }
  DEBUG_PRINT("[SECURITY] Total de alertas enviadas: ");
  DEBUG_PRINTLN(alertsSent);
  DEBUG_PRINTLN("[SECURITY] ========================================\n");
}
