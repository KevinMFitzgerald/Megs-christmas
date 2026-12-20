#pragma once

// Expected pin map for the common ESP32-2432S028R CYD with an ILI9341 TFT
// and XPT2046 resistive touch controller. Confirm the board marking and
// controller/revision before using this profile; CYD-style variants differ.

namespace cyd {

// TFT SPI (HSPI)
constexpr int kTftSck = 14;
constexpr int kTftMiso = 12;
constexpr int kTftMosi = 13;
constexpr int kTftCs = 15;
constexpr int kTftDc = 2;
constexpr int kTftReset = -1;  // TFT reset follows the ESP32 reset line.
constexpr int kBacklight = 21;

// XPT2046 touch SPI (VSPI remapped to the board's dedicated touch pins).
constexpr int kTouchSck = 25;
constexpr int kTouchMiso = 39;
constexpr int kTouchMosi = 32;
constexpr int kTouchCs = 33;
constexpr int kTouchIrq = 36;

constexpr uint8_t kLandscapeRotation = 1;

// Approximate raw XPT2046 endpoint calibration for the common CYD. If the
// first build's touch targets are offset, adjust these four values from the
// raw coordinates reported by the hardware test.
constexpr uint16_t kTouchRawXMin = 180;
constexpr uint16_t kTouchRawXMax = 3850;
constexpr uint16_t kTouchRawYMin = 180;
constexpr uint16_t kTouchRawYMax = 3850;
constexpr bool kTouchInvertX = false;
constexpr bool kTouchInvertY = false;

}  // namespace cyd
