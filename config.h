#ifndef CONFIG_H
#define CONFIG_H

// ============================================
// CONFIGURACIÓN WiFi
// ============================================

const char* WIFI_SSID = "TeleCentro-58C4";
const char* WIFI_PASSWORD = "ExtraSeGur4Pa55";


// ============================================
// CONFIGURACIÓN Telegram Bot
// ============================================
// Obtén el token de @BotFather en Telegram
const char* BOT_TOKEN = "8384864444:AAtttt3-XNRlo9-yKHsgo1_tiPEKIrAw5";


// ============================================
// WHITELIST DE USUARIOS AUTORIZADOS
// ============================================
// Agrega los IDs de los usuarios de Telegram autorizados
// Para obtener tu ID, envía un mensaje a @userinfobot en Telegram
// o revisa los logs del bot cuando recibas un mensaje
// Nota: Usamos long long para soportar IDs grandes (10 dígitos)
const long long AUTHORIZED_USERS[] = {
  // Ejemplo: 123456789,  // Tu ID de usuario
  // Agrega más IDs separados por comas
  83498323335, // Fulano
  69729332329,  // Mengano
};

const int NUM_AUTHORIZED_USERS = sizeof(AUTHORIZED_USERS) / sizeof(AUTHORIZED_USERS[0]);

// ============================================
// ALERTAS DE REINICIO Y RECONEXION
// ============================================
// Admin Users

// IDs de usuarios que reciben alertas de reinicio y reconexion WiFi
// Puede ser un subconjunto de AUTHORIZED_USERS o la misma lista
const long long REBOOT_ALERT_USERS[] = {
  83498323335, // Fulano
};
const int NUM_REBOOT_ALERT_USERS = sizeof(REBOOT_ALERT_USERS) / sizeof(REBOOT_ALERT_USERS[0]);

// ============================================
// CONFIGURACIÓN GPIO
// ============================================
// Pines GPIO disponibles para controlar (ajusta según tus necesidades)

// A 11
// B 10
// C 9
// D 8

//Open 9 then 11
//Close 9, then 10 after a long delay finally 8

const int GPIO_PINS[] = {8, 9, 10, 11};
const int NUM_GPIO_PINS = sizeof(GPIO_PINS) / sizeof(GPIO_PINS[0]);

// ============================================
// CONFIGURACIÓN NTP
// ============================================
// Servidores NTP para sincronizar hora (Arduino-Pico)
// Base para edad real de mensajes y futuras acciones por horario
const char* NTP_SERVER_PRIMARY   = "pool.ntp.org";
const char* NTP_SERVER_SECONDARY = "time.nist.gov";
const unsigned long NTP_WAIT_MS = 15000;       // Timeout sincronización al arranque (ms)
const unsigned long NTP_RESYNC_INTERVAL_MS = 3600000;  // Re-sincronizar cada 60 min (opcional)

// Zona horaria para mostrar la hora (Argentina = UTC-3, ART)
// Offset en segundos: Argentina = -3*3600
const long TIMEZONE_OFFSET_SECONDS = -3 * 3600;

#endif
