#include "pet_manager.h"

namespace {

constexpr uint8_t kFedToday = 1 << 0;
constexpr uint8_t kPlayedToday = 1 << 1;
constexpr uint8_t kGroomedToday = 1 << 2;
constexpr uint8_t kCare = kFedToday | kPlayedToday | kGroomedToday;
constexpr uint32_t kDecayStep = 3 * 3600;

uint8_t clampStat(int value) {
  return value < 0 ? 0 : (value > 100 ? 100 : value);
}

}  // namespace

bool PetManager::begin(const AppConfig&) {
  static_assert(sizeof(LegacyPet) == 36, "v1 NVS layout changed");
  timeValid_ = false;
  state_ = StoredPet{};
  preferencesReady_ = preferences_.begin("meg-pet", false);
  if (!preferencesReady_) return false;
  const size_t size = preferences_.getBytesLength("pet");
  if (size == sizeof(LegacyPet)) {
    LegacyPet legacy;
    if (preferences_.getBytes("pet", &legacy, size) != size ||
        legacy.version != 1) return preferencesReady_ = false;
    static_cast<LegacyPet&>(state_) = legacy;
    state_.version = 2;
    state_.dailyCareMask &= kCare;  // v1 also counted a casual tap
    state_.pendingMask = 0;
    if (state_.lastCareDayKey > 0 &&
        (state_.dailyCareMask || state_.currentDayKey != state_.lastCareDayKey)) {
      CareDay& old = state_.credits[state_.cursor++];
      old.key = state_.lastCareDayKey;
      old.mask = state_.dailyCareMask;
      old.streak = state_.careStreak;
    } else {
      state_.lastCareDayKey = 0;
      state_.careStreak = 0;
      if (!state_.currentDayKey) state_.pendingMask = state_.dailyCareMask;
      state_.dailyCareMask = 0;
    }
    save();
  } else if (size) {
    // Refuse to replace an unknown future schema during a firmware rollback.
    if (size != sizeof(state_) ||
        preferences_.getBytes("pet", &state_, size) != size ||
        state_.version != 2 || state_.cursor >= kHistory ||
        state_.hunger > 100 || state_.energy > 100 ||
        state_.happiness > 100 || state_.cleanliness > 100) {
      state_ = StoredPet{};
      preferencesReady_ = false;
    }
  }
  updateMood(12);
  return preferencesReady_;
}

void PetManager::selectDay(int32_t key) {
  state_.currentDayKey = key;
  state_.dailyCareMask = 0;
  state_.lastCareDayKey = 0;
  state_.careStreak = 0;
  // A corrected clock can revisit a credited date. Pick the latest credit
  // that isn't in the future; do not throw away those future entries.
  for (const CareDay& day : state_.credits) {
    if (day.key <= state_.lastCareDayKey || day.key > key) continue;
    state_.lastCareDayKey = day.key;
    state_.dailyCareMask = day.key == key ? day.mask : 0;
    state_.careStreak = day.key == key || isPreviousDay(day.key, key)
                            ? day.streak : 0;
  }
}

void PetManager::credit(uint8_t actions, uint32_t epoch) {
  CareDay* entry = nullptr;
  for (auto& day : state_.credits)
    if (day.key == state_.currentDayKey) entry = &day;
  if (!entry) {
    entry = &state_.credits[state_.cursor];
    state_.cursor = (state_.cursor + 1) % kHistory;
    entry->key = state_.currentDayKey;
    entry->mask = 0;
    entry->streak = state_.careStreak == UINT16_MAX
                        ? UINT16_MAX : state_.careStreak + 1;
  }
  entry->mask |= actions;
  state_.dailyCareMask = entry->mask;
  state_.lastCareDayKey = entry->key;
  state_.careStreak = entry->streak;
  if (actions & kFedToday) state_.lastFedEpoch = epoch;
  if (actions & kPlayedToday) state_.lastPlayedEpoch = epoch;
  if (actions & kGroomedToday) state_.lastCaredEpoch = epoch;
}

void PetManager::update(bool timeValid, uint32_t epoch, int32_t localDayKey,
                        uint8_t localHour) {
  timeValid_ = timeValid && epoch && localDayKey > 0;
  localHour_ = timeValid_ ? localHour : 12;
  if (!timeValid_) {
    updateMood(localHour_);
    return;
  }
  bool changed = false;
  if (state_.currentDayKey != localDayKey) {
    selectDay(localDayKey);
    changed = true;
  }
  if (!state_.lastDecayEpoch ||
      (state_.lastDecayEpoch > epoch && state_.lastDecayEpoch - epoch > 86400)) {
    // Re-anchor a badly mis-set manual clock without unsigned underflow.
    state_.lastDecayEpoch = epoch;
    changed = true;
  } else if (epoch > state_.lastDecayEpoch) {
    const uint32_t ticks = (epoch - state_.lastDecayEpoch) / kDecayStep;
    if (ticks) {
      const int elapsed = ticks > 24 ? 24 : ticks;
      state_.hunger = clampStat(state_.hunger - 3 * elapsed);
      state_.happiness = clampStat(state_.happiness - 2 * elapsed);
      state_.cleanliness = clampStat(state_.cleanliness - elapsed);
      state_.energy = clampStat(state_.energy + 3 * elapsed);
      state_.lastDecayEpoch += ticks * kDecayStep;
      changed = true;
    }
  }
  if (state_.pendingMask) {
    credit(state_.pendingMask, epoch);
    state_.pendingMask = 0;
    changed = true;  // Persist the credit and cleared pending bits atomically.
  }
  updateMood(localHour_);
  if (changed) save();
}

void PetManager::act(PetAction action, uint32_t epoch, int32_t localDayKey) {
  if (action == PetAction::Attention) return;  // visual reaction only
  update(epoch != 0, epoch, localDayKey, localHour_);
  uint8_t bit;
  switch (action) {
    case PetAction::Feed:
      bit = kFedToday;
      state_.hunger = clampStat(state_.hunger + 38);
      state_.happiness = clampStat(state_.happiness + 6);
      break;
    case PetAction::Play:
      bit = kPlayedToday;
      state_.happiness = clampStat(state_.happiness + 26);
      state_.energy = clampStat(state_.energy - 16);
      state_.hunger = clampStat(state_.hunger - 5);
      break;
    case PetAction::Care:
      bit = kGroomedToday;
      state_.cleanliness = clampStat(state_.cleanliness + 42);
      state_.happiness = clampStat(state_.happiness + 5);
      break;
    default: return;
  }
  const bool first = !((timeValid_ ? state_.dailyCareMask : state_.pendingMask) & bit);
  if (timeValid_) credit(bit, epoch);
  else state_.pendingMask |= bit;
  updateMood(localHour_);
  // First action of each kind is durable immediately. Repeat taps still
  // animate and change stats; fold them into the next scheduled save.
  if (first) save();
}

void PetManager::snapshot(PetSnapshot& destination) const {
  destination.hunger = state_.hunger;
  destination.happiness = state_.happiness;
  destination.energy = state_.energy;
  destination.cleanliness = state_.cleanliness;
  destination.dailyCareMask = timeValid_ ? state_.dailyCareMask : 0;
  destination.careStreak = state_.careStreak;
  destination.lastFedEpoch = state_.lastFedEpoch;
  destination.lastPlayedEpoch = state_.lastPlayedEpoch;
  destination.lastCaredEpoch = state_.lastCaredEpoch;
  destination.currentDayKey = timeValid_ ? state_.currentDayKey : 0;
  destination.lastCareDayKey = state_.lastCareDayKey;
  destination.mood = mood_;
  destination.caredForToday = destination.dailyCareMask != 0;
  destination.carePending = state_.pendingMask != 0;
}

void PetManager::save() {
  if (preferencesReady_ &&
      preferences_.putBytes("pet", &state_, sizeof(state_)) != sizeof(state_))
    preferencesReady_ = false;
}

void PetManager::updateMood(uint8_t localHour) {
  if (timeValid_ && !state_.dailyCareMask && state_.lastCareDayKey &&
      !state_.careStreak) {
    mood_ = PetMood::Lonely;
  } else if (state_.hunger < 22) {
    mood_ = PetMood::Hungry;
  } else if (state_.cleanliness < 20) {
    mood_ = PetMood::Grumpy;
  } else if (state_.energy < 16) {
    mood_ = PetMood::Tired;
  } else if (state_.happiness < 26) {
    mood_ = PetMood::Lonely;
  } else if (timeValid_ && !state_.dailyCareMask && localHour >= 10) {
    mood_ = PetMood::Bored;
  } else if (state_.happiness >= 76 || state_.pendingMask) {
    mood_ = PetMood::Happy;
  } else {
    mood_ = PetMood::Curious;
  }
}

bool PetManager::isPreviousDay(int32_t previous, int32_t current) const {
  // Civil arithmetic, not elapsed 24-hour periods: DST days can be 23/25 h.
  const int year = previous / 10000;
  const int month = previous / 100 % 100;
  const int day = previous % 100;
  if (month < 1 || month > 12 || day < 1) return false;
  constexpr uint8_t lengths[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  const bool leap = year % 4 == 0 && (year % 100 || year % 400 == 0);
  const int last = lengths[month - 1] + (leap && month == 2);
  if (day < last) return current == previous + 1;
  return current == (month == 12 ? (year + 1) * 10000 + 101
                                  : year * 10000 + (month + 1) * 100 + 1);
}
