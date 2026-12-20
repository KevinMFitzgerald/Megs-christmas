#include <cassert>
#include <cstdio>
#include <string>
#include "provider_json.h"

using namespace provider;

namespace {
constexpr uint32_t now = 1797793200;  // 20 December 2026, 19:00 UTC

struct Fixture {
  std::string text;
  size_t cursor = 0;
  int read() {
    return cursor < text.size() ? static_cast<unsigned char>(text[cursor++]) : -1;
  }
};

bool readFixture(const std::string& payload, JsonDocument& out, bool weather = false) {
  Fixture data{"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\n\r\n" + payload};
  return response(data, out, weather);
}

void testEndpoints() {
  Endpoint ep;
  assert(ep.parse("http://homeassistant.local:8123/"));
  assert(!ep.tls && ep.port == 8123 && !strcmp(ep.host, "homeassistant.local"));
  assert(ep.parse("https://test.example") && ep.tls && ep.port == 443);
  assert(!ep.parse("https://user:password@test.example"));
  assert(!ep.parse("http://test.example:99999"));
  assert(!ep.parse("http://test.example/evil"));
  assert(!ep.parse("http://test.example\r\nTest"));
  assert(!ep.parse("http://"));
  assert(!ep.parse("ftp://test.example"));
  assert(privateLan(192, 168) && privateLan(10, 0) && privateLan(172, 31));
  assert(!privateLan(172, 32) && !privateLan(1, 1));
  assert(!validToken("") && !validToken("bad\r\nHost: test") && !validToken(" "));
  char path[160];
  assert(entityPath(path, sizeof(path), "person.example"));
  assert(!strcmp(path, "/api/states/person.example"));
  assert(entityPath(path, sizeof(path), "device_tracker.example_2"));
  assert(!entityPath(path, sizeof(path), "sensor.fixed_equipment"));
  assert(!entityPath(path, sizeof(path), "device_tracker.myphone/other"));
  assert(!entityPath(path, sizeof(path), "device_tracker."));
  assert(!entityPath(path, 8, "device_tracker.a"));
  assert(weatherPath(path, sizeof(path), 53.2707, -9.0568));
  assert(!strcmp(path, "/v1/forecast?latitude=53.2707&longitude=-9.0568&current=temperature_2m,weather_code,is_day&timeformat=unixtime"));
  assert(!weatherPath(path, sizeof(path), 93, -20));
  assert(!weatherPath(path, sizeof(path), 0, NAN));
  JsonDocument out;
  for (const char* status : {"301 Moved", "401 Unauthorized", "2000", "500 Error"}) {
    Fixture data{"HTTP/1.1 " + std::string(status) + "\r\n\r\n{}"};
    assert(!response(data, out, false));
  }
  Fixture huge{"HTTP/1.0 200 OK\r\nX: " + std::string(4096, 'z') + "\r\n\r\n{}"};
  assert(!response(huge, out, false));
  assert(!readFixture("{", out));
}

void testTime() {
  assert(isoEpoch("2026-12-20T19:00:00Z") == now);
  assert(isoEpoch("2026-12-20T20:00:00.123456+01:00") == now);
  assert(isoEpoch("2026-12-20T15:30:00-03:30") == now);
  assert(isoEpoch("2026-12-20T19:00:00.000000+00:00") == now);
  assert(isoEpoch("2024-02-29T00:00:00Z") == 1709164800);
  assert(!isoEpoch("2026-02-29T00:00:00Z"));
  assert(!isoEpoch("2026-12-20T19:00:00"));
  assert(!isoEpoch("2026-12-20T25:00:00Z"));
  assert(!isoEpoch("2026-12-20T19:00:00+05"));
  assert(!isoEpoch("2026-12-20T19:00:00.Z"));
  assert(!isoEpoch(nullptr));
  assert(!fresh(now, 0, 900));
  assert(!fresh(now + 61, now, 900));
}

void testHousehold() {
  JsonDocument doc;
  Signal home, away, unknown, sleeping;
  // A phone can change its private address without changing its registered
  // entity. Discard addresses and all other attributes before aggregation.
  assert(readFixture(R"({"entity_id":"device_tracker.a","state":"home","attributes":{"mac":"private-1"},"last_changed":"2026-12-16T19:00:00Z","last_updated":"2026-12-17T19:00:00Z","last_reported":"2026-12-20T18:59:54.001+00:00"})", doc));
  assert(doc["attributes"].isNull());
  assert(!parseEntity(doc, "device_tracker.wrong", home));
  assert(parseEntity(doc, "device_tracker.a", home));
  assert(home.reported == now - 6 && home.changed == now - 4 * 86400);
  assert(readFixture(R"({"entity_id":"device_tracker.b","state":"not_home","last_updated":"2026-12-20T19:00:00Z"})", doc));
  assert(parseEntity(doc, "device_tracker.b", away));
  assert(away.reported == now);
  assert(readFixture(R"({"entity_id":"person.example","state":"unavailable","last_reported":"2026-12-20T19:00:00Z"})", doc));
  assert(parseEntity(doc, "person.example", unknown));
  assert(unknown.state == PresenceState::Unknown);
  assert(readFixture(R"({"entity_id":"device_tracker.a","state":"home","attributes":{"mac":"private-2"},"last_reported":"2026-12-20T18:30:00Z"})", doc));
  assert(parseEntity(doc, "device_tracker.a", sleeping));

  Evidence positive, partial, missing, allAway, stale;
  positive.add(unknown, now, 900);
  positive.add(away, now, 900);
  positive.add(home, now, 900);
  partial.add(away, now, 900);
  partial.add(unknown, now, 900);
  stale.add(away, now, 900);
  stale.add(sleeping, now, 900);
  allAway.add(away, now, 900);
  allAway.add(away, now, 900);
  Tracker t;
  PresenceRecord person;
  auto poll = [&](const Evidence& evidence, uint32_t sec) {
    t.apply(person, evidence, now + sec, sec * 1000, 300000, 900, 40000);
  };
  poll(positive, 0);
  assert(person.state == PresenceState::Home && person.lastSeenEpoch == now - 6);
  assert(person.lastArrivalEpoch == home.changed && !person.stale);
  poll(partial, 20);
  assert(person.state == PresenceState::Unknown && person.stale);
  assert(person.lastConfirmed == PresenceState::Home && person.lastSeenEpoch == now - 6);
  poll(stale, 40);
  assert(person.state == PresenceState::Unknown && !t.absent);
  for (uint32_t sec = 60; sec <= 340; sec += 20) {
    poll(allAway, sec);
    assert(person.state == PresenceState::Unknown && !person.stale);
  }
  poll(missing, 360); // Failure immediately before grace expiry cancels absence.
  assert(!t.absent && person.lastConfirmed == PresenceState::Home);
  for (uint32_t sec = 380; sec < 680; sec += 20) {
    poll(allAway, sec);
    assert(person.state == PresenceState::Unknown);
  }
  poll(allAway, 680);
  assert(person.state == PresenceState::Away);
  assert(person.lastConfirmedEpoch == now + 680);
  t.age(person, now + 721, 721000, 900, 40000);
  assert(person.state == PresenceState::Unknown && person.lastConfirmed == PresenceState::Away);
  poll(positive, 740);
  assert(person.state == PresenceState::Home && person.lastArrivalEpoch == home.changed);
  t.age(person, now + 750, 750000, 600, 40000);
  assert(person.state == PresenceState::Unknown); // Stale between two service polls.
  poll(positive, 901);
  assert(person.state == PresenceState::Unknown);
  Tracker wrap;
  wrap.apply(person, allAway, now, UINT32_MAX - 9000, 20000, 900, 40000);
  wrap.apply(person, allAway, now + 20, 10999, 20000, 900, 40000);
  assert(person.state == PresenceState::Away); // millis() rollover
}

void testWeather() {
  JsonDocument doc;
  WeatherSnapshot result;
  assert(readFixture(R"({"latitude":53.27795,"longitude":-9.067429,"generationtime_ms":0.114,"utc_offset_seconds":0,"timezone":"GMT","current":{"time":1797793200,"interval":900,"temperature_2m":6.3,"weather_code":3,"is_day":0}})", doc, true));
  assert(!parseWeather(doc, 0, result));
  assert(!parseWeather(doc, now + 1801, result));
  assert(parseWeather(doc, now + 15, result));
  assert(result.kind == WeatherKind::Cloudy && !result.daytime && result.temperatureC == 6);
  assert(result.available && result.live && result.lastSuccessEpoch == now + 15);
  assert(weatherFresh(result, now + 900, 900000));
  assert(!weatherFresh(result, now + 1801, 1801000));
  assert(!weatherFresh(result, 0, 400));
  assert(!weatherFresh(result, now + 60, 1801000));
  assert(kindFromCode(0) == WeatherKind::Clear && kindFromCode(45) == WeatherKind::Fog);
  assert(kindFromCode(63) == WeatherKind::Rain && kindFromCode(82) == WeatherKind::Rain);
  assert(kindFromCode(71) == WeatherKind::Snow && kindFromCode(99) == WeatherKind::Storm);
  assert(kindFromCode(70) == WeatherKind::Unknown);
  doc["current"]["is_day"] = 2;
  assert(!parseWeather(doc, now, result));
  doc["current"]["is_day"] = 1;
  doc["current"]["temperature_2m"] = nullptr;
  assert(!parseWeather(doc, now, result));
  doc["current"]["temperature_2m"] = -2;
  assert(parseWeather(doc, now, result) && result.temperatureC == -2 && result.daytime);
  doc["current"]["weather_code"] = 100;
  assert(!parseWeather(doc, now, result));
  uint32_t delay = 0;
  for (uint32_t expected : {30000, 60000, 120000, 240000, 480000, 900000, 900000}) {
    delay = retryDelay(delay);
    assert(delay == expected);
  }
}
}  // namespace

int main() {
  testEndpoints();
  testTime();
  testHousehold();
  testWeather();
  puts("PASS: provider HTTP fixtures, timestamps, presence grace/history/recovery, weather and backoff");
}
