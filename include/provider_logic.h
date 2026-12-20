#pragma once

// No Arduino dependencies: the firmware and the native fixture suite use the
// same timestamp, source validation, evidence aggregation and ageing rules.
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "provider_types.h"

namespace provider {

constexpr uint32_t kFirstEpoch = 1735689600UL;  // 2025-01-01 UTC
constexpr uint32_t kRefreshMs = 900000UL;

inline bool fresh(uint32_t stamp, uint32_t now, uint32_t limit) {
  return now >= kFirstEpoch && stamp &&
         (stamp <= now ? now - stamp <= limit : stamp - now <= 60);
}

inline uint32_t retryDelay(uint32_t previous) {
  if (!previous) return 30000;
  return previous < kRefreshMs / 2 ? previous * 2 : kRefreshMs;
}

inline bool weatherFresh(const WeatherSnapshot& value, uint32_t now,
                         uint32_t nowMs) {
  return value.available && nowMs - value.lastUpdateMs <= 2 * kRefreshMs &&
         fresh(value.lastSuccessEpoch, now, 1800) &&
         fresh(value.observationEpoch, now, 1800);
}

inline WeatherKind kindFromCode(int code) {
  switch (code) {
    case 0: case 1: return WeatherKind::Clear;
    case 2: case 3: return WeatherKind::Cloudy;
    case 45: case 48: return WeatherKind::Fog;
    case 51: case 53: case 55: case 56: case 57: case 61: case 63: case 65:
    case 66: case 67: case 80: case 81: case 82: return WeatherKind::Rain;
    case 71: case 73: case 75: case 77: case 85: case 86: return WeatherKind::Snow;
    case 95: case 96: case 99: return WeatherKind::Storm;
    default: return WeatherKind::Unknown;
  }
}

inline bool digit(char c) { return c >= '0' && c <= '9'; }
inline bool letter(char c) { return c >= 'a' && c <= 'z'; }

inline bool validEntity(const char* id) {
  const size_t prefix = !strncmp(id, "person.", 7) ? 7 :
                        !strncmp(id, "device_tracker.", 15) ? 15 : 0;
  if (!prefix || !id[prefix]) return false;
  for (const char* c = id + prefix; *c; ++c)
    if (!letter(*c) && !digit(*c) && *c != '_') return false;
  return true;
}

inline bool validHost(const char* host) {
  if (!*host) return false;
  for (const char* c = host; *c; ++c)
    if (!letter(*c) && !(*c >= 'A' && *c <= 'Z') &&
        !digit(*c) && *c != '.' && *c != '-') return false;
  return true;
}

struct Endpoint {
  bool tls = false;
  char host[96] = {};
  uint16_t port = 0;

  bool parse(const char* base) {
    tls = !strncmp(base, "https://", 8);
    if (!tls && strncmp(base, "http://", 7)) return false;
    const char* p = base + (tls ? 8 : 7);
    size_t n = strcspn(p, ":/");
    if (n >= sizeof(host)) return false;
    memcpy(host, p, n);
    host[n] = 0;
    if (!validHost(host)) return false;
    p += n;
    port = tls ? 443 : 80;
    if (*p == ':') {
      ++p;
      uint32_t v = 0;
      while (digit(*p)) {
        v = 10 * v + (*p++ - '0');
        if (v > 65535) return false;
      }
      if (!v) return false;
      port = static_cast<uint16_t>(v);
    }
    return !*p || !strcmp(p, "/");
  }
};

inline bool privateLan(uint8_t first, uint8_t second) {
  return first == 10 || (first == 192 && second == 168) ||
         (first == 172 && second >= 16 && second <= 31);
}

inline int decimal(const char* s, int count) {
  int value = 0;
  while (count--) {
    if (!digit(*s)) return -1;
    value = value * 10 + (*s++ - '0');
  }
  return value;
}

// Parse HA RFC 3339 timestamps without consulting or changing the process TZ.
inline uint32_t isoEpoch(const char* s) {
  if (!s || strlen(s) < 20 || s[4] != '-' || s[7] != '-' || s[10] != 'T' ||
      s[13] != ':' || s[16] != ':') return 0;
  const int year = decimal(s, 4), month = decimal(s + 5, 2), day = decimal(s + 8, 2);
  const int h = decimal(s + 11, 2), m = decimal(s + 14, 2), sec = decimal(s + 17, 2);
  if (year < 1970 || year > 2099 || month < 1 || month > 12 || day < 1 ||
      h < 0 || h > 23 || m < 0 || m > 59 || sec < 0 || sec > 59) return 0;
  const int lengths[] = {31, (year % 4) ? 28 : 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (day > lengths[month - 1]) return 0;
  int days = (year - 1970) * 365 + (year - 1969) / 4 + day - 1;
  for (int i = 0; i < month - 1; ++i) days += lengths[i];
  const char* zone = s + 19;
  if (*zone == '.') {
    if (!digit(*++zone)) return 0;
    while (digit(*zone)) ++zone;
  }
  int offset = 0;
  if (*zone == '+' || *zone == '-') {
    if (strlen(zone) != 6 || zone[3] != ':') return 0;
    const int zh = decimal(zone + 1, 2), zm = decimal(zone + 4, 2);
    if (zh < 0 || zh > 23 || zm < 0 || zm > 59) return 0;
    offset = (*zone == '+' ? 1 : -1) * (zh * 3600 + zm * 60);
  } else if (strcmp(zone, "Z")) {
    return 0;
  }
  const int64_t epoch = int64_t(days) * 86400 + h * 3600 + m * 60 + sec - offset;
  return epoch > 0 ? static_cast<uint32_t>(epoch) : 0;
}

struct Signal {
  PresenceState state = PresenceState::Unknown;
  uint32_t reported = 0;
  uint32_t changed = 0;
};

struct Evidence {
  uint32_t newestHome = 0;
  uint32_t arrival = 0;
  uint32_t oldestAway = 0;
  bool missing = false;

  void add(const Signal& reading, uint32_t now, uint32_t maxAge) {
    if (!fresh(reading.reported, now, maxAge)) {
      missing = true;
    } else if (reading.state == PresenceState::Home) {
      if (reading.reported > newestHome) newestHome = reading.reported;
      if (reading.changed && reading.changed <= reading.reported &&
          (!arrival || reading.changed < arrival)) arrival = reading.changed;
    } else if (reading.state == PresenceState::Away) {
      if (!oldestAway || reading.reported < oldestAway) oldestAway = reading.reported;
    } else {
      missing = true;
    }
  }
};

// Only uninterrupted *successful* all-away polls accrue grace. A loss of the
// Wi-Fi link or an old device timestamp invalidates evidence, not history.
struct Tracker {
  uint32_t evidenceEpoch = 0;
  uint32_t lastPollMs = 0;
  uint32_t awayStartMs = 0;
  bool absent = false;

  void invalidate(PresenceRecord& person) {
    absent = false;
    evidenceEpoch = 0;
    person.state = PresenceState::Unknown;
    person.stale = true;
  }

  void age(PresenceRecord& person, uint32_t now, uint32_t ms,
           uint32_t maxAge, uint32_t maxGap) {
    if (ms - lastPollMs > maxGap || !fresh(evidenceEpoch, now, maxAge))
      invalidate(person);
  }

  void apply(PresenceRecord& person, const Evidence& e, uint32_t now, uint32_t ms,
             uint32_t graceMs, uint32_t maxAge, uint32_t maxGap) {
    age(person, now, ms, maxAge, maxGap);
    lastPollMs = ms;
    if (e.newestHome && fresh(e.newestHome, now, maxAge)) {
      absent = false;
      person.state = PresenceState::Home;
      evidenceEpoch = person.lastSeenEpoch = e.newestHome;
      if (person.lastConfirmed != PresenceState::Home || !person.lastArrivalEpoch)
        person.lastArrivalEpoch = e.arrival;
    } else if (!e.newestHome && !e.missing && fresh(e.oldestAway, now, maxAge)) {
      evidenceEpoch = e.oldestAway;
      if (!absent) awayStartMs = ms;
      absent = true;
      if (person.state != PresenceState::Away)
        person.state = ms - awayStartMs >= graceMs ? PresenceState::Away :
                                                   PresenceState::Unknown;
    } else {
      invalidate(person);
      return;
    }
    person.stale = false;
    person.hasData = true;
    if (person.state != PresenceState::Unknown) {
      person.lastConfirmed = person.state;
      person.lastConfirmedEpoch = now;
    }
  }
};

}  // namespace provider
