#pragma once

#include <stdint.h>

struct ClockSnapshot {
  bool timeValid = false;
  bool wifiConnected = false;
  bool christmasDay = false;
  uint16_t daysUntilChristmas = 0;
  uint32_t epoch = 0;
  uint16_t localYear = 0;
  uint8_t localMonth = 0;
  uint8_t localDay = 0;
  uint8_t localHour = 0;
  uint8_t localMinute = 0;
  int32_t localDayKey = 0;
  char timeText[6] = "--:--";
  char dateText[22] = "DATE NEEDS SYNC";
  char statusText[30] = "ADD WIFI SETTINGS TO SYNC";
};

class TimeService {
 public:
  void begin(const char* timezone = "Europe/Dublin");
  void update();
  const ClockSnapshot& snapshot() const { return snapshot_; }

 private:
  ClockSnapshot snapshot_;
  uint32_t lastSampleMs_ = 0;
  uint32_t lastWifiStartMs_ = 0;
  bool wifiCredentialsConfigured_ = false;
  bool ntpConfigured_ = false;
};
