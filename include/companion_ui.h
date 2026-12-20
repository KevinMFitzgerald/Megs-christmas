#pragma once

#include <Adafruit_ILI9341.h>

#include "app_config.h"
#include "environment_manager.h"
#include "holiday_manager.h"
#include "pet_manager.h"
#include "presence_manager.h"
#include "time_service.h"
#include "weather_manager.h"

enum class AppTab : uint8_t { Home = 0, Pet = 1, Holidays = 2 };

struct UICommand {
  bool dismissHoliday = false;
  bool refreshPresence = false;
  bool refreshWeather = false;
  bool petActionRequested = false;
  PetAction petAction = PetAction::Attention;
};

class CompanionUI {
 public:
  explicit CompanionUI(Adafruit_ILI9341& display) : display_(display) {}

  void begin(const AppConfig& config);
  void update(const ClockSnapshot& clock, const PresenceSnapshot& presence,
              const PetSnapshot& pet, const HolidaySnapshot& holiday,
              const WeatherSnapshot& weather,
              const EnvironmentSnapshot& environment);
  UICommand handleTouch(uint16_t rawX, uint16_t rawY);
  AppTab selectedTab() const { return selectedTab_; }

 private:
  struct Snowflake {
    int16_t x = 0;
    int16_t y = 0;
    uint8_t speed = 1;
    uint8_t radius = 1;
  };

  void drawScene(const ClockSnapshot& clock, const PresenceSnapshot& presence,
                 const PetSnapshot& pet, const HolidaySnapshot& holiday,
                 const WeatherSnapshot& weather,
                 const EnvironmentSnapshot& environment);
  void drawEnvironment(const EnvironmentSnapshot& environment, uint32_t nowMs);
  void drawClock(const ClockSnapshot& clock);
  void drawPet(int16_t centerX, int16_t topY, uint8_t scale, PetMood mood,
               const char* theme, WeatherKind weather, bool sleeping);
  void drawHeader(const ClockSnapshot& clock, const WeatherSnapshot& weather,
                  const HolidaySnapshot& holiday);
  void drawNavigation();
  void drawHome(const ClockSnapshot& clock, const PresenceSnapshot& presence,
                const PetSnapshot& pet,
                const HolidaySnapshot& holiday, const WeatherSnapshot& weather);
  void drawPetTab(const PetSnapshot& pet, const HolidaySnapshot& holiday,
                  const WeatherSnapshot& weather, const ClockSnapshot& clock);
  void drawHolidayTab(const HolidaySnapshot& holiday, const PetSnapshot& pet,
                      const WeatherSnapshot& weather);
  void drawHolidayExperience(const HolidaySnapshot& holiday, const PetSnapshot& pet,
                             const WeatherSnapshot& weather);
  void drawMemberCard(uint8_t index, const PresenceRecord& person);
  void drawStat(int16_t x, int16_t y, const char* label, uint8_t value,
                uint16_t color);
  void resetSnowflake(Snowflake& flake);
  int16_t mapTouchAxis(uint16_t value, uint16_t minimum, uint16_t maximum,
                       int16_t screenMaximum, bool invert) const;

  Adafruit_ILI9341& display_;
  AppConfig config_;
  Snowflake snow_[12];
  AppTab selectedTab_ = AppTab::Home;
  uint32_t lastSceneKey_ = 0;
  uint32_t lastSnowSeedMs_ = 0;
  int16_t peoplePage_ = 0;
  char lastClockText_[6] = {};
  bool lastClockValid_ = false;
  bool hasDrawnScene_ = false;
  bool showHousehold_ = false;
  bool holidayExperiencePending_ = false;
  bool initialized_ = false;
};
