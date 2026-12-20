#include "presence_manager.h"
#include "provider_http.h"

bool PresenceManager::begin(const AppConfig& config) {
  config_ = &config;
  snapshot_.count = config.peopleCount;
  snapshot_.simulated = config.presenceMode == PresenceMode::Simulated;
  intervalMs_ = constrain(config.presencePollSeconds, 15, 30) * 1000UL;
  for (uint8_t i = 0; i < snapshot_.count; ++i) {
    const PersonConfig& setting = config.people[i];
    PresenceRecord& person = snapshot_.people[i];
    strlcpy(person.id, setting.id, sizeof(person.id));
    strlcpy(person.name, setting.name, sizeof(person.name));
    strlcpy(person.avatar, setting.avatar, sizeof(person.avatar));
    if (snapshot_.simulated) {
      person.lastConfirmed = person.state =
          setting.demoHome ? PresenceState::Home : PresenceState::Away;
      person.hasData = true;
      person.stale = false;
    }
  }

  if (config.presenceMode != PresenceMode::HomeAssistant) return true;
  provider::Endpoint endpoint;
  if (!endpoint.parse(config.homeAssistantUrl) ||
      !provider::validToken(config.homeAssistantToken)) return false;
  if (!config.networkCount || !snapshot_.count) return true;
  return xTaskCreatePinnedToCore(taskEntry, "presence-poll", 8192, this,
                                 1, &task_, 0) == pdPASS;
}

void PresenceManager::update(uint32_t nowMs) {
  if (!task_) return;
  const uint32_t now = provider::epoch();
  const bool online = now && WiFi.status() == WL_CONNECTED && !networkPaused();
  const uint32_t age = config_->deviceFreshMinutes * 60UL;
  portENTER_CRITICAL(&mux_);
  // Include any publish that raced the original caller's millis() sample.
  nowMs = millis();
  if (!online || nowMs - snapshot_.lastUpdateMs > intervalMs_ * 2)
    snapshot_.serviceOnline = false;
  for (uint8_t i = 0; i < snapshot_.count; ++i) {
    PresenceRecord& person = snapshot_.people[i];
    if (!online) trackers_[i].invalidate(person);
    else trackers_[i].age(person, now, nowMs, age, intervalMs_ * 2);
  }
  portEXIT_CRITICAL(&mux_);
}

void PresenceManager::requestRefresh() {
  if (task_) xTaskNotifyGive(task_);
}

void PresenceManager::snapshot(PresenceSnapshot& destination) {
  portENTER_CRITICAL(&mux_);
  destination = snapshot_;
  portEXIT_CRITICAL(&mux_);
}

void PresenceManager::taskEntry(void* context) {
  static_cast<PresenceManager*>(context)->runTask();
}

void PresenceManager::runTask() {
  bool connected = false;
  bool requested = false;
  uint32_t previous = 0;
  for (;;) {
    const bool ready = !networkPaused() && WiFi.status() == WL_CONNECTED &&
                       provider::epoch();
    const uint32_t elapsed = millis() - previous;
    if (ready && (!connected || elapsed >= intervalMs_ ||
                  (requested && elapsed >= 2000))) {
      previous = millis();
      requested = false;
      poll();
    }
    connected = ready;
    if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(250))) requested = true;
  }
}

void PresenceManager::poll() {
  const uint32_t start = millis();
  const uint32_t age = config_->deviceFreshMinutes * 60UL;
  bool anySuccess = false;
  // Rotate the starting point so a slow or unreachable entity cannot starve
  // everyone later in the list. Never carry partial evidence across cycles.
  const uint8_t count = snapshot_.count;
  for (uint8_t pos = 0; pos < count; ++pos) {
    const uint8_t i = (first_ + pos) % count;
    const PersonConfig& setting = config_->people[i];
    provider::Evidence evidence;
    for (int d = setting.personEntity[0] ? -1 : 0; d < setting.deviceEntityCount; ++d) {
      const char* id = d < 0 ? setting.personEntity : setting.deviceEntities[d];
      provider::Signal signal;
      if (millis() - start >= intervalMs_ || networkPaused() ||
          WiFi.status() != WL_CONNECTED || !fetchEntity(id, signal)) {
        evidence.missing = true;
        continue;
      }
      const uint32_t now = provider::epoch();
      evidence.add(signal, now, age);
      anySuccess = true;
      portENTER_CRITICAL(&mux_);
      snapshot_.lastUpdateMs = millis();
      snapshot_.lastSuccessEpoch = now;
      snapshot_.serviceOnline = true;
      portEXIT_CRITICAL(&mux_);
    }
    const uint32_t now = provider::epoch();
    if (networkPaused() || WiFi.status() != WL_CONNECTED)
      evidence = provider::Evidence{};
    portENTER_CRITICAL(&mux_);
    trackers_[i].apply(snapshot_.people[i], evidence, now, millis(),
                       config_->awayGraceMinutes * 60000UL, age, intervalMs_ * 2);
    portEXIT_CRITICAL(&mux_);
  }
  first_ = (first_ + 1) % count;
  if (!anySuccess) {
    portENTER_CRITICAL(&mux_);
    snapshot_.serviceOnline = false;
    portEXIT_CRITICAL(&mux_);
  }
}

bool PresenceManager::fetchEntity(const char* entityId, provider::Signal& signal) {
  provider::Endpoint target;
  char path[64];
  JsonDocument doc;
  return target.parse(config_->homeAssistantUrl) &&
         provider::entityPath(path, sizeof(path), entityId) &&
         provider::getJson(target, path, config_->homeAssistantToken, doc) &&
         provider::parseEntity(doc, entityId, signal);
}
