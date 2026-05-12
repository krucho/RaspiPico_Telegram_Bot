/*
 * telegram_bot_pico V2.2 - NTP (+ getCurrentART_HHMM para programados)
 * Arduino-Pico: NTP built into WiFi (NTP.begin, NTP.waitSet, time()).
 */

#include <time.h>

// Umbral: epoch mayor a esto se considera NTP sincronizado (evita usar hora por defecto 1970)
#define NTP_EPOCH_MIN_VALID 1600000000  // Sep 2020

// Día de la semana en español (tm_wday: 0=Dom, 1=Lun, ... 6=Sáb)
static const char* const DIA_SEMANA[] = {"Dom", "Lun", "Mar", "Mié", "Jue", "Vie", "Sáb"};

// ============================================
// NTP
// ============================================

void initNTP() {
  NTP.begin(NTP_SERVER_PRIMARY, NTP_SERVER_SECONDARY);
  bool ok = NTP.waitSet(NTP_WAIT_MS);
  if (ok) {
    time_t now = time(nullptr);
    DEBUG_PRINT("[SETUP] NTP sincronizado: ");
    DEBUG_PRINTLN(getNTPTimeString());
  } else {
    DEBUG_PRINTLN("[SETUP] NTP: timeout, hora no sincronizada (se usará fallback de antigüedad)");
  }
  lastNTPResync = millis();
}

time_t getCurrentEpochTime() {
  time_t now = time(nullptr);
  if (now > NTP_EPOCH_MIN_VALID) {
    return now;
  }
  return 0;
}

String getNTPTimeString() {
  time_t now = getCurrentEpochTime();
  if (now == 0) {
    return "";
  }
  return formatEpochAsART(now);
}

// Formatea un epoch (UTC) como hora Argentina: "Lun DD/MM 14:30". Devuelve "" si epoch <= 0.
String formatEpochAsART(time_t epoch) {
  if (epoch <= 0) {
    return "";
  }
  time_t localEpoch = epoch + TIMEZONE_OFFSET_SECONDS;
  struct tm timeinfo;
  gmtime_r(&localEpoch, &timeinfo);
  int wday = timeinfo.tm_wday;
  if (wday < 0 || wday > 6) wday = 0;
  int d = timeinfo.tm_mday;
  int m = timeinfo.tm_mon + 1;
  int h = timeinfo.tm_hour;
  int min = timeinfo.tm_min;
  char buf[24];
  sprintf(buf, "%s %02d/%02d %02d:%02d", DIA_SEMANA[wday], d, m, h, min);
  return String(buf);
}

// Hora actual en ART como HHMM (0-2359). -1 si NTP no está listo.
int getCurrentART_HHMM() {
  time_t now = getCurrentEpochTime();
  if (now <= 0) return -1;
  time_t localEpoch = now + TIMEZONE_OFFSET_SECONDS;
  struct tm timeinfo;
  gmtime_r(&localEpoch, &timeinfo);
  return timeinfo.tm_hour * 100 + timeinfo.tm_min;
}

void maybeResyncNTP() {
  if (WiFi.status() != WL_CONNECTED || !internetOnline) {
    return;
  }
  if (millis() - lastNTPResync < NTP_RESYNC_INTERVAL_MS) {
    return;
  }
  lastNTPResync = millis();
  NTP.begin(NTP_SERVER_PRIMARY, NTP_SERVER_SECONDARY);
  NTP.waitSet(3000);  // timeout corto para no bloquear
  if (getCurrentEpochTime() > 0) {
    DEBUG_PRINTLN("[NTP] Re-sincronización OK");
  }
}
