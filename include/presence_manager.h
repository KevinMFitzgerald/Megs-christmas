#pragma once

#include <Arduino.h>

#include "app_config.h"
#include "provider_logic.h"

struct PresenceSnapshot {
  PresenceRecord people[kMaxHouseholdMembers] = {};
  uint8_t count = 0;
  bool simulated = true;
  bool serviceOnline = false;
  uint32_t lastUpdateMs = 0;
  uint32_t lastSuccessEpoch = 0;
};

class PresenceManager {
 public:
  bool begin(const AppConfig& config);
  void update(uint32_t nowMs);
  void requestRefresh();
  void snapshot(PresenceSnapshot& destination);

 private:
  static void taskEntry(void* context);
  void runTask();
  bool fetchEntity(const char* entityId, provider::Signal& signal);
  void poll();

  const AppConfig* config_ = nullptr;
  PresenceSnapshot snapshot_;
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  TaskHandle_t task_ = nullptr;
  provider::Tracker trackers_[kMaxHouseholdMembers];
  uint32_t intervalMs_ = 20000;
  uint8_t first_ = 0;
};
