# Bot de Telegram para Raspberry Pi Pico W

Control de secuencias GPIO mediante Telegram con foco en estabilidad 24/7.

La versión recomendada actualmente es `telegram_bot_pico_V3.1`.

## Qué cambia en V3.1

- Arranque tolerante a cortes: si vuelve la luz antes que WiFi/Internet, el firmware ya no queda atrapado en `setup()` y sigue reintentando desde `loop()`.
- Cola de Telegram segura: al recuperar conexión descarta mensajes acumulados durante el corte antes de volver a operar.
- Programados anti-duplicado: una apertura/cierre programado se marca como consumido antes de mover salidas, evitando doble ejecución si hay reset durante la secuencia.
- Alerta de reinicio pendiente: si no puede enviarse al arranque, se intenta cuando vuelve internet.

## Qué incluye (V3.1)

- Control de secuencias `OPEN` y `CLOSE` con confirmación.
- Programación por horario: `/open HHMM` y `/close HHMM` (con o sin espacio, por ejemplo `/open900`).
- Cancelación unificada de tareas programadas: `/cancelar`.
- Whitelist de usuarios autorizados + alertas de seguridad.
- Hora real con NTP (ART UTC-3), filtrado de mensajes viejos y post-reinicio.
- Persistencia en EEPROM de programaciones.
- Alertas a admins por reinicio y reconexión (incluye causa de reconexión).
- Hardening para 24/7: long polling, timeout TLS, limpieza de cliente TLS, watchdog por timer HW.

## Requisitos

### Hardware

- Raspberry Pi Pico W
- Actuadores o relés según tu instalación

### Software

- Arduino IDE (1.8.x o 2.x)
- Core RP2040 de Earle Philhower
- Librería `UniversalTelegramBot` (Brian Lough)

## Instalación rápida

### 1) Instalar core RP2040

En Arduino IDE, agregar esta URL de tarjetas:

```
https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
```

Luego instalar `Raspberry Pi Pico/RP2040 (Earle Philhower)` desde el Gestor de Placas.

### 2) Instalar librería Telegram

Desde `Administrar Bibliotecas`, instalar `UniversalTelegramBot` de Brian Lough.

### 3) Abrir la versión correcta

Abrí el sketch principal:

`telegram_bot_pico_V3.1/telegram_bot_pico_V3.1.ino`

### 4) Configurar `config.h`

Editar `telegram_bot_pico_V3.1/config.h`:

```cpp
const char* WIFI_SSID = "TU_SSID";
const char* WIFI_PASSWORD = "TU_PASSWORD";
const char* BOT_TOKEN = "TU_TOKEN_BOTFATHER";

const long long AUTHORIZED_USERS[] = {
  1234567890,  // IDs autorizados
};
const int NUM_AUTHORIZED_USERS = sizeof(AUTHORIZED_USERS) / sizeof(AUTHORIZED_USERS[0]);

const long long REBOOT_ALERT_USERS[] = {
  1234567890,  // admins que reciben alertas de reinicio/reconexion
};
const int NUM_REBOOT_ALERT_USERS = sizeof(REBOOT_ALERT_USERS) / sizeof(REBOOT_ALERT_USERS[0]);
```

### 5) Compilar y subir

- Placa: `Raspberry Pi Pico W`
- Puerto: COM correspondiente
- Subir

## Comandos disponibles

- `/start` iniciar
- `/help` ayuda completa
- `/status` estado GPIO
- `/ping` estado general + versión de firmware
- `/on` menú inline
- `/off` menú inline
- `/open` abrir (con confirmación)
- `/close` cerrar (con confirmación)
- `/open HHMM` programar apertura una sola vez (ej: `/open900` o `/open 0900`)
- `/close HHMM` programar cierre una sola vez (ej: `/close1830` o `/close 1830`)
- `/cancelar` cancelar todas las programaciones
- `/more` atajo a opciones avanzadas

## Comportamiento de conectividad

- Si se cae solo internet (WiFi sigue conectado), se detecta por `ping` a `8.8.8.8`.
- Si se cae WiFi/router, se detecta por `WiFi.status()`.
- Al reconectar, el bot envía alerta a `REBOOT_ALERT_USERS` con:
  - tipo de reconexión (`WiFi (router)` o `Internet (sin salida)`)
  - tiempo offline
  - hora
- Durante corte de internet no consulta Telegram (`getUpdates`) para evitar desgaste TLS.
- Reintentos de reset de WiFi usan backoff progresivo para no castigar el stack en cortes largos.

## Arquitectura por tabs (V3.1)

- `00_globals_config.ino`: includes, globals, config runtime
- `01_security.ino`: autorización y alertas
- `02_gpio_sequences.ino`: secuencias GPIO
- `03_inline_keyboard_commands.ino`: teclados y handlers de comandos
- `04_ntp.ino`: NTP, hora ART y formato de fecha
- `05_handlers_setup_loop.ino`: `handleNewMessages()`, `setup()`, `loop()`
- `06_eeprom.ino`: persistencia de programaciones
- `07_watchdog.ino`: watchdog + timer de hardware

## Solución de problemas

### No conecta a WiFi

- Verificar SSID/password en `config.h`.
- Confirmar señal estable de la red.
- Revisar Monitor Serial (`[WARNING]` y `[SETUP]`).

### Responde al serial pero no a Telegram

- Verificar `BOT_TOKEN`.
- Verificar que tu ID esté en `AUTHORIZED_USERS`.
- Revisar que haya internet real (no solo enlace WiFi).

### Tras varias horas sin internet no vuelve

V3.1 incorpora mitigaciones para este escenario:

- skip de `getUpdates()` sin internet
- backoff progresivo de resets WiFi
- limpieza TLS y resync NTP al recuperar conexión

Si persiste, revisar logs seriales de `PING`, `WiFi` y `WATCHDOG`.

## Seguridad y buenas prácticas

- No subir `config.h` con credenciales reales.
- Si un token se filtró, regenerarlo en `@BotFather`.
- El proyecto usa `client.setInsecure()` por simplicidad.

## Estructura general del repo

```
Telegram Bot IOT/
├── telegram_bot_pico_V1.0 ... V3.1/
├── README.md
└── (otros archivos de pruebas/utilidad)
```
