#include "weather_manager.h"

#include <Preferences.h>
#include "provider_http.h"

namespace {

// A single NVS blob prevents a power cut from mixing readings. Do not treat
// pre-v2 data (no timestamp or location) as a forecast for the new location.
struct Cache {
  uint32_t version = 2;
  float latitude = 0;
  float longitude = 0;
  char host[64] = {};
  uint32_t fetched = 0;
  uint32_t observed = 0;
  uint8_t kind = 0;
  int8_t temperature = 0;
  uint8_t daytime = 0;
  uint8_t reserved = 0;
};

}  // namespace

bool WeatherManager::begin(const AppConfig& config) {
  config_ = &config;
  if (!config.weatherEnabled) return true;
  if (!provider::validHost(config.weatherHost)) return false;
  loadCache();
  if (!config.networkCount) return true;
  return xTaskCreatePinnedToCore(taskEntry, "weather-poll", 8192, this,
                                 1, &task_, 0) == pdPASS;
}

void WeatherManager::update(uint32_t nowMs) {
  if (!task_) return;
  const uint32_t now = provider::epoch();
  const bool online = WiFi.status() == WL_CONNECTED && !networkPaused();
  portENTER_CRITICAL(&mux_);
  nowMs = millis();
  if (snapshot_.live && (!online || !provider::weatherFresh(snapshot_, now, nowMs)))
    snapshot_.live = false;
  portEXIT_CRITICAL(&mux_);
}

void WeatherManager::requestRefresh() {
  if (task_) xTaskNotifyGive(task_);
}

void WeatherManager::snapshot(WeatherSnapshot& destination) {
  portENTER_CRITICAL(&mux_);
  destination = snapshot_;
  portEXIT_CRITICAL(&mux_);
}

void WeatherManager::taskEntry(void* context) {
  static_cast<WeatherManager*>(context)->runTask();
}

void WeatherManager::runTask() {
  uint32_t backoff = 0;
  uint32_t lastAttempt = 0;
  bool connected = false;
  bool requested = false;
  for (;;) {
    const bool ready = !networkPaused() && WiFi.status() == WL_CONNECTED &&
                       provider::epoch();
    const uint32_t elapsed = millis() - lastAttempt;
    if (ready && (!connected || elapsed >= (backoff ? backoff : provider::kRefreshMs) ||
                  (requested && elapsed >= 30000))) {
      requested = false;
      lastAttempt = millis();
      WeatherSnapshot result;
      if (fetchWeather(result) && !networkPaused()) {
        result.lastUpdateMs = millis();
        portENTER_CRITICAL(&mux_);
        snapshot_ = result;
        portEXIT_CRITICAL(&mux_);
        saveCache(result);
        backoff = 0;
      } else {
        portENTER_CRITICAL(&mux_);
        snapshot_.live = false;
        portEXIT_CRITICAL(&mux_);
        backoff = provider::retryDelay(backoff);
      }
    }
    connected = ready;
    if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(250))) requested = true;
  }
}

bool WeatherManager::fetchWeather(WeatherSnapshot& result) {
  provider::Endpoint target;
  target.tls = true;
  target.port = 443;
  strlcpy(target.host, config_->weatherHost, sizeof(target.host));
  char path[160];
  JsonDocument doc;
  return provider::weatherPath(path, sizeof(path), config_->weatherLatitude,
                               config_->weatherLongitude) &&
         provider::getJson(target, path, nullptr, doc) &&
         provider::parseWeather(doc, provider::epoch(), result);
}

void WeatherManager::loadCache() {
  Preferences store;
  if (!store.begin("meg-weather", true)) return;
  Cache record;
  const size_t size = store.getBytes("forecast", &record, sizeof(record));
  store.end();
  if (size != sizeof(record) || record.version != 2 ||
      record.latitude != config_->weatherLatitude ||
      record.longitude != config_->weatherLongitude ||
      strncmp(config_->weatherHost, record.host, sizeof(record.host)) ||
      record.kind == 0 || record.kind > static_cast<uint8_t>(WeatherKind::Fog) ||
      record.daytime > 1 || record.temperature < -100 || record.temperature > 70 ||
      !provider::fresh(record.observed, record.fetched, 1800)) return;
  lastWriteEpoch_ = snapshot_.lastSuccessEpoch = record.fetched;
  snapshot_.observationEpoch = record.observed;
  snapshot_.temperatureC = record.temperature;
  snapshot_.kind = static_cast<WeatherKind>(record.kind);
  snapshot_.daytime = record.daytime;
  snapshot_.available = true;
  snapshot_.live = false;
}

void WeatherManager::saveCache(const WeatherSnapshot& value) {
  if (lastWriteEpoch_ && value.lastSuccessEpoch >= lastWriteEpoch_ &&
      value.lastSuccessEpoch - lastWriteEpoch_ < 900) return;
  Cache record;
  record.latitude = config_->weatherLatitude;
  record.longitude = config_->weatherLongitude;
  strlcpy(record.host, config_->weatherHost, sizeof(record.host));
  record.fetched = value.lastSuccessEpoch;
  record.observed = value.observationEpoch;
  record.kind = static_cast<uint8_t>(value.kind);
  record.temperature = value.temperatureC;
  record.daytime = value.daytime;
  Preferences store;
  if (!store.begin("meg-weather", false)) return;
  if (store.putBytes("forecast", &record, sizeof(record)) == sizeof(record))
    lastWriteEpoch_ = record.fetched;
  store.end();
}
