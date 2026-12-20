#pragma once

#include "holiday_manager.h"
#include "time_service.h"
#include "weather_manager.h"

struct EnvironmentSnapshot {
  WeatherSnapshot weather;
  char theme[16] = "neutral";
  uint8_t month = 0;
  bool night = false;
  bool holidayActive = false;
  bool previewingHoliday = false;
};

class EnvironmentManager {
 public:
  void update(const ClockSnapshot& clock, const HolidaySnapshot& holiday,
              const WeatherSnapshot& weather, bool previewHoliday);
  void snapshot(EnvironmentSnapshot& destination) const {
    destination = snapshot_;
  }

 private:
  EnvironmentSnapshot snapshot_;
};
