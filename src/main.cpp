#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>

#include "app_config.h"
#include "companion_ui.h"
#include "environment_manager.h"
#include "hardware_config.h"
#include "holiday_manager.h"
#include "pet_manager.h"
#include "presence_manager.h"
#include "time_service.h"
#include "weather_manager.h"

namespace {

SPIClass displaySpi(HSPI);
Adafruit_ILI9341 display(&displaySpi, cyd::kTftDc, cyd::kTftCs, cyd::kTftReset);
XPT2046_Touchscreen touch(cyd::kTouchCs, cyd::kTouchIrq);
ConfigManager configManager;
CompanionUI companionUI(display);
EnvironmentManager environmentManager;
TimeService timeService;
PresenceManager presenceManager;
PetManager petManager;
HolidayManager holidayManager;
WeatherManager weatherManager;

bool wasTouched = false;

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println();
  Serial.println("MegChristmas companion starting");

  pinMode(cyd::kBacklight, OUTPUT);
  digitalWrite(cyd::kBacklight, HIGH);

  displaySpi.begin(cyd::kTftSck, cyd::kTftMiso, cyd::kTftMosi, cyd::kTftCs);
  display.begin(27000000);
  display.setRotation(cyd::kLandscapeRotation);
  Serial.printf("Display ready: %d x %d\n", display.width(), display.height());

  SPI.begin(cyd::kTouchSck, cyd::kTouchMiso, cyd::kTouchMosi, cyd::kTouchCs);
  touch.begin();
  touch.setRotation(cyd::kLandscapeRotation);
  Serial.println("Touchscreen ready");

  const bool configLoaded = configManager.begin();
  const AppConfig& config = configManager.settings();
  Serial.printf("Settings: %s (%u household members)\n",
                configLoaded ? "loaded" : "defaults",
                static_cast<unsigned>(config.peopleCount));

  timeService.begin(config.timezone);
  presenceManager.begin(config);
  petManager.begin(config);
  holidayManager.begin(config);
  weatherManager.begin(config);
  companionUI.begin(config);
}

void loop() {
  timeService.update();
  const ClockSnapshot clock = timeService.snapshot();
  presenceManager.update(millis());
  petManager.update(clock.timeValid, clock.epoch, clock.localDayKey,
                    clock.localHour);
  holidayManager.update(clock);
  weatherManager.update(millis());

  PresenceSnapshot presence;
  PetSnapshot pet;
  HolidaySnapshot holiday;
  WeatherSnapshot weather;
  presenceManager.snapshot(presence);
  petManager.snapshot(pet);
  holidayManager.snapshot(holiday);
  weatherManager.snapshot(weather);
  environmentManager.update(clock, holiday, weather,
                            companionUI.selectedTab() == AppTab::Holidays);
  EnvironmentSnapshot environment;
  environmentManager.snapshot(environment);
  companionUI.update(clock, presence, pet, holiday, weather, environment);

  const TS_Point point = touch.getPoint();
  const bool isTouched = point.z >= 300;
  if (isTouched && !wasTouched) {
    const UICommand command = companionUI.handleTouch(point.x, point.y);
    if (command.dismissHoliday) {
      holidayManager.dismissActiveExperience();
    }
    if (command.refreshPresence) {
      presenceManager.requestRefresh();
    }
    if (command.refreshWeather) {
      weatherManager.requestRefresh();
    }
    if (command.petActionRequested) {
      petManager.act(command.petAction, clock.epoch, clock.localDayKey);
    }
  }
  wasTouched = isTouched;
  delay(10);
}
