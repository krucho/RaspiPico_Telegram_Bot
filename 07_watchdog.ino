/*
 * telegram_bot_pico V3.0.5 - Watchdog con timer de hardware
 *
 * Usa un repeating timer del Pico SDK (interrupcion HW) para alimentar el
 * watchdog cada 4 segundos. El timer solo alimenta si el loop principal
 * actualizo lastLoopHeartbeat en los ultimos WDT_HEARTBEAT_TIMEOUT_MS (2 min).
 *
 * Si el sistema se cuelga de verdad (heap, TLS, WiFi, etc.):
 *   1. lastLoopHeartbeat deja de actualizarse
 *   2. Tras 2 min, el timer deja de alimentar el watchdog
 *   3. Tras 8 seg mas, el watchdog reinicia el sistema
 *
 * El timeout de 2 min da margen para operaciones largas:
 *   - executeCloseSequence() tiene delay(50000) = 50 seg
 *   - longPoll = 10 -> getUpdates bloquea hasta ~11.5 seg
 */

uint32_t nowMs() {
  return (uint32_t)to_ms_since_boot(get_absolute_time());
}

// Callback del timer HW - corre en contexto de interrupcion (ISR)
// Debe ser corta y no usar funciones que no sean interrupt-safe.
bool wdt_timer_callback(struct repeating_timer *t) {
  (void)t;  // No usado
  if ((uint32_t)(nowMs() - lastLoopHeartbeat) < WDT_HEARTBEAT_TIMEOUT_MS) {
    watchdog_update();
  }
  // Si heartbeat expiró, no alimentamos -> watchdog reinicia en 8s
  return true;  // true = seguir repitiendo
}

// Inicializar watchdog + timer. Llamar al final de setup().
void initWatchdog() {
  lastLoopHeartbeat = nowMs();
  watchdog_enable(WDT_TIMEOUT_MS, 1);  // 8s timeout, pause on debug
  // Timer negativo = intervalo desde el FIN del callback anterior (más estable)
  add_repeating_timer_ms(-4000, wdt_timer_callback, NULL, &wdt_timer);
  DEBUG_PRINTLN("[WDT] Watchdog habilitado (8s) + timer HW (4s)");
}
