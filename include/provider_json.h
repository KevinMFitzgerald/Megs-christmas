#pragma once

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include "provider_logic.h"

namespace provider {

inline bool weatherPath(char* path, size_t capacity, double latitude,
                        double longitude) {
  if (!isfinite(latitude) || !isfinite(longitude) || latitude < -90 ||
      latitude > 90 || longitude < -180 || longitude > 180) return false;
  const int len = snprintf(path, capacity,
      "/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,weather_code,is_day&timeformat=unixtime",
      latitude, longitude);
  return len > 0 && static_cast<size_t>(len) < capacity;
}

inline bool entityPath(char* path, size_t capacity, const char* id) {
  if (!validEntity(id)) return false;
  const int len = snprintf(path, capacity, "/api/states/%s", id);
  return len > 0 && static_cast<size_t>(len) < capacity;
}

inline bool validToken(const char* token) {
  if (!*token) return false;
  for (const char* c = token; *c; ++c)
    if (*c <= ' ' || *c > '~') return false;
  return true;
}

// The client requests HTTP/1.0 identity encoding. Read at most 4 KiB of
// headers; never forward a bearer token in response to a redirect.
template <class Reader>
bool response(Reader& reader, JsonDocument& out, bool weather) {
  char prefix[13] = {};
  size_t used = 0;
  bool first = true;
  for (unsigned count = 0; count < 4096; ++count) {
    const int c = reader.read();
    if (c < 0) return false;
    if (c == '\r') continue;
    if (c != '\n') {
      if (used < 12) prefix[used] = static_cast<char>(c);
      if (first && used == 12 && c != ' ') return false;
      ++used;
      continue;
    }
    if (first) {
      if (strcmp(prefix, "HTTP/1.0 200") && strcmp(prefix, "HTTP/1.1 200"))
        return false;
      first = false;
    } else if (used == 0) {
      JsonDocument filter;
      if (weather) {
        filter["current"]["time"] = true;
        filter["current"]["temperature_2m"] = true;
        filter["current"]["weather_code"] = true;
        filter["current"]["is_day"] = true;
      } else {
        filter["entity_id"] = true;
        filter["state"] = true;
        filter["last_reported"] = true;
        filter["last_updated"] = true;
        filter["last_changed"] = true;
      }
      return !filter.overflowed() &&
             !deserializeJson(out, reader, DeserializationOption::Filter(filter),
                              DeserializationOption::NestingLimit(8));
    }
    used = 0;
  }
  return false;
}

inline bool parseEntity(const JsonDocument& doc, const char* id, Signal& signal) {
  if (strcmp(doc["entity_id"] | "", id) || !doc["state"].is<const char*>())
    return false;
  signal = Signal{};
  const char* state = doc["state"];
  if (!strcmp(state, "home")) signal.state = PresenceState::Home;
  if (!strcmp(state, "not_home")) signal.state = PresenceState::Away;
  const char* reported = doc["last_reported"].isNull() ?
      doc["last_updated"].as<const char*>() : doc["last_reported"].as<const char*>();
  signal.reported = isoEpoch(reported);
  signal.changed = isoEpoch(doc["last_changed"].as<const char*>());
  return true;  // A responding service need not have usable tracker evidence.
}

inline bool parseWeather(const JsonDocument& doc, uint32_t now,
                         WeatherSnapshot& result) {
  JsonObjectConst current = doc["current"].as<JsonObjectConst>();
  if (!current["temperature_2m"].is<float>() || !current["is_day"].is<int>() ||
      !current["time"].is<uint32_t>() || !current["weather_code"].is<int>())
    return false;
  const float temp = current["temperature_2m"];
  const int day = current["is_day"];
  const uint32_t stamp = current["time"];
  const WeatherKind kind = kindFromCode(current["weather_code"]);
  if (!isfinite(temp) || temp < -100 || temp > 70 || (day != 0 && day != 1) ||
      !fresh(stamp, now, 1800) || kind == WeatherKind::Unknown) return false;
  result.kind = kind;
  result.temperatureC = static_cast<int8_t>(lroundf(temp));
  result.daytime = day == 1;
  result.observationEpoch = stamp;
  result.lastSuccessEpoch = now;
  result.live = result.available = true;
  return true;
}

}  // namespace provider
