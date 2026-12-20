#pragma once

#include <Adafruit_ILI9341.h>

#include "time_service.h"

class ChristmasUI {
 public:
  explicit ChristmasUI(Adafruit_ILI9341& display) : display_(display) {}

  void begin();
  void update(const ClockSnapshot& clock);

 private:
  struct Snowflake {
    int16_t x = 0;
    int16_t y = 0;
    uint8_t speed = 1;
    uint8_t radius = 1;
  };

  void drawFrame(const ClockSnapshot& clock);
  void drawClock(const ClockSnapshot& clock);
  void drawCountdown(const ClockSnapshot& clock);
  void drawStatus(const ClockSnapshot& clock);
  void drawTree();
  void updateSnow(uint32_t nowMs);
  void resetFlake(Snowflake& flake);

  Adafruit_ILI9341& display_;
  Snowflake snow_[12];
  uint32_t lastSnowUpdateMs_ = 0;
  char previousTime_[6] = "";
  char previousDate_[22] = "";
  char previousStatus_[30] = "";
  uint16_t previousCountdown_ = 0xFFFF;
  bool previousTimeValid_ = false;
  bool previousChristmasDay_ = false;
  bool initialized_ = false;
};
