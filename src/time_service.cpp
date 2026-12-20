#include "time_service.h"

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

#include <stdio.h>
#include <string.h>

#if __has_include("wifi_config.h")
#include "wifi_config.h"
#else
#define MEG_WIFI_SSID ""
#define MEG_WIFI_PASSWORD ""
#endif

namespace {

constexpr char kTimezone[] = "GMT0IST,M3.5.0/1,M10.5.0/2";
constexpr time_t kPlausibleEpoch = 1735689600;  // 2025-01-01 UTC.
constexpr uint32_t kWifiRetryMs = 30000;

constexpr char kWifiSsid[] = MEG_WIFI_SSID;
constexpr char kWifiPassword[] = MEG_WIFI_PASSWORD;

}  // namespace

void TimeService::begin(const char* timezone) {
  // ESP32 Arduino's C library accepts POSIX TZ rules without an installed
  // zoneinfo database. Keep the Ireland rule explicit while allowing the
  // application config to name the intended region.
  const char* rule = (timezone == nullptr || strcmp(timezone, "Europe/Dublin") == 0)
                         ? kTimezone
                         : "GMT0";
  setenv("TZ", rule, 1);
  tzset();

  wifiCredentialsConfigured_ = kWifiSsid[0] != '\0';
  if (!wifiCredentialsConfigured_) {
    snprintf(snapshot_.statusText, sizeof(snapshot_.statusText),
             "ADD WIFI SETTINGS TO SYNC");
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  WiFi.begin(kWifiSsid, kWifiPassword);
  lastWifiStartMs_ = millis();
}

void TimeService::update() {
  const uint32_t nowMs = millis();

  if (wifiCredentialsConfigured_) {
    snapshot_.wifiConnected = WiFi.status() == WL_CONNECTED;

    if (snapshot_.wifiConnected && !ntpConfigured_) {
      configTime(0, 0, "pool.ntp.org", "time.google.com");
      ntpConfigured_ = true;
    } else if (!snapshot_.wifiConnected &&
               nowMs - lastWifiStartMs_ >= kWifiRetryMs) {
      WiFi.begin(kWifiSsid, kWifiPassword);
      lastWifiStartMs_ = nowMs;
      ntpConfigured_ = false;
    }
  }

  if (lastSampleMs_ != 0 && nowMs - lastSampleMs_ < 1000) {
    return;
  }
  lastSampleMs_ = nowMs;

  const time_t epoch = time(nullptr);
  if (epoch < kPlausibleEpoch) {
    snapshot_.timeValid = false;
    snprintf(snapshot_.timeText, sizeof(snapshot_.timeText), "--:--");
    snprintf(snapshot_.dateText, sizeof(snapshot_.dateText), "DATE NEEDS SYNC");
    if (!wifiCredentialsConfigured_) {
      snprintf(snapshot_.statusText, sizeof(snapshot_.statusText),
               "ADD WIFI SETTINGS TO SYNC");
    } else if (snapshot_.wifiConnected) {
      snprintf(snapshot_.statusText, sizeof(snapshot_.statusText),
               "WAITING FOR NETWORK TIME");
    } else {
      snprintf(snapshot_.statusText, sizeof(snapshot_.statusText),
               "WIFI OFFLINE - RETRYING");
    }
    return;
  }

  struct tm localTime = {};
  localtime_r(&epoch, &localTime);
  snapshot_.timeValid = true;
  snapshot_.epoch = static_cast<uint32_t>(epoch);
  snapshot_.localYear = static_cast<uint16_t>(localTime.tm_year + 1900);
  snapshot_.localMonth = static_cast<uint8_t>(localTime.tm_mon + 1);
  snapshot_.localDay = static_cast<uint8_t>(localTime.tm_mday);
  snapshot_.localHour = static_cast<uint8_t>(localTime.tm_hour);
  snapshot_.localMinute = static_cast<uint8_t>(localTime.tm_min);
  snapshot_.localDayKey = static_cast<int32_t>(snapshot_.localYear) * 10000 +
                          static_cast<int32_t>(snapshot_.localMonth) * 100 +
                          snapshot_.localDay;
  strftime(snapshot_.timeText, sizeof(snapshot_.timeText), "%H:%M", &localTime);
  strftime(snapshot_.dateText, sizeof(snapshot_.dateText), "%a  %d %b",
           &localTime);
  snprintf(snapshot_.statusText, sizeof(snapshot_.statusText),
           snapshot_.wifiConnected ? "LOCAL TIME SYNCED" : "TIME FROM LAST SYNC");

  snapshot_.christmasDay = localTime.tm_mon == 11 && localTime.tm_mday == 25;

  struct tm christmas = {};
  christmas.tm_year = localTime.tm_year;
  christmas.tm_mon = 11;
  christmas.tm_mday = 25;
  christmas.tm_isdst = -1;

  if (localTime.tm_mon == 11 && localTime.tm_mday > 25) {
    ++christmas.tm_year;
  }

  const time_t christmasEpoch = mktime(&christmas);
  const int64_t secondsLeft = static_cast<int64_t>(christmasEpoch - epoch);
  snapshot_.daysUntilChristmas = snapshot_.christmasDay
                                     ? 0
                                     : static_cast<uint16_t>(
                                           secondsLeft <= 0
                                               ? 0
                                               : (secondsLeft + 86399) / 86400);
}
