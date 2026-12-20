#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <time.h>

#include "app_config.h"
#include "time_service.h"

struct HolidaySnapshot {
  bool dateKnown = false;
  bool activeToday = false;
  bool experiencePending = false;
  char activeId[20] = {};
  char activeName[28] = {};
  char greeting[48] = {};
  char message[48] = {};
  char theme[16] = "neutral";
  char costume[16] = {};
  char palette[16] = {};
  char props[16] = {};
  char animation[16] = {};
  char activeKey[36] = {};
  char nextId[20] = {};
  char nextName[28] = "NO UPCOMING OCCASION";
  char nextTheme[16] = "neutral";
  char nextGreeting[48] = {};
  uint16_t daysUntilNext = 0;
  uint8_t hoursUntilNext = 0;
  uint8_t minutesUntilNext = 0;
  uint16_t nextYear = 0;
  uint8_t nextMonth = 0;
  uint8_t nextDay = 0;
};

class HolidayManager {
 public:
  bool begin(const AppConfig& config);
  void update(const ClockSnapshot& clock);
  void dismissActiveExperience();
  void snapshot(HolidaySnapshot& destination) const;
  uint8_t browseCount() const { return count_; }
  // Active events first, followed by each remaining event's next occurrence.
  // Only copies data: preview/replay can never change the real acknowledgement.
  bool browse(uint8_t index, HolidaySnapshot& destination) const;
  bool storageReady() const { return preferencesReady_; }

 private:
  struct Occurrence {
    int32_t start;  // Local YYYYMMDD, even when a duration crosses New Year.
    uint8_t source;
    uint8_t priority;
    bool active;
  };
  struct Acknowledgements {
    uint8_t version = 1;
    uint8_t cursor = 0;
    char keys[16][25] = {};  // YYYYMMDD: + up to 15 characters + NUL
  };
  void rebuild(int32_t today);
  void setCountdown(int32_t start, HolidaySnapshot& destination) const;
  bool precedes(const Occurrence& a, const Occurrence& b) const;
  bool acknowledged(const Occurrence& active) const;

  const AppConfig* config_ = nullptr;
  Occurrence items_[10 + kMaxCustomHolidays] = {};
  uint8_t count_ = 0;
  int32_t lastDayKey_ = 0;
  int32_t nextStart_ = 0;
  uint32_t now_ = 0;
  HolidaySnapshot snapshot_;
  Preferences preferences_;
  Acknowledgements acks_;
  bool preferencesReady_ = false;
};
