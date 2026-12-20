#include "christmas_ui.h"

#include <Arduino.h>

#include <stdio.h>
#include <string.h>

namespace {

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return static_cast<uint16_t>(((red & 0xF8) << 8) | ((green & 0xFC) << 3) |
                               (blue >> 3));
}

constexpr uint16_t kBackground = rgb565(6, 33, 27);
constexpr uint16_t kPanel = rgb565(11, 48, 39);
constexpr uint16_t kPanelInner = rgb565(8, 41, 33);
constexpr uint16_t kForest = rgb565(13, 94, 58);
constexpr uint16_t kForestLight = rgb565(24, 126, 76);
constexpr uint16_t kGold = rgb565(236, 194, 104);
constexpr uint16_t kGoldLight = rgb565(255, 226, 151);
constexpr uint16_t kCream = rgb565(255, 246, 222);
constexpr uint16_t kRed = rgb565(190, 48, 58);
constexpr uint16_t kRedDark = rgb565(132, 32, 45);
constexpr uint16_t kTrunk = rgb565(119, 77, 47);
constexpr uint16_t kMuted = rgb565(169, 193, 179);

constexpr uint32_t kSnowIntervalMs = 42;

}  // namespace

void ChristmasUI::begin() {
  randomSeed(micros());
  for (Snowflake& flake : snow_) {
    resetFlake(flake);
  }

  ClockSnapshot emptyClock;
  drawFrame(emptyClock);
  initialized_ = true;
}

void ChristmasUI::update(const ClockSnapshot& clock) {
  if (!initialized_) {
    begin();
  }

  const bool timeValidityChanged = previousTimeValid_ != clock.timeValid;
  if (strcmp(previousTime_, clock.timeText) != 0 ||
      strcmp(previousDate_, clock.dateText) != 0 ||
      timeValidityChanged) {
    drawClock(clock);
    strlcpy(previousTime_, clock.timeText, sizeof(previousTime_));
    strlcpy(previousDate_, clock.dateText, sizeof(previousDate_));
  }

  if (previousCountdown_ != clock.daysUntilChristmas ||
      timeValidityChanged ||
      previousChristmasDay_ != clock.christmasDay) {
    drawCountdown(clock);
    previousCountdown_ = clock.daysUntilChristmas;
    previousChristmasDay_ = clock.christmasDay;
  }

  if (strcmp(previousStatus_, clock.statusText) != 0) {
    drawStatus(clock);
    strlcpy(previousStatus_, clock.statusText, sizeof(previousStatus_));
  }

  previousTimeValid_ = clock.timeValid;
  updateSnow(millis());
}

void ChristmasUI::drawFrame(const ClockSnapshot& clock) {
  display_.fillScreen(kBackground);
  display_.drawRoundRect(5, 4, 310, 232, 10, kGold);
  display_.drawFastHLine(14, 34, 292, rgb565(49, 91, 67));

  display_.setTextWrap(false);
  display_.setTextColor(kCream);
  display_.setTextSize(2);
  display_.setCursor(14, 11);
  display_.print("MERRY CHRISTMAS, MEG");

  display_.setTextColor(kGold);
  display_.setTextSize(1);
  display_.setCursor(279, 17);
  display_.print("2026");

  display_.fillRoundRect(14, 42, 166, 62, 8, kPanel);
  display_.drawRoundRect(14, 42, 166, 62, 8, rgb565(55, 102, 74));
  display_.setTextColor(kGold);
  display_.setTextSize(1);
  display_.setCursor(23, 48);
  display_.print("LOCAL TIME");

  display_.fillRoundRect(14, 113, 166, 70, 8, kPanel);
  display_.drawRoundRect(14, 113, 166, 70, 8, kGold);
  display_.setTextColor(kGold);
  display_.setTextSize(1);
  display_.setCursor(23, 120);
  display_.print("CHRISTMAS COUNTDOWN");

  drawTree();

  display_.drawFastHLine(14, 194, 292, rgb565(49, 91, 67));
  display_.setTextColor(kCream);
  display_.setTextSize(1);
  display_.setCursor(14, 202);
  display_.print("COZY EVENINGS. BRIGHT LIGHTS. CHRISTMAS MAGIC.");

  previousTime_[0] = '\0';
  previousDate_[0] = '\0';
  previousStatus_[0] = '\0';
  previousCountdown_ = 0xFFFF;
  drawClock(clock);
  drawCountdown(clock);
  drawStatus(clock);
  strlcpy(previousTime_, clock.timeText, sizeof(previousTime_));
  strlcpy(previousDate_, clock.dateText, sizeof(previousDate_));
  strlcpy(previousStatus_, clock.statusText, sizeof(previousStatus_));
  previousCountdown_ = clock.daysUntilChristmas;
  previousTimeValid_ = clock.timeValid;
  previousChristmasDay_ = clock.christmasDay;
}

void ChristmasUI::drawClock(const ClockSnapshot& clock) {
  display_.fillRoundRect(18, 54, 158, 46, 6, kPanelInner);
  display_.setTextColor(clock.timeValid ? kCream : kMuted);
  display_.setTextSize(4);
  display_.setCursor(22, 58);
  display_.print(clock.timeText);

  display_.setTextColor(clock.timeValid ? kMuted : kGold);
  display_.setTextSize(1);
  display_.setCursor(23, 91);
  display_.print(clock.dateText);
}

void ChristmasUI::drawCountdown(const ClockSnapshot& clock) {
  display_.fillRoundRect(18, 128, 158, 48, 6, kPanelInner);
  display_.setTextColor(clock.timeValid ? kGoldLight : kMuted);
  display_.setTextSize(3);
  display_.setCursor(24, 138);

  if (!clock.timeValid) {
    display_.print("--");
    display_.setTextColor(kMuted);
    display_.setTextSize(1);
    display_.setCursor(76, 148);
    display_.print("DAYS TO GO");
    display_.setCursor(24, 165);
    display_.print("SYNC TIME TO COUNT DOWN");
    return;
  }

  if (clock.christmasDay) {
    display_.setTextSize(2);
    display_.setCursor(24, 142);
    display_.print("TODAY!");
    display_.setTextColor(kCream);
    display_.setTextSize(1);
    display_.setCursor(24, 165);
    display_.print("MERRY CHRISTMAS, MEG");
    return;
  }

  char days[5];
  snprintf(days, sizeof(days), "%u", clock.daysUntilChristmas);
  display_.print(days);
  display_.setTextColor(kMuted);
  display_.setTextSize(1);
  display_.setCursor(78, 148);
  display_.print(clock.daysUntilChristmas == 1 ? "DAY TO GO" : "DAYS TO GO");
  display_.setTextColor(kCream);
  display_.setCursor(24, 165);
  display_.print("UNTIL 25 DECEMBER");
}

void ChristmasUI::drawStatus(const ClockSnapshot& clock) {
  display_.fillRect(14, 216, 292, 12, kBackground);
  display_.fillCircle(19, 222, 3,
                      clock.timeValid ? rgb565(105, 212, 139) : kGold);
  display_.setTextColor(kMuted);
  display_.setTextSize(1);
  display_.setCursor(28, 219);
  display_.print(clock.statusText);
}

void ChristmasUI::drawTree() {
  constexpr int centerX = 255;

  // The star uses five fine rays so it stays crisp at the panel's resolution.
  display_.drawLine(centerX, 37, centerX, 51, kGoldLight);
  display_.drawLine(centerX - 7, 42, centerX + 7, 47, kGoldLight);
  display_.drawLine(centerX + 7, 42, centerX - 7, 47, kGoldLight);
  display_.fillCircle(centerX, 44, 3, kGoldLight);

  display_.fillTriangle(centerX, 50, centerX - 21, 91, centerX + 21, 91,
                        kForestLight);
  display_.fillTriangle(centerX, 69, centerX - 31, 124, centerX + 31, 124,
                        kForest);
  display_.fillTriangle(centerX, 91, centerX - 40, 160, centerX + 40, 160,
                        kForestLight);

  display_.drawLine(centerX - 28, 116, centerX, 125, rgb565(38, 139, 84));
  display_.drawLine(centerX + 28, 116, centerX, 125, rgb565(38, 139, 84));
  display_.drawLine(centerX - 36, 149, centerX, 158, rgb565(38, 139, 84));
  display_.drawLine(centerX + 36, 149, centerX, 158, rgb565(38, 139, 84));

  display_.fillRect(centerX - 8, 156, 16, 24, kTrunk);

  display_.fillCircle(centerX - 12, 91, 4, kRed);
  display_.fillCircle(centerX + 9, 104, 4, kGoldLight);
  display_.fillCircle(centerX - 18, 122, 4, kGold);
  display_.fillCircle(centerX + 18, 132, 4, kRed);
  display_.fillCircle(centerX - 5, 145, 4, kGoldLight);

  // Two small wrapped presents anchor the tree without crowding the countdown.
  display_.fillRoundRect(centerX - 43, 171, 27, 16, 2, kRedDark);
  display_.fillRect(centerX - 32, 171, 4, 16, kGold);
  display_.fillRect(centerX - 43, 177, 27, 3, kGold);
  display_.drawLine(centerX - 31, 171, centerX - 36, 166, kGoldLight);
  display_.drawLine(centerX - 29, 171, centerX - 24, 166, kGoldLight);

  display_.fillRoundRect(centerX + 13, 174, 28, 13, 2, kGold);
  display_.fillRect(centerX + 25, 174, 4, 13, kRedDark);
  display_.fillRect(centerX + 13, 179, 28, 3, kRedDark);
  display_.drawLine(centerX + 27, 174, centerX + 22, 169, kCream);
  display_.drawLine(centerX + 29, 174, centerX + 34, 169, kCream);
}

void ChristmasUI::resetFlake(Snowflake& flake) {
  const int lane = random(0, 3);
  if (lane == 0) {
    flake.x = random(9, 12);
  } else if (lane == 1) {
    flake.x = random(187, 204);
  } else {
    flake.x = random(304, 309);
  }

  flake.y = random(37, 190);
  flake.speed = static_cast<uint8_t>(random(1, 3));
  flake.radius = static_cast<uint8_t>(random(1, 3));
}

void ChristmasUI::updateSnow(uint32_t nowMs) {
  if (nowMs - lastSnowUpdateMs_ < kSnowIntervalMs) {
    return;
  }
  lastSnowUpdateMs_ = nowMs;

  for (Snowflake& flake : snow_) {
    display_.fillCircle(flake.x, flake.y, flake.radius, kBackground);
    flake.y += flake.speed;
    if (flake.y > 190) {
      resetFlake(flake);
    }
    display_.fillCircle(flake.x, flake.y, flake.radius,
                        flake.radius == 1 ? kCream : kGoldLight);
  }
}
