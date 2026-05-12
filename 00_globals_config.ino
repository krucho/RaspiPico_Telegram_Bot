/*
 * telegram_bot_pico V3.1 - Globals and config
 * Includes, bot instance, variables, DEBUG macros.
 * Forward declarations for NTP, EEPROM, watchdog.
 */
#include <WiFi.h>
#include <UniversalTelegramBot.h>
#include <EEPROM.h>
#include <stdio.h>
#include <time.h>
#include "hardware/watchdog.h"
#include "pico/time.h"
#include "config.h"

// Instancia del bot de Telegram
WiFiClientSecure client;
UniversalTelegramBot bot(BOT_TOKEN, client);
String KB_INLINE;
String KB_OPEN;
String KB_CLOSE;
const char* FIRMWARE_VERSION = "V3.1";

// Variables de control
unsigned long lastBotCheck = 0;
const unsigned long BOT_CHECK_INTERVAL = 100; // V3.0: 100ms (throttling real lo hace longPoll)
const unsigned long MESSAGE_MAX_AGE_MS = 30000; // Timeout al procesar un batch (secuencia larga)
const unsigned long MESSAGE_MAX_AGE_SECONDS = 20; // Mensajes más viejos que esto (seg) se ignoran (evita acciones fantasma)

// ============================================
// FLAGS DE CONFIGURACIÓN
// ============================================
const bool ENABLE_SECURITY_ALERTS = true;  // true = activar alertas de seguridad, false = desactivar
const bool ENABLE_SERIAL_DEBUG = true;     // true = activar debug por Serial, false = desactivar

// Variables para alertas de seguridad
unsigned long lastUnauthorizedAlert = 0;
long long lastUnauthorizedUserId = 0;
const unsigned long ALERT_COOLDOWN = 60000; // 60 segundos entre alertas del mismo usuario

// Debounce para comandos de acción (ignorar taps muy cercanos en el tiempo)
unsigned long lastActionTime = 0;
const unsigned long ACTION_DEBOUNCE_MS = 5000; // ms: taps muy seguidos (on/off, etc.)
// Cooldown largo para OPEN/CLOSE: un segundo tap que llega en el siguiente getUpdates (varios seg después) se ignora
const unsigned long SEQUENCE_COOLDOWN_MS = 60000; // 20 s: evita ejecutar 2 veces si el usuario tocó 2 veces
// Filtro global por update_id (At-Least-Once): descarta cualquier update ya procesado, sin importar el comando
long lastProcessedUpdateId = 0;
// V3.1: hasta drenar la cola inicial, no se procesan updates viejos despues de un corte/reinicio.
bool telegramStartupBacklogDrained = false;
bool rebootAlertSent = false;
String rebootAlertMessage = "";

// Ejecución diferida: la secuencia OPEN/CLOSE se ejecuta en el loop(), no dentro de handleNewMessages.
#define PENDING_NONE  0
#define PENDING_OPEN  1
#define PENDING_CLOSE 2
int pendingAction = PENDING_NONE;
String pendingChatId = "";

// NTP: última vez que se hizo re-sync (para re-sync periódico opcional)
unsigned long lastNTPResync = 0;

// Última ejecución de OPEN/CLOSE (epoch UTC) para mostrar en confirmación
time_t lastOpenEpoch = 0;
time_t lastCloseEpoch = 0;

// Programados: horario ART en HHMM (0 = desactivado). Ej.: 900 = 09:00, 1830 = 18:30
int scheduledOpenHHMM = 0;
int scheduledCloseHHMM = 0;
// Evitar ejecutar dos veces en el mismo minuto
long lastScheduledOpenMinute = -1;
long lastScheduledCloseMinute = -1;

// V2.3: Epoch de arranque (para filtro agresivo post-reinicio)
time_t bootEpoch = 0;

// V2.3: Detección de desconexión WiFi/Internet
bool wasDisconnected = false;
unsigned long disconnectedAtMillis = 0;
// V3.0.5: Causa de la desconexión (0=wifi, 1=internet)
#define DISCONNECT_WIFI    0
#define DISCONNECT_INTERNET 1
int disconnectCause = DISCONNECT_WIFI;

// V2.3: Ping periódico para detectar pérdida de internet (no solo WiFi)
const unsigned long INTERNET_CHECK_INTERVAL_MS = 30000;  // Cada 30 segundos
const IPAddress PING_TARGET(8, 8, 8, 8);  // Google DNS - muy confiable
unsigned long lastInternetCheck = 0;
bool internetOnline = true;  // Asumimos online al arrancar
int consecutivePingFails = 0;  // Contador de fallos consecutivos
int pingFailsForNextReset = 3; // Backoff: crece tras cada reset WiFi (3, 6, 12...)
const int MAX_PING_FAILS_BEFORE_RESET = 3;   // Valor inicial
const int MAX_PING_BACKOFF_LIMIT = 60;        // Tope: ~30 min entre resets

// V2.3: EEPROM - direcciones para persistencia de programaciones
#define EEPROM_ADDR_OPEN  0   // 2 bytes (int16_t)
#define EEPROM_ADDR_CLOSE 2   // 2 bytes (int16_t)
#define EEPROM_ADDR_MAGIC 4   // 1 byte (0xA5 = datos válidos)
#define EEPROM_MAGIC_VALUE 0xA5

// ============================================
// V3.0.5: WATCHDOG + HEARTBEAT
// ============================================
// volatile porque lastLoopHeartbeat se lee desde ISR del timer
volatile uint32_t lastLoopHeartbeat = 0;
struct repeating_timer wdt_timer;
const unsigned long WDT_HEARTBEAT_TIMEOUT_MS = 120000;  // 2 minutos: margen para CLOSE (50s) + long poll
const unsigned long WDT_TIMEOUT_MS = 8000;              // 8 segundos: max seguro para RP2040

// ============================================
// DEBUG MACROS
// ============================================
#define DEBUG_PRINT(x) if(ENABLE_SERIAL_DEBUG) Serial.print(x)
#define DEBUG_PRINTLN(x) if(ENABLE_SERIAL_DEBUG) Serial.println(x)

// ============================================
// NTP (definidas en 04_ntp.ino)
// ============================================
time_t getCurrentEpochTime();
String getNTPTimeString();
String formatEpochAsART(time_t epoch);  // "" si epoch <= 0
int getCurrentART_HHMM();  // Hora ART como HHMM (0-2359), -1 si NTP no listo
void initNTP();
void maybeResyncNTP();

// ============================================
// EEPROM (definidas en 06_eeprom.ino)
// ============================================
void initEEPROM();
void saveScheduledToEEPROM();

// ============================================
// WATCHDOG + teclados cacheados (definidas en 07_watchdog.ino y 03_inline_keyboard_commands.ino)
// ============================================
uint32_t nowMs();
void initWatchdog();
void initKeyboardCache();
