#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>

#include "hardware_config.h"

namespace {

SPIClass displaySpi(HSPI);
Adafruit_ILI9341 display(&displaySpi, cyd::kTftDc, cyd::kTftCs, cyd::kTftReset);
XPT2046_Touchscreen touch(cyd::kTouchCs, cyd::kTouchIrq);

constexpr uint16_t kBackground = 0x084D;  // Deep blue-green.
constexpr uint16_t kPanel = 0x10A2;
constexpr uint16_t kMint = 0x6F5A;
constexpr uint16_t kGold = 0xFEA0;
constexpr uint16_t kMuted = 0xA514;

bool wasTouched = false;
uint32_t touchCount = 0;
uint32_t lastSerialReport = 0;
int16_t lastX = -1;
int16_t lastY = -1;
int16_t lastPressure = 0;

void drawStaticScreen() {
  display.fillScreen(kBackground);

  display.setTextWrap(false);
  display.setTextColor(ILI9341_WHITE);
  display.setTextSize(2);
  display.setCursor(14, 12);
  display.print("CYD  /  HARDWARE CHECK");

  display.setTextColor(kMint);
  display.setTextSize(1);
  display.setCursor(15, 38);
  display.print("ILI9341 DISPLAY  +  XPT2046 TOUCH");

  display.drawFastHLine(14, 55, 292, kGold);

  // Large color blocks make panel colors and orientation easy to inspect.
  constexpr uint16_t colors[] = {
      ILI9341_RED, ILI9341_GREEN, ILI9341_BLUE, ILI9341_WHITE,
      ILI9341_YELLOW, ILI9341_CYAN, ILI9341_MAGENTA};
  constexpr int blockWidth = 40;
  constexpr int gap = 3;
  for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); ++i) {
    display.fillRoundRect(14 + static_cast<int>(i) * (blockWidth + gap), 69,
                          blockWidth, 28, 4, colors[i]);
  }

  display.setTextColor(ILI9341_WHITE);
  display.setTextSize(1);
  display.setCursor(14, 112);
  display.print("Touch anywhere. Raw coordinates appear below.");

  display.drawRoundRect(14, 133, 292, 72, 8, kGold);
  display.fillRoundRect(16, 135, 288, 68, 7, kPanel);
  display.setTextColor(kGold);
  display.setCursor(28, 147);
  display.print("TOUCH INPUT");
  display.setTextColor(ILI9341_WHITE);
  display.setCursor(28, 168);
  display.print("Waiting for a screen press...");

  display.setTextColor(kMuted);
  display.setCursor(14, 220);
  display.print("Serial diagnostics: 115200 baud");
}

void showTouch(const TS_Point& point) {
  lastX = point.x;
  lastY = point.y;
  lastPressure = point.z;

  display.fillRect(22, 161, 276, 33, kPanel);
  display.setTextColor(ILI9341_WHITE);
  display.setTextSize(1);
  display.setCursor(28, 168);
  display.printf("DETECTED  #%lu   X:%d  Y:%d  Z:%d",
                 static_cast<unsigned long>(touchCount), lastX, lastY,
                 lastPressure);

  const uint32_t now = millis();
  if (now - lastSerialReport >= 80) {
    Serial.printf("touch #%lu: x=%d y=%d pressure=%d\n",
                  static_cast<unsigned long>(touchCount), lastX, lastY,
                  lastPressure);
    lastSerialReport = now;
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println();
  Serial.println("MegChristmas CYD hardware test starting");
  Serial.println("Expected profile: ESP32-2432S028R / ILI9341 / XPT2046");

  pinMode(cyd::kBacklight, OUTPUT);
  digitalWrite(cyd::kBacklight, HIGH);

  displaySpi.begin(cyd::kTftSck, cyd::kTftMiso, cyd::kTftMosi, cyd::kTftCs);
  display.begin(27000000);
  display.setRotation(cyd::kLandscapeRotation);
  drawStaticScreen();
  Serial.printf("Display initialized: %d x %d (landscape)\n",
                display.width(), display.height());

  // The packaged XPT2046 library uses global SPI. Configure its VSPI pins first;
  // its begin() call invokes SPI.begin() again, which is a no-op on an active
  // bus in the ESP32 Arduino core, preserving this custom pin map.
  SPI.begin(cyd::kTouchSck, cyd::kTouchMiso, cyd::kTouchMosi, cyd::kTouchCs);
  touch.begin();
  touch.setRotation(cyd::kLandscapeRotation);
  Serial.println("Touch controller initialized; press the display to check it.");
}

void loop() {
  const TS_Point point = touch.getPoint();
  const bool isTouched = point.z >= 300;

  if (isTouched) {
    if (!wasTouched) {
      ++touchCount;
    }
    showTouch(point);
  } else if (wasTouched) {
    display.fillRect(22, 161, 276, 33, kPanel);
    display.setTextColor(kMint);
    display.setTextSize(1);
    display.setCursor(28, 168);
    display.printf("RELEASED  LAST X:%d  Y:%d  Z:%d", lastX, lastY,
                   lastPressure);
  }

  wasTouched = isTouched;
  delay(12);
}
