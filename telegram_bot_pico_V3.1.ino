/*
 * =============================================================================
 * Bot de Telegram para Raspberry Pi Pico W - V3.1
 * =============================================================================
 *
 * RESUMEN
 * -------
 * Igual que V3.0.5 mas: arranque robusto cuando vuelve la luz antes que
 * internet, drenaje seguro de cola Telegram y programados anti-duplicado.
 *
 * QUE TRAE LA V3.1
 * -----------------
 * - Long polling (bot.longPoll = 10): reduce ~10x las conexiones TLS,
 *   principal causa de fragmentacion de heap y cuelgues tras 10-30 horas.
 * - Watchdog con timer de hardware: reinicio automatico si el sistema se
 *   cuelga. Timer ISR alimenta el watchdog solo si el loop actualizo un
 *   heartbeat en los ultimos 2 minutos. Maximo downtime: ~2 min + 8 seg.
 * - Diagnostico de causa de reset: el mensaje de reinicio indica si fue
 *   por watchdog (cuelgue), power-on, o carga de programa.
 * - client.setTimeout(15000): evita cuelgues indefinidos en handshake TLS.
 * - client.stop() antes de getUpdates(): limpia conexiones TLS zombi.
 * - String optimization: teclados inline como const char[] en lugar de
 *   crear objetos String en heap en cada llamada. reserve() en respuestas.
 * - Safe boot: si WiFi/Internet no esta disponible al arranque, el firmware
 *   entra al loop y reintenta en lugar de quedar en un while(1).
 * - Drenaje de cola Telegram tras reinicio/reconexion antes de operar.
 * - Programados marcados como consumidos antes de ejecutar salidas fisicas,
 *   evitando doble disparo si hay reset durante la secuencia.
 *
 * HERENCIA DE VERSIONES ANTERIORES
 * ---------------------------------
 * V2.3: Alerta reinicio, alerta reconexion WiFi+Internet (ping 8.8.8.8),
 *        filtro post-reinicio (bootEpoch), persistencia EEPROM.
 * V2.2: /open HHMM, /close HHMM, /cancelar, boton "Mas".
 * V2.1: NTP, hora ART, tabs modulares.
 *
 * TABS (orden de compilacion)
 * ---------------------------
 * 00_globals_config.ino   - Includes, bot, globals, watchdog vars/timer
 * 01_security.ino         - isUserAuthorized(), sendSecurityAlert()
 * 02_gpio_sequences.ino   - setupGPIO(), executeOpenSequence(), executeCloseSequence()
 * 03_inline_keyboard_commands.ino - Teclados const char[], handlers, reserve()
 * 04_ntp.ino              - NTP, getCurrentART_HHMM()
 * 05_handlers_setup_loop.ino - handleNewMessages(), setup(), loop(), alertas
 * 06_eeprom.ino           - initEEPROM(), saveScheduledToEEPROM()
 * 07_watchdog.ino         - wdt_timer_callback(), initWatchdog()
 *
 * NOTA COMPILACION
 * ----------------
 * El .ino con nombre de carpeta se compila primero; setup/loop estan en 05_.
 *
 * =============================================================================
 */
