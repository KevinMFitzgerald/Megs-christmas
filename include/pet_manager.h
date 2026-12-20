#pragma once

#include <Arduino.h>
#include <Preferences.h>

#include "app_config.h"

enum class PetAction : uint8_t {
  Feed = 0,
  Play = 1,
  Care = 2,
  Attention = 3,
};

enum class PetMood : uint8_t {
  Curious = 0,
  Happy = 1,
  Hungry = 2,
  Bored = 3,
  Tired = 4,
  Grumpy = 5,
  Lonely = 6,
};

struct PetSnapshot {
  uint8_t hunger = 72;
  uint8_t happiness = 70;
  uint8_t energy = 80;
  uint8_t cleanliness = 76;
  uint8_t dailyCareMask = 0;
  uint16_t careStreak = 0;
  uint32_t lastFedEpoch = 0;
  uint32_t lastPlayedEpoch = 0;
  uint32_t lastCaredEpoch = 0;
  int32_t currentDayKey = 0;
  int32_t lastCareDayKey = 0;
  PetMood mood = PetMood::Curious;
  bool caredForToday = false;
  bool carePending = false;
};

class PetManager {
 public:
  bool begin(const AppConfig& config);
  void update(bool timeValid, uint32_t epoch, int32_t localDayKey,
              uint8_t localHour);
  void act(PetAction action, uint32_t epoch, int32_t localDayKey);
  void snapshot(PetSnapshot& destination) const;
  bool storageReady() const { return preferencesReady_; }

 private:
  // Keep the 36-byte predecessor's layout for upgrades from the slot already
  // on the board. The v1 reserved byte becomes a pending action mask in v2.
  struct LegacyPet {
    uint16_t version = 2;
    uint8_t hunger = 72;
    uint8_t happiness = 70;
    uint8_t energy = 80;
    uint8_t cleanliness = 76;
    uint8_t dailyCareMask = 0;
    uint8_t pendingMask = 0;
    uint16_t careStreak = 0;
    uint32_t lastFedEpoch = 0;
    uint32_t lastPlayedEpoch = 0;
    uint32_t lastCaredEpoch = 0;
    uint32_t lastDecayEpoch = 0;
    int32_t currentDayKey = 0;
    int32_t lastCareDayKey = 0;
  };
  struct CareDay {
    int32_t key = 0;
    uint16_t streak = 0;
    uint8_t mask = 0;
  };
  static constexpr uint8_t kHistory = 12;
  struct StoredPet : LegacyPet {
    CareDay credits[kHistory] = {};
    uint8_t cursor = 0;
  };

  void selectDay(int32_t key);
  void credit(uint8_t actions, uint32_t epoch);
  void save();
  void updateMood(uint8_t localHour);
  bool isPreviousDay(int32_t previousDayKey, int32_t currentDayKey) const;

  Preferences preferences_;
  StoredPet state_;
  PetMood mood_ = PetMood::Curious;
  bool preferencesReady_ = false;
  bool timeValid_ = false;
  uint8_t localHour_ = 12;
};
