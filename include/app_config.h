#ifndef MEGS_CHRISTMAS_APP_CONFIG_H
#define MEGS_CHRISTMAS_APP_CONFIG_H

#include <stddef.h>
#include <stdint.h>
#include <Arduino.h>

constexpr uint8_t kMaxHouseholdMembers = 12;
constexpr uint8_t kMaxDevicesPerPerson = 4;
constexpr uint8_t kMaxCustomHolidays = 12;

enum class PresenceMode : uint8_t {
  Simulated = 0,
  HomeAssistant = 1,
  Off = 2,
};

struct PersonConfig {
  char id[16] = {};
  char name[24] = {};
  char avatar[12] = {};
  char personEntity[48] = {};
  char deviceEntities[kMaxDevicesPerPerson][48] = {};
  uint8_t deviceEntityCount = 0;
  bool demoHome = false;
};

struct CustomHolidayConfig {
  char id[16] = {};
  char name[24] = {};
  char greeting[48] = {};
  uint8_t month = 1;
  uint8_t day = 1;
  uint8_t priority = 40;
  char theme[16] = "custom";
  char costume[16] = {};
  char palette[16] = {};
  char props[16] = {};
  char animation[16] = {};
  char message[48] = {};
  uint8_t duration = 1;
  uint8_t rule = 0;
  bool overrideBuiltin = false;
  bool enabled = true;
};

struct NetworkConfig {
  char ssid[33] = {};
  char password[65] = {};
};

struct AppConfig {
  NetworkConfig networks[3] = {};
  uint8_t networkCount = 0;
  char otaPassword[65] = {};
  bool reducedMotion = false;
  bool ntp = true;
  char timezone[32] = "Europe/Dublin";
  char greeting[48] = "Merry Christmas, Meg";
  char personalMessage[48] = "Made with love.";
  char petName[20] = "Morrow";
  PresenceMode presenceMode = PresenceMode::Off;
  char homeAssistantUrl[96] = "";
  char homeAssistantToken[512] = "";
  uint16_t presencePollSeconds = 20;
  uint16_t awayGraceMinutes = 5;
  uint16_t deviceFreshMinutes = 15;
  PersonConfig people[kMaxHouseholdMembers] = {};
  uint8_t peopleCount = 0;
  CustomHolidayConfig customHolidays[kMaxCustomHolidays] = {};
  uint8_t customHolidayCount = 0;
  bool weatherEnabled = true;
  char weatherHost[64] = "api.open-meteo.com";
  float weatherLatitude = 53.2707f;
  float weatherLongitude = -9.0568f;
  bool loadedFromFile = false;
};

class ConfigManager {
 public:
  bool begin();
  bool save(const char* json, size_t length);
  const AppConfig& settings() const { return settings_; }

 private:
 void loadDefaults();
 bool loadFile();
 AppConfig settings_;
};

constexpr size_t kMaxSettingsBytes = 5500;
bool parseSettings(const char* json, size_t length, AppConfig& out);

#endif
