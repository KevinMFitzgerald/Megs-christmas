#pragma once

#include <stdint.h>

enum class PresenceState : uint8_t { Unknown, Home, Away, Unavailable };

struct PresenceRecord {
  char id[16] = {};
  char name[24] = {};
  char avatar[12] = {};
  char lastChanged[28] = {};
  PresenceState state = PresenceState::Unknown;
  PresenceState lastConfirmed = PresenceState::Unknown;
  bool stale = true;
  bool hasData = false;
  uint32_t lastSeenEpoch = 0;
  uint32_t lastArrivalEpoch = 0;
  uint32_t lastConfirmedEpoch = 0;
};

enum class WeatherKind : uint8_t {
  Unknown, Clear, Cloudy, Rain, Storm, Snow, Fog
};

struct WeatherSnapshot {
  WeatherKind kind = WeatherKind::Unknown;
  int8_t temperatureC = 0;
  bool available = false;
  bool live = false;
  bool daytime = true;
  uint32_t lastUpdateMs = 0;
  uint32_t lastSuccessEpoch = 0;
  uint32_t observationEpoch = 0;
};
