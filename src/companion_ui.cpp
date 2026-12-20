#include "companion_ui.h"

#include <Arduino.h>
#include <math.h>

#include <stdio.h>
#include <string.h>

#include "hardware_config.h"

namespace {

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
  return static_cast<uint16_t>(((red & 0xF8) << 8) | ((green & 0xFC) << 3) |
                               (blue >> 3));
}

constexpr uint16_t kInk = rgb565(13, 16, 29);
constexpr uint16_t kCream = rgb565(255, 247, 226);
constexpr uint16_t kMuted = rgb565(189, 201, 202);
constexpr uint16_t kGold = rgb565(245, 196, 104);
constexpr uint16_t kGreen = rgb565(113, 220, 160);
constexpr uint16_t kAway = rgb565(164, 174, 183);
constexpr uint16_t kUnknown = rgb565(255, 202, 107);
constexpr uint16_t kPetBody = rgb565(38, 29, 55);
constexpr uint16_t kPetLight = rgb565(116, 95, 137);
constexpr uint16_t kEye = rgb565(146, 242, 228);
constexpr uint16_t kButton = rgb565(36, 44, 58);

uint16_t mixColor(uint16_t a, uint16_t b, uint8_t amount) {
  const uint8_t ar = static_cast<uint8_t>((a >> 11) & 0x1F) * 255 / 31;
  const uint8_t ag = static_cast<uint8_t>((a >> 5) & 0x3F) * 255 / 63;
  const uint8_t ab = static_cast<uint8_t>(a & 0x1F) * 255 / 31;
  const uint8_t br = static_cast<uint8_t>((b >> 11) & 0x1F) * 255 / 31;
  const uint8_t bg = static_cast<uint8_t>((b >> 5) & 0x3F) * 255 / 63;
  const uint8_t bb = static_cast<uint8_t>(b & 0x1F) * 255 / 31;
  const uint8_t r = ar + (static_cast<int>(br) - ar) * amount / 255;
  const uint8_t g = ag + (static_cast<int>(bg) - ag) * amount / 255;
  const uint8_t bValue = ab + (static_cast<int>(bb) - ab) * amount / 255;
  return rgb565(r, g, bValue);
}

bool themeIs(const char* theme, const char* value) {
  return theme != nullptr && strcmp(theme, value) == 0;
}

uint16_t costumeColor(const char* theme) {
  if (themeIs(theme, "christmas")) return rgb565(197, 50, 67);
  if (themeIs(theme, "halloween")) return rgb565(239, 112, 55);
  if (themeIs(theme, "easter")) return rgb565(166, 131, 224);
  if (themeIs(theme, "valentines")) return rgb565(215, 83, 133);
  if (themeIs(theme, "newyear")) return rgb565(232, 191, 83);
  return rgb565(86, 124, 141);
}

const char* weatherLabel(WeatherKind kind) {
  switch (kind) {
    case WeatherKind::Clear: return "SUN";
    case WeatherKind::Cloudy: return "CLOUD";
    case WeatherKind::Rain: return "RAIN";
    case WeatherKind::Storm: return "STORM";
    case WeatherKind::Snow: return "SNOW";
    case WeatherKind::Fog: return "FOG";
    default: return "LOCAL";
  }
}

uint16_t stateColor(PresenceState state) {
  switch (state) {
    case PresenceState::Home: return kGreen;
    case PresenceState::Away: return kAway;
    case PresenceState::Unavailable: return rgb565(214, 118, 120);
    default: return kUnknown;
  }
}

template <typename T>
void addToHash(uint32_t& hash, const T& value) {
  const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&value);
  for (size_t i = 0; i < sizeof(value); ++i) {
    hash = (hash ^ bytes[i]) * 16777619UL;
  }
}

void addTextToHash(uint32_t& hash, const char* text) {
  while (*text) {
    hash = (hash ^ static_cast<uint8_t>(*text++)) * 16777619UL;
  }
  hash = (hash ^ 0xFF) * 16777619UL;
}

uint32_t sceneKey(const ClockSnapshot& clock,
                  const PresenceSnapshot& presence, const PetSnapshot& pet,
                  const HolidaySnapshot& holiday,
                  const WeatherSnapshot& weather,
                  const EnvironmentSnapshot& environment, AppTab selectedTab,
                  bool showHousehold, int16_t peoplePage) {
  uint32_t hash = 2166136261UL;
  addToHash(hash, selectedTab);
  addToHash(hash, showHousehold);
  addToHash(hash, peoplePage);

  addToHash(hash, clock.timeValid);
  addToHash(hash, clock.wifiConnected);
  addToHash(hash, clock.localHour);
  addTextToHash(hash, clock.dateText);
  addTextToHash(hash, clock.statusText);

  addToHash(hash, presence.count);
  addToHash(hash, presence.simulated);
  addToHash(hash, presence.serviceOnline);
  for (uint8_t i = 0; i < presence.count; ++i) {
    const PresenceRecord& person = presence.people[i];
    addTextToHash(hash, person.name);
    addTextToHash(hash, person.lastChanged);
    addToHash(hash, person.state);
    addToHash(hash, person.stale);
    addToHash(hash, person.hasData);
  }

  addToHash(hash, pet.hunger);
  addToHash(hash, pet.happiness);
  addToHash(hash, pet.energy);
  addToHash(hash, pet.cleanliness);
  addToHash(hash, pet.mood);
  addToHash(hash, pet.caredForToday);

  addToHash(hash, holiday.activeToday);
  addToHash(hash, holiday.experiencePending);
  addTextToHash(hash, holiday.activeName);
  addTextToHash(hash, holiday.greeting);
  addTextToHash(hash, holiday.theme);
  addTextToHash(hash, holiday.nextName);
  addTextToHash(hash, holiday.nextTheme);
  addTextToHash(hash, holiday.nextGreeting);
  addToHash(hash, holiday.daysUntilNext);

  addToHash(hash, weather.kind);
  addToHash(hash, weather.temperatureC);
  addToHash(hash, weather.available);
  addToHash(hash, weather.live);
  addToHash(hash, weather.daytime);

  addTextToHash(hash, environment.theme);
  addToHash(hash, environment.month);
  addToHash(hash, environment.night);
  return hash;
}

void drawCloud(Adafruit_ILI9341& display, int16_t x, int16_t y,
               uint16_t color) {
  display.fillCircle(x, y + 7, 9, color);
  display.fillCircle(x + 11, y + 2, 12, color);
  display.fillCircle(x + 24, y + 7, 9, color);
  display.fillRoundRect(x - 1, y + 6, 27, 11, 5, color);
}

void drawTinyTree(Adafruit_ILI9341& display, int16_t x, int16_t y,
                  uint16_t green, uint16_t light, uint16_t trunk) {
  display.fillTriangle(x, y, x - 12, y + 24, x + 12, y + 24, green);
  display.fillTriangle(x, y + 11, x - 16, y + 36, x + 16, y + 36, light);
  display.fillRect(x - 3, y + 34, 6, 8, trunk);
  display.fillCircle(x - 5, y + 18, 2, kGold);
  display.fillCircle(x + 6, y + 28, 2, rgb565(214, 83, 93));
}

}  // namespace

void CompanionUI::begin(const AppConfig& config) {
  config_ = config;
  randomSeed(micros());
  for (Snowflake& flake : snow_) {
    resetSnowflake(flake);
  }
  initialized_ = true;
  hasDrawnScene_ = false;
}

void CompanionUI::update(const ClockSnapshot& clock,
                         const PresenceSnapshot& presence,
                         const PetSnapshot& pet,
                         const HolidaySnapshot& holiday,
                         const WeatherSnapshot& weather,
                         const EnvironmentSnapshot& environment) {
  if (!initialized_) {
    begin(config_);
  }
  holidayExperiencePending_ = holiday.experiencePending;
  const uint32_t key = sceneKey(clock, presence, pet, holiday, weather,
                                environment, selectedTab_, showHousehold_,
                                peoplePage_);
  if (!hasDrawnScene_ || key != lastSceneKey_) {
    drawScene(clock, presence, pet, holiday, weather, environment);
    lastSceneKey_ = key;
    hasDrawnScene_ = true;
  }
  const char* timeText = clock.timeValid ? clock.timeText : "--:--";
  if (clock.timeValid != lastClockValid_ ||
      strcmp(timeText, lastClockText_) != 0) {
    drawClock(clock);
  }
}

UICommand CompanionUI::handleTouch(uint16_t rawX, uint16_t rawY) {
  UICommand command;
  const int16_t x = mapTouchAxis(rawX, cyd::kTouchRawXMin,
                                 cyd::kTouchRawXMax, 319,
                                 cyd::kTouchInvertX);
  const int16_t y = mapTouchAxis(rawY, cyd::kTouchRawYMin,
                                 cyd::kTouchRawYMax, 239,
                                 cyd::kTouchInvertY);

  if (holidayExperiencePending_) {
    if (x >= 92 && x <= 228 && y >= 168 && y <= 202) {
      command.dismissHoliday = true;
    }
    return command;
  }
  if (y >= 207) {
    if (x < 106) {
      selectedTab_ = AppTab::Home;
    } else if (x < 213) {
      selectedTab_ = AppTab::Pet;
    } else {
      selectedTab_ = AppTab::Holidays;
    }
    return command;
  }

  if (y <= 27 && x >= 240) {
    command.refreshWeather = true;
  }
  if (selectedTab_ == AppTab::Home) {
    if (y >= 170 && y < 204) {
      showHousehold_ = !showHousehold_;
    } else if (showHousehold_ && y >= 163 && y < 170 && x < 166) {
      if (x < 78 && peoplePage_ > 0) {
        --peoplePage_;
      } else if (x >= 78) {
        ++peoplePage_;
      }
    }
    if (!showHousehold_ && y > 45 && y < 166) {
      command.petActionRequested = true;
      command.petAction = PetAction::Attention;
    }
  } else if (selectedTab_ == AppTab::Pet) {
    if (y >= 175 && y < 207) {
      command.petActionRequested = true;
      if (x < 107) {
        command.petAction = PetAction::Feed;
      } else if (x < 213) {
        command.petAction = PetAction::Play;
      } else {
        command.petAction = PetAction::Care;
      }
    } else if (y > 65 && y < 169 && x > 102 && x < 218) {
      command.petActionRequested = true;
      command.petAction = PetAction::Attention;
    }
  } else if (selectedTab_ == AppTab::Holidays && y > 45 && y < 166) {
    command.petActionRequested = true;
    command.petAction = PetAction::Attention;
  }
  return command;
}

void CompanionUI::drawScene(const ClockSnapshot& clock,
                            const PresenceSnapshot& presence,
                            const PetSnapshot& pet,
                            const HolidaySnapshot& holiday,
                            const WeatherSnapshot& weather,
                            const EnvironmentSnapshot& environment) {
  drawEnvironment(environment, millis());
  drawHeader(clock, weather, holiday);

  if (selectedTab_ == AppTab::Home) {
    drawHome(clock, presence, pet, holiday, weather);
  } else if (selectedTab_ == AppTab::Pet) {
    drawPetTab(pet, holiday, weather, clock);
  } else {
    drawHolidayTab(holiday, pet, weather);
  }

  drawNavigation();
  if (holiday.experiencePending) {
    drawHolidayExperience(holiday, pet, weather);
  }
}

void CompanionUI::drawClock(const ClockSnapshot& clock) {
  const char* text = clock.timeValid ? clock.timeText : "--:--";
  display_.fillRoundRect(244, 2, 73, 28, 5, kInk);
  display_.setTextColor(kGold);
  display_.setTextSize(2);
  display_.setCursor(251, 5);
  display_.print(text);
  lastClockValid_ = clock.timeValid;
  strlcpy(lastClockText_, text, sizeof(lastClockText_));
}

void CompanionUI::drawEnvironment(const EnvironmentSnapshot& environment,
                                  uint32_t nowMs) {
  const bool night = environment.night;
  const char* theme = environment.theme;
  const WeatherSnapshot& weather = environment.weather;

  uint16_t skyTop = night ? rgb565(17, 25, 45) : rgb565(66, 144, 176);
  uint16_t skyBottom = night ? rgb565(46, 44, 69) : rgb565(166, 198, 187);
  uint16_t hill = night ? rgb565(25, 50, 52) : rgb565(62, 120, 87);
  uint16_t ground = night ? rgb565(21, 43, 41) : rgb565(87, 136, 91);

  // Seasonal base colours remain visible underneath the current weather and
  // holiday layers. The exact weather scene can override them below.
  if (environment.month == 12 || environment.month <= 2) {
    skyTop = night ? rgb565(20, 33, 54) : rgb565(96, 153, 182);
    skyBottom = night ? rgb565(54, 68, 87) : rgb565(184, 201, 202);
    hill = rgb565(64, 90, 90);
    ground = rgb565(75, 99, 91);
  } else if (environment.month >= 3 && environment.month <= 5) {
    hill = rgb565(91, 147, 91);
    ground = rgb565(124, 166, 94);
  } else if (environment.month >= 9 && environment.month <= 11) {
    skyTop = night ? rgb565(28, 29, 48) : rgb565(111, 130, 151);
    skyBottom = night ? rgb565(58, 50, 64) : rgb565(188, 157, 125);
    hill = rgb565(106, 91, 71);
    ground = rgb565(91, 83, 59);
  }

  if (themeIs(theme, "christmas")) {
    skyTop = night ? rgb565(6, 27, 31) : rgb565(44, 113, 102);
    skyBottom = night ? rgb565(29, 67, 63) : rgb565(141, 183, 162);
    hill = rgb565(25, 83, 64);
    ground = weather.kind == WeatherKind::Snow ? rgb565(198, 219, 218)
                                                : rgb565(38, 102, 70);
  } else if (themeIs(theme, "halloween")) {
    skyTop = night ? rgb565(21, 12, 37) : rgb565(73, 63, 83);
    skyBottom = night ? rgb565(66, 34, 65) : rgb565(144, 112, 104);
    hill = rgb565(49, 39, 62);
    ground = rgb565(38, 48, 47);
  } else if (themeIs(theme, "easter")) {
    skyTop = night ? rgb565(29, 45, 70) : rgb565(102, 175, 206);
    skyBottom = night ? rgb565(48, 65, 81) : rgb565(194, 214, 178);
    hill = rgb565(88, 147, 91);
    ground = rgb565(122, 166, 94);
  } else if (themeIs(theme, "valentines")) {
    skyTop = night ? rgb565(37, 19, 42) : rgb565(192, 117, 139);
    skyBottom = night ? rgb565(77, 42, 63) : rgb565(229, 174, 160);
    hill = rgb565(105, 61, 83);
    ground = rgb565(83, 83, 76);
  } else if (themeIs(theme, "newyear")) {
    skyTop = rgb565(14, 21, 48);
    skyBottom = rgb565(50, 53, 87);
    hill = rgb565(35, 57, 61);
    ground = rgb565(31, 47, 49);
  }

  if (themeIs(theme, "neutral") &&
      (environment.month == 12 || environment.month <= 2)) {
    drawTinyTree(display_, 42, 116, rgb565(34, 91, 73),
                 rgb565(56, 117, 91), rgb565(114, 75, 49));
    drawTinyTree(display_, 293, 119, rgb565(34, 91, 73),
                 rgb565(56, 117, 91), rgb565(114, 75, 49));
    display_.fillCircle(33, 119, 3, rgb565(213, 227, 229));
    display_.fillCircle(293, 122, 3, rgb565(213, 227, 229));
  }

  if (weather.available) {
    if (weather.kind == WeatherKind::Cloudy) {
      skyTop = mixColor(skyTop, rgb565(93, 112, 121), 85);
      skyBottom = mixColor(skyBottom, rgb565(119, 134, 135), 110);
    } else if (weather.kind == WeatherKind::Rain) {
      skyTop = mixColor(skyTop, rgb565(39, 57, 74), 140);
      skyBottom = mixColor(skyBottom, rgb565(77, 91, 103), 130);
    } else if (weather.kind == WeatherKind::Storm) {
      skyTop = rgb565(24, 31, 48);
      skyBottom = rgb565(57, 65, 79);
    } else if (weather.kind == WeatherKind::Snow) {
      skyTop = mixColor(skyTop, rgb565(125, 163, 183), 100);
      skyBottom = mixColor(skyBottom, rgb565(205, 222, 224), 135);
    } else if (weather.kind == WeatherKind::Fog) {
      skyTop = mixColor(skyTop, rgb565(159, 173, 172), 130);
      skyBottom = mixColor(skyBottom, rgb565(198, 207, 195), 155);
    }
  }

  for (int16_t y = 0; y < 145; y += 16) {
    const uint8_t mix = static_cast<uint8_t>(y * 255 / 145);
    display_.fillRect(0, y, 320, 16, mixColor(skyTop, skyBottom, mix));
  }

  if (night) {
    const int16_t moonX = themeIs(theme, "halloween") ? 267 : 272;
    const uint16_t moonColor = themeIs(theme, "halloween")
                                  ? rgb565(233, 201, 136)
                                  : rgb565(233, 233, 214);
    display_.fillCircle(moonX, 46, 15, moonColor);
    display_.fillCircle(moonX + 6, 41, 13, skyTop);
    for (uint8_t star = 0; star < 9; ++star) {
      const int16_t sx = static_cast<int16_t>((star * 43 + 17) % 304 + 8);
      const int16_t sy = static_cast<int16_t>((star * 23 + 16) % 80 + 17);
      display_.fillCircle(sx, sy, star % 3 == 0 ? 2 : 1, kCream);
    }
  } else if (!weather.available || weather.kind == WeatherKind::Clear) {
    display_.fillCircle(264, 44, 16, rgb565(255, 222, 126));
    display_.drawCircle(264, 44, 21, rgb565(255, 222, 126));
  }

  const uint16_t cloudColor = weather.kind == WeatherKind::Storm
                                  ? rgb565(62, 70, 83)
                                  : rgb565(163, 183, 184);
  if (weather.kind == WeatherKind::Cloudy || weather.kind == WeatherKind::Rain ||
      weather.kind == WeatherKind::Storm || weather.kind == WeatherKind::Fog) {
    const int16_t drift = static_cast<int16_t>((nowMs / 90) % 46);
    drawCloud(display_, static_cast<int16_t>(28 + drift), 48, cloudColor);
    drawCloud(display_, static_cast<int16_t>(165 - drift / 2), 33,
              mixColor(cloudColor, skyBottom, 55));
  }

  display_.fillCircle(35, 162, 46, hill);
  display_.fillCircle(192, 165, 55, mixColor(hill, ground, 70));
  display_.fillCircle(316, 160, 49, hill);
  display_.fillRect(0, 159, 320, 48, ground);

  if (themeIs(theme, "christmas")) {
    drawTinyTree(display_, 47, 108, rgb565(18, 104, 67),
                 rgb565(30, 125, 75), rgb565(114, 75, 49));
    drawTinyTree(display_, 286, 111, rgb565(18, 104, 67),
                 rgb565(30, 125, 75), rgb565(114, 75, 49));
    display_.drawFastHLine(7, 91, 306, rgb565(104, 72, 81));
    for (uint8_t light = 0; light < 8; ++light) {
      const int16_t x = 14 + light * 41;
      const int16_t y = 92 + ((light % 2) * 3);
      const uint16_t color = light % 3 == 0 ? kGold
                             : light % 3 == 1 ? rgb565(215, 72, 83)
                                              : rgb565(104, 209, 157);
      display_.fillCircle(x, y, 3, color);
    }
  } else if (themeIs(theme, "halloween")) {
    // Bare trees and a distant haunted roof make the theme readable even at
    // 320 x 240; weather effects are drawn over this layer afterwards.
    display_.drawLine(49, 151, 54, 105, rgb565(53, 43, 56));
    display_.drawLine(54, 119, 37, 102, rgb565(53, 43, 56));
    display_.drawLine(54, 124, 72, 107, rgb565(53, 43, 56));
    display_.fillRect(273, 125, 37, 34, rgb565(43, 34, 55));
    display_.fillTriangle(268, 125, 291, 103, 315, 125, rgb565(34, 27, 46));
    display_.fillRect(284, 140, 8, 19, rgb565(196, 120, 71));
    display_.fillCircle(288, 117, 2, rgb565(244, 191, 83));
    display_.fillCircle(298, 117, 2, rgb565(244, 191, 83));
  } else if (themeIs(theme, "easter")) {
    for (uint8_t flower = 0; flower < 9; ++flower) {
      const int16_t x = 12 + flower * 37;
      const int16_t y = 184 + (flower % 2) * 7;
      const uint16_t petal = flower % 2 ? rgb565(255, 231, 179)
                                        : rgb565(234, 176, 205);
      display_.drawFastVLine(x, y - 10, 10, rgb565(53, 114, 76));
      display_.fillCircle(x, y - 11, 3, petal);
      display_.fillCircle(x - 3, y - 8, 3, petal);
      display_.fillCircle(x + 3, y - 8, 3, petal);
      display_.fillCircle(x, y - 8, 2, kGold);
    }
  } else if (themeIs(theme, "valentines")) {
    for (uint8_t heart = 0; heart < 4; ++heart) {
      const int16_t x = 26 + heart * 82;
      const int16_t y = static_cast<int16_t>(105 + (heart % 2) * 17);
      display_.fillCircle(x, y, 4, rgb565(223, 104, 136));
      display_.fillCircle(x + 7, y, 4, rgb565(223, 104, 136));
      display_.fillTriangle(x - 4, y + 1, x + 11, y + 1, x + 3, y + 11,
                            rgb565(223, 104, 136));
    }
  }

  if (weather.kind == WeatherKind::Rain || weather.kind == WeatherKind::Storm) {
    for (uint8_t drop = 0; drop < 20; ++drop) {
      const int16_t x = static_cast<int16_t>((drop * 47 + nowMs / 29) % 320);
      const int16_t y = static_cast<int16_t>((drop * 31 + nowMs / 18) % 150);
      display_.drawLine(x, y, x - 2, y + 6, rgb565(155, 194, 215));
    }
    display_.fillEllipse(72, 190, 18, 4, rgb565(111, 150, 161));
    display_.fillEllipse(280, 193, 13, 3, rgb565(111, 150, 161));
  } else if (weather.kind == WeatherKind::Snow ||
             themeIs(theme, "christmas")) {
    for (Snowflake& flake : snow_) {
      flake.y += flake.speed;
      if (flake.y > 156) resetSnowflake(flake);
      display_.fillCircle(flake.x, flake.y, flake.radius, kCream);
    }
  }

  if (weather.kind == WeatherKind::Fog) {
    const uint16_t mist = rgb565(186, 197, 194);
    display_.fillRoundRect(-6, 132, 192, 12, 6, mist);
    display_.fillRoundRect(133, 147, 198, 10, 5, mixColor(mist, ground, 35));
  }
  if (weather.kind == WeatherKind::Storm && (nowMs % 8300) < 105) {
    display_.fillTriangle(206, 47, 216, 47, 200, 88, rgb565(250, 231, 164));
    display_.fillTriangle(200, 84, 212, 84, 220, 113, rgb565(250, 231, 164));
  }
}

void CompanionUI::drawHeader(const ClockSnapshot& clock,
                             const WeatherSnapshot& weather,
                             const HolidaySnapshot& holiday) {
  display_.setTextWrap(false);
  display_.setTextColor(kCream);
  display_.setTextSize(1);
  display_.setCursor(9, 7);
  display_.print(config_.greeting[0] == '\0' ? "MEG'S WORLD" : "MEG'S WORLD");
  display_.setTextColor(kMuted);
  display_.setCursor(9, 19);
  if (clock.timeValid) {
    display_.print(clock.dateText);
  } else if (strncmp(clock.statusText, "ADD WIFI SETTINGS", 17) == 0) {
    display_.print("ADD WIFI SETTINGS");
  } else if (clock.wifiConnected) {
    display_.print("WIFI OK - SYNCING TIME");
  } else {
    display_.print("WIFI OFFLINE / RETRYING");
  }

  display_.setTextColor(weather.available ? kCream : kMuted);
  display_.setCursor(157, 8);
  if (weather.available) {
    display_.printf("%s %dC", weatherLabel(weather.kind),
                    static_cast<int>(weather.temperatureC));
    if (!weather.live) display_.print("*");
  } else {
    display_.print("WEATHER --");
  }
  drawClock(clock);

  if (holiday.activeToday) {
    display_.setTextColor(kCream);
    display_.setTextSize(1);
    display_.setCursor(9, 31);
    display_.print(holiday.activeName);
  }
}

void CompanionUI::drawNavigation() {
  display_.fillRect(0, 207, 320, 33, rgb565(17, 21, 34));
  display_.drawFastHLine(0, 207, 320, rgb565(111, 110, 125));
  const char* labels[] = {"HOME", "PET", "HOLIDAYS"};
  for (uint8_t index = 0; index < 3; ++index) {
    const int16_t x = index * 106;
    const bool active = static_cast<uint8_t>(selectedTab_) == index;
    if (active) {
      display_.fillRoundRect(x + 8, 211, index == 2 ? 90 : 90, 24, 8,
                             rgb565(62, 75, 74));
      display_.drawRoundRect(x + 8, 211, 90, 24, 8, kGold);
    }
    display_.setTextColor(active ? kGold : kMuted);
    display_.setTextSize(1);
    display_.setCursor(x + (index == 2 ? 29 : 35), 220);
    display_.print(labels[index]);
  }
}

void CompanionUI::drawHome(const ClockSnapshot& clock,
                           const PresenceSnapshot& presence,
                           const PetSnapshot& pet,
                           const HolidaySnapshot& holiday,
                           const WeatherSnapshot& weather) {
  (void)weather;
  const bool sleeping = clock.timeValid &&
                        (clock.localHour < 6 || clock.localHour >= 21);
  const uint16_t status = presence.simulated ? kUnknown
                          : presence.serviceOnline ? kGreen
                                                   : rgb565(226, 138, 139);
  const char* costume = holiday.activeToday ? holiday.theme : "neutral";

  if (!showHousehold_) {
    drawPet(160, 49, 2, pet.mood, costume, weather.kind, sleeping);
    display_.fillRoundRect(21, 166, 278, 31, 10, rgb565(23, 35, 43));
    display_.drawRoundRect(21, 166, 278, 31, 10, rgb565(91, 117, 111));
    display_.fillCircle(34, 181, 4, status);
    display_.setTextColor(kCream);
    display_.setTextSize(1);
    display_.setCursor(45, 172);
    const uint8_t homeCount = [&presence]() {
      uint8_t total = 0;
      for (uint8_t i = 0; i < presence.count; ++i) {
        if (presence.people[i].state == PresenceState::Home) ++total;
      }
      return total;
    }();
    if (presence.simulated) {
      display_.print("HOUSEHOLD  /  DEMO DATA");
    } else if (!presence.serviceOnline) {
      display_.print("HOUSEHOLD  /  SOURCE UNAVAILABLE");
    } else {
      display_.printf("HOUSEHOLD  /  %u HOME", homeCount);
    }
    display_.setTextColor(kMuted);
    display_.setCursor(45, 184);
    display_.print(pet.caredForToday ? "Morrow has seen you today"
                                     : "Tap for people and presence details");
  } else {
    display_.setTextColor(kCream);
    display_.setTextSize(1);
    display_.setCursor(10, 36);
    display_.print("HOUSEHOLD");
    display_.setTextColor(status);
    display_.setCursor(92, 36);
    display_.print(presence.simulated ? "DEMO" :
                   presence.serviceOnline ? "LIVE" : "NO SIGNAL");

    if (presence.count == 0) {
      display_.fillRoundRect(10, 50, 155, 47, 7, rgb565(28, 39, 47));
      display_.setTextColor(kCream);
      display_.setCursor(19, 62);
      display_.print("NO PEOPLE CONFIGURED");
      display_.setTextColor(kMuted);
      display_.setCursor(19, 77);
      display_.print("EDIT SETTINGS.JSON");
    } else {
      const uint8_t maxPages = static_cast<uint8_t>((presence.count + 3) / 4);
      if (peoplePage_ >= maxPages) peoplePage_ = maxPages - 1;
      const uint8_t first = static_cast<uint8_t>(peoplePage_ * 4);
      for (uint8_t row = 0; row < 4; ++row) {
        const uint8_t index = first + row;
        if (index >= presence.count) break;
        drawMemberCard(row, presence.people[index]);
      }
    }
    if (presence.count > 4) {
      const uint8_t pages = static_cast<uint8_t>((presence.count + 3) / 4);
      display_.setTextColor(kCream);
      display_.setTextSize(1);
      display_.setCursor(10, 165);
      display_.print("<");
      display_.setCursor(72, 165);
      display_.printf("PAGE %d / %d", peoplePage_ + 1, pages);
      display_.setCursor(151, 165);
      display_.print(">");
    }
    drawPet(247, 68, 2, pet.mood, costume, weather.kind, sleeping);
    display_.fillRoundRect(174, 172, 134, 24, 8, rgb565(26, 34, 48));
    display_.setTextColor(kGold);
    display_.setCursor(183, 181);
    display_.print("TAP TO CLOSE HOUSE");
  }
}

void CompanionUI::drawPetTab(const PetSnapshot& pet,
                             const HolidaySnapshot& holiday,
                             const WeatherSnapshot& weather,
                             const ClockSnapshot& clock) {
  display_.setTextColor(kCream);
  display_.setTextSize(1);
  display_.setCursor(10, 35);
  display_.printf("%s  /  %s", config_.petName,
                  pet.caredForToday ? "CARE COMPLETE" : "DAILY CARE DUE");
  drawStat(11, 48, "HUNGER", pet.hunger, rgb565(223, 156, 80));
  drawStat(171, 48, "HAPPY", pet.happiness, rgb565(215, 114, 167));
  drawStat(11, 66, "ENERGY", pet.energy, rgb565(114, 181, 227));
  drawStat(171, 66, "CLEAN", pet.cleanliness, rgb565(126, 201, 155));

  const bool sleeping = clock.timeValid &&
                        (clock.localHour < 6 || clock.localHour >= 21);
  drawPet(160, 72, 2, pet.mood,
          holiday.activeToday ? holiday.theme : "neutral", weather.kind,
          sleeping);
  display_.fillRoundRect(8, 176, 98, 26, 7, kButton);
  display_.fillRoundRect(111, 176, 98, 26, 7, kButton);
  display_.fillRoundRect(214, 176, 98, 26, 7, kButton);
  display_.drawRoundRect(8, 176, 98, 26, 7, rgb565(139, 103, 91));
  display_.drawRoundRect(111, 176, 98, 26, 7, rgb565(104, 126, 144));
  display_.drawRoundRect(214, 176, 98, 26, 7, rgb565(121, 145, 119));
  display_.setTextColor(kCream);
  display_.setTextSize(1);
  display_.setCursor(43, 186);
  display_.print("FEED");
  display_.setCursor(145, 186);
  display_.print("PLAY");
  display_.setCursor(245, 186);
  display_.print("CARE");
}

void CompanionUI::drawHolidayTab(const HolidaySnapshot& holiday,
                                 const PetSnapshot& pet,
                                 const WeatherSnapshot& weather) {
  const bool isToday = holiday.activeToday;
  const char* title = isToday ? holiday.activeName : holiday.nextName;
  const char* theme = isToday ? holiday.theme : holiday.nextTheme;
  display_.setTextColor(kCream);
  display_.setTextSize(1);
  display_.setCursor(10, 37);
  display_.print(isToday ? "TODAY'S LITTLE WORLD" : "NEXT OCCASION");
  display_.setTextColor(costumeColor(theme));
  display_.setTextSize(2);
  display_.setCursor(10, 52);
  display_.print(title);

  if (!isToday) {
    display_.setTextColor(kGold);
    display_.setTextSize(3);
    display_.setCursor(12, 78);
    display_.printf("%u", holiday.daysUntilNext);
    display_.setTextSize(1);
    display_.setTextColor(kCream);
    display_.setCursor(53, 91);
    display_.print(holiday.daysUntilNext == 1 ? "DAY AWAY" : "DAYS AWAY");
  } else {
    display_.setTextColor(kGold);
    display_.setTextSize(2);
    display_.setCursor(10, 80);
    display_.print("IT'S HERE");
  }

  display_.fillRoundRect(10, 115, 150, 45, 8, rgb565(25, 35, 46));
  display_.setTextColor(kCream);
  display_.setTextSize(1);
  display_.setCursor(18, 124);
  const char* message = isToday ? holiday.greeting : holiday.nextGreeting;
  display_.print(message[0] == '\0' ? "A new little adventure awaits." : message);
  display_.setTextColor(kMuted);
  display_.setCursor(18, 143);
  display_.print("THE WORLD WILL CHANGE AT MIDNIGHT");

  const bool sleeping = false;
  drawPet(244, 70, 2, pet.mood, theme, weather.kind, sleeping);
  display_.setTextColor(kCream);
  display_.setCursor(10, 171);
  display_.print("Tap Morrow for a little attention.");
}

void CompanionUI::drawHolidayExperience(const HolidaySnapshot& holiday,
                                        const PetSnapshot& pet,
                                        const WeatherSnapshot& weather) {
  const uint16_t border = costumeColor(holiday.theme);
  display_.fillRoundRect(17, 35, 286, 165, 14, rgb565(19, 22, 36));
  display_.drawRoundRect(17, 35, 286, 165, 14, border);
  display_.setTextColor(kGold);
  display_.setTextSize(1);
  display_.setCursor(31, 46);
  display_.print("A NEW DAY IN MORROW'S WORLD");
  display_.setTextColor(kCream);
  display_.setTextSize(2);
  display_.setCursor(31, 61);
  display_.print(holiday.activeName);
  drawPet(160, 83, 1, pet.mood, holiday.theme, weather.kind, false);
  display_.setTextColor(kCream);
  display_.setTextSize(1);
  display_.setCursor(31, 144);
  display_.print(holiday.greeting);
  display_.fillRoundRect(93, 169, 134, 24, 9, border);
  display_.setTextColor(kInk);
  display_.setCursor(145, 178);
  display_.print("OK");
}

void CompanionUI::drawMemberCard(uint8_t index,
                                 const PresenceRecord& person) {
  const int16_t y = 49 + index * 28;
  display_.fillRoundRect(9, y, 158, 25, 6, rgb565(23, 35, 43));
  display_.drawRoundRect(9, y, 158, 25, 6, rgb565(76, 97, 98));
  display_.fillCircle(18, y + 9, 4, stateColor(person.state));
  display_.setTextColor(kCream);
  display_.setTextSize(1);
  display_.setCursor(27, y + 3);
  display_.print(person.name);
  const char* status = person.stale ? "STALE" :
                       person.state == PresenceState::Home ? "HOME" :
                       person.state == PresenceState::Away ? "AWAY" :
                       person.state == PresenceState::Unavailable ? "NO DATA" :
                                                                    "UNKNOWN";
  display_.setTextColor(stateColor(person.state));
  display_.setCursor(115, y + 3);
  display_.print(status);
  display_.setTextColor(kMuted);
  display_.setCursor(27, y + 14);
  if (person.lastChanged[0] != '\0' && !person.stale) {
    // Home Assistant sends an ISO timestamp. Show its HH:MM and label UTC so
    // we do not silently claim it is local time.
    const size_t length = strlen(person.lastChanged);
    if (length >= 16) {
      display_.printf("changed %c%c:%c%c UTC", person.lastChanged[11],
                      person.lastChanged[12], person.lastChanged[14],
                      person.lastChanged[15]);
    } else {
      display_.print(person.lastChanged);
    }
  } else {
    display_.print(person.hasData ? "DEMO / JUST NOW" : "WAITING FOR SOURCE");
  }
}

void CompanionUI::drawStat(int16_t x, int16_t y, const char* label,
                           uint8_t value, uint16_t color) {
  display_.setTextColor(kMuted);
  display_.setTextSize(1);
  display_.setCursor(x, y);
  display_.printf("%s %u", label, value);
  display_.fillRoundRect(x, y + 10, 137, 4, 2, rgb565(33, 40, 50));
  display_.fillRoundRect(x, y + 10, (137 * value) / 100, 4, 2, color);
}

void CompanionUI::drawPet(int16_t centerX, int16_t topY, uint8_t scale,
                          PetMood mood, const char* theme,
                          WeatherKind weather, bool sleeping) {
  const int16_t bob = sleeping ? 0 : static_cast<int16_t>((millis() / 430) % 2);
  const int16_t y = topY + bob;
  const int16_t s = scale;
  const uint16_t outfit = costumeColor(theme);
  const uint16_t outline = rgb565(26, 21, 40);
  const int16_t headY = y + 14 * s;

  // Shadow and little bat-like ears keep the character silhouette readable at
  // the display's native pixel size.
  display_.fillRoundRect(centerX - 20 * s, y + 54 * s, 40 * s, 7 * s, 4 * s,
                         rgb565(36, 49, 49));
  display_.fillTriangle(centerX - 12 * s, headY + 1 * s,
                        centerX - 19 * s, y - 3 * s,
                        centerX - 4 * s, y + 5 * s, kPetBody);
  display_.fillTriangle(centerX + 12 * s, headY + 1 * s,
                        centerX + 19 * s, y - 3 * s,
                        centerX + 4 * s, y + 5 * s, kPetBody);
  display_.fillRoundRect(centerX - 15 * s, headY - 5 * s, 30 * s, 25 * s,
                         11 * s, kPetBody);
  display_.drawRoundRect(centerX - 15 * s, headY - 5 * s, 30 * s, 25 * s,
                         11 * s, kPetLight);
  display_.fillRoundRect(centerX - 14 * s, y + 32 * s, 28 * s, 25 * s,
                         10 * s, kPetBody);
  display_.fillTriangle(centerX - 14 * s, y + 38 * s, centerX - 29 * s,
                        y + 31 * s, centerX - 19 * s, y + 48 * s,
                        kPetLight);
  display_.fillTriangle(centerX + 14 * s, y + 38 * s, centerX + 29 * s,
                        y + 31 * s, centerX + 19 * s, y + 48 * s,
                        kPetLight);

  if (sleeping) {
    display_.drawLine(centerX - 9 * s, headY + 6 * s, centerX - 3 * s,
                      headY + 6 * s, kEye);
    display_.drawLine(centerX + 3 * s, headY + 6 * s, centerX + 9 * s,
                      headY + 6 * s, kEye);
  } else {
    display_.fillCircle(centerX - 6 * s, headY + 6 * s, 3 * s, kEye);
    display_.fillCircle(centerX + 6 * s, headY + 6 * s, 3 * s, kEye);
    display_.fillCircle(centerX - 6 * s, headY + 6 * s, s, outline);
    display_.fillCircle(centerX + 6 * s, headY + 6 * s, s, outline);
  }
  display_.fillCircle(centerX, headY + 12 * s, s, rgb565(206, 154, 164));
  if (mood == PetMood::Happy) {
    display_.drawLine(centerX - 3 * s, headY + 15 * s, centerX,
                      headY + 17 * s, kCream);
    display_.drawLine(centerX, headY + 17 * s, centerX + 3 * s,
                      headY + 15 * s, kCream);
  } else if (mood == PetMood::Hungry || mood == PetMood::Grumpy) {
    display_.drawLine(centerX - 3 * s, headY + 17 * s, centerX,
                      headY + 15 * s, kCream);
    display_.drawLine(centerX, headY + 15 * s, centerX + 3 * s,
                      headY + 17 * s, kCream);
  } else {
    display_.drawFastHLine(centerX - 3 * s, headY + 16 * s, 7 * s, kCream);
  }

  // Outfit layer: a scarf/collar for ordinary days and an extra silhouette for
  // the current holiday. The face and body stay the same between costumes.
  display_.fillRoundRect(centerX - 13 * s, y + 34 * s, 26 * s, 5 * s,
                         2 * s, outfit);
  display_.fillRoundRect(centerX + 5 * s, y + 37 * s, 5 * s, 12 * s,
                         2 * s, outfit);
  if (themeIs(theme, "christmas")) {
    display_.fillCircle(centerX + 14 * s, y + 35 * s, 4 * s, kGold);
    display_.fillTriangle(centerX - 13 * s, y + 34 * s,
                          centerX - 18 * s, y + 25 * s,
                          centerX - 7 * s, y + 30 * s, rgb565(197, 50, 67));
  } else if (themeIs(theme, "halloween")) {
    display_.fillTriangle(centerX - 17 * s, y + 20 * s,
                          centerX + 17 * s, y + 20 * s,
                          centerX, y + 12 * s, outfit);
    display_.fillCircle(centerX - 6 * s, headY + 6 * s, 4 * s,
                        rgb565(245, 132, 52));
    display_.fillCircle(centerX + 6 * s, headY + 6 * s, 4 * s,
                        rgb565(245, 132, 52));
    display_.fillCircle(centerX - 6 * s, headY + 6 * s, s, outline);
    display_.fillCircle(centerX + 6 * s, headY + 6 * s, s, outline);
  } else if (themeIs(theme, "easter")) {
    display_.fillEllipse(centerX - 5 * s, y - 6 * s, 4 * s, 9 * s,
                         rgb565(242, 226, 211));
    display_.fillEllipse(centerX + 5 * s, y - 6 * s, 4 * s, 9 * s,
                         rgb565(242, 226, 211));
    display_.fillCircle(centerX, y + 1 * s, 3 * s, outfit);
  } else if (themeIs(theme, "valentines")) {
    display_.fillCircle(centerX + 18 * s, y + 28 * s, 4 * s, outfit);
    display_.fillCircle(centerX + 24 * s, y + 28 * s, 4 * s, outfit);
    display_.fillTriangle(centerX + 14 * s, y + 30 * s,
                          centerX + 28 * s, y + 30 * s,
                          centerX + 21 * s, y + 39 * s, outfit);
  } else if (themeIs(theme, "newyear")) {
    display_.drawLine(centerX - 13 * s, y + 29 * s, centerX + 13 * s,
                      y + 29 * s, kGold);
    display_.fillCircle(centerX, y + 27 * s, 3 * s, kGold);
  }

  if (weather == WeatherKind::Rain || weather == WeatherKind::Storm) {
    display_.drawLine(centerX + 17 * s, y + 34 * s, centerX + 27 * s,
                      y + 10 * s, rgb565(160, 197, 216));
    display_.fillTriangle(centerX + 16 * s, y + 14 * s,
                          centerX + 38 * s, y + 14 * s,
                          centerX + 27 * s, y + 2 * s,
                          rgb565(144, 179, 205));
  } else if (weather == WeatherKind::Snow && !themeIs(theme, "christmas")) {
    display_.fillRoundRect(centerX - 12 * s, y + 34 * s, 24 * s, 4 * s,
                           2 * s, rgb565(226, 238, 237));
  }
  if (sleeping) {
    display_.setTextColor(kCream);
    display_.setTextSize(scale);
    display_.setCursor(centerX + 13 * s, y - 7 * s);
    display_.print("Z");
  }
}

void CompanionUI::resetSnowflake(Snowflake& flake) {
  flake.x = random(5, 315);
  flake.y = random(5, 150);
  flake.speed = static_cast<uint8_t>(random(1, 3));
  flake.radius = static_cast<uint8_t>(random(1, 3));
}

int16_t CompanionUI::mapTouchAxis(uint16_t value, uint16_t minimum,
                                  uint16_t maximum, int16_t screenMaximum,
                                  bool invert) const {
  if (maximum <= minimum) return 0;
  const uint32_t bounded = constrain(value, minimum, maximum);
  int32_t mapped = static_cast<int32_t>(bounded - minimum) * screenMaximum /
                   (maximum - minimum);
  if (invert) mapped = screenMaximum - mapped;
  return static_cast<int16_t>(mapped);
}
