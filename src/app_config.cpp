#include <Arduino.h>
#include "app_config.h"

#include <ArduinoJson.h>
#include <LittleFS.h>

#include <string.h>

namespace {

template <size_t N>
void copyString(char (&destination)[N], const char* source) {
  if (source == nullptr) {
    destination[0] = '\0';
    return;
  }
  strlcpy(destination, source, N);
}

void loadPerson(const JsonObjectConst& source, PersonConfig& destination) {
  copyString(destination.id, source["id"] | "");
  copyString(destination.name, source["name"] | "Household member");
  copyString(destination.avatar, source["avatar"] | "moth");
  copyString(destination.personEntity, source["person_entity"] | "");
  destination.demoHome = source["demo_home"] | false;

  JsonArrayConst devices = source["device_entities"].as<JsonArrayConst>();
  for (JsonVariantConst device : devices) {
    if (destination.deviceEntityCount >= kMaxDevicesPerPerson) {
      break;
    }
    copyString(destination.deviceEntities[destination.deviceEntityCount],
               device.as<const char*>());
    if (destination.deviceEntities[destination.deviceEntityCount][0] != '\0') {
      ++destination.deviceEntityCount;
    }
  }
}

}  // namespace

void ConfigManager::loadDefaults() {
  settings_ = AppConfig{};
  settings_.peopleCount = 2;

  copyString(settings_.people[0].id, "meg");
  copyString(settings_.people[0].name, "Meg");
  copyString(settings_.people[0].avatar, "moth");
  settings_.people[0].demoHome = true;

  copyString(settings_.people[1].id, "guest");
  copyString(settings_.people[1].name, "Guest");
  copyString(settings_.people[1].avatar, "ghost");
  settings_.people[1].demoHome = false;
}

bool ConfigManager::loadFile() {
  File file = LittleFS.open("/settings.json", "r");
  if (!file) {
    return false;
  }

  JsonDocument document;
  const DeserializationError error = deserializeJson(document, file);
  file.close();
  if (error) {
    return false;
  }

  copyString(settings_.timezone, document["timezone"] | "Europe/Dublin");
  copyString(settings_.greeting,
             document["greeting"] | "Merry Christmas, Meg");
  copyString(settings_.personalMessage,
             document["personal_message"] | "Made with love.");
  copyString(settings_.petName,
             document["pet"]["name"] | "Morrow");

  JsonObjectConst presence = document["presence"].as<JsonObjectConst>();
  const char* mode = presence["mode"] | "demo";
  settings_.presenceMode = strcmp(mode, "homeassistant") == 0
                               ? PresenceMode::HomeAssistant
                               : PresenceMode::Simulated;
  copyString(settings_.homeAssistantUrl,
             presence["base_url"] | "http://homeassistant.local:8123");
  copyString(settings_.homeAssistantToken, presence["token"] | "");
  settings_.presencePollSeconds =
      constrain(presence["poll_seconds"] | 20, 15, 30);
  settings_.awayGraceMinutes = constrain(presence["away_grace_minutes"] | 5,
                                         1, 60);

  settings_.peopleCount = 0;
  JsonArrayConst people = presence["members"].as<JsonArrayConst>();
  for (JsonObjectConst person : people) {
    if (settings_.peopleCount >= kMaxHouseholdMembers) {
      break;
    }
    loadPerson(person, settings_.people[settings_.peopleCount]);
    ++settings_.peopleCount;
  }
  if (settings_.peopleCount == 0) {
    loadDefaults();
  }

  settings_.customHolidayCount = 0;
  JsonArrayConst holidays = document["custom_holidays"].as<JsonArrayConst>();
  for (JsonObjectConst holiday : holidays) {
    if (settings_.customHolidayCount >= kMaxCustomHolidays) {
      break;
    }
    CustomHolidayConfig& destination =
        settings_.customHolidays[settings_.customHolidayCount];
    copyString(destination.id, holiday["id"] | "custom");
    copyString(destination.name, holiday["name"] | "Special day");
    copyString(destination.greeting, holiday["greeting"] | "Today is special");
    copyString(destination.theme, holiday["theme"] | "custom");
    destination.month = constrain(holiday["month"] | 1, 1, 12);
    destination.day = constrain(holiday["day"] | 1, 1, 31);
    destination.priority = constrain(holiday["priority"] | 40, 1, 99);
    destination.enabled = holiday["enabled"] | true;
    ++settings_.customHolidayCount;
  }

  JsonObjectConst weather = document["weather"].as<JsonObjectConst>();
  settings_.weatherEnabled = weather["enabled"] | false;
  settings_.weatherLatitude = weather["latitude"] | 53.35f;
  settings_.weatherLongitude = weather["longitude"] | -6.26f;
  settings_.loadedFromFile = true;
  return true;
}

bool ConfigManager::begin() {
  loadDefaults();
  if (!LittleFS.begin(false)) {
    return false;
  }
  return loadFile();
}
