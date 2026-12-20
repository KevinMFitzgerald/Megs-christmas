#include "holiday_manager.h"

#include <time.h>

#include <stdio.h>
#include <string.h>

namespace {

int32_t civilOrdinal(int year, unsigned month, unsigned day) {
  year -= month <= 2;
  const int era = (year >= 0 ? year : year - 399) / 400;
  const unsigned yearOfEra = static_cast<unsigned>(year - era * 400);
  const unsigned adjustedMonth = month > 2 ? month - 3 : month + 9;
  const unsigned dayOfYear = (153 * adjustedMonth + 2) / 5 + day - 1;
  const unsigned dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 +
                            dayOfYear;
  return era * 146097 + static_cast<int32_t>(dayOfEra) - 719468;
}

void easterDate(int year, uint8_t& month, uint8_t& day) {
  // Anonymous Gregorian computus, valid for the Western Easter calendar.
  const int a = year % 19;
  const int b = year / 100;
  const int c = year % 100;
  const int d = b / 4;
  const int e = b % 4;
  const int f = (b + 8) / 25;
  const int g = (b - f + 1) / 3;
  const int h = (19 * a + b - d - g + 15) % 30;
  const int i = c / 4;
  const int k = c % 4;
  const int l = (32 + 2 * e + 2 * i - h - k) % 7;
  const int m = (a + 11 * h + 22 * l) / 451;
  const int value = h + l - 7 * m + 114;
  month = static_cast<uint8_t>(value / 31);
  day = static_cast<uint8_t>(value % 31 + 1);
}

template <size_t N>
void copyString(char (&destination)[N], const char* source) {
  strlcpy(destination, source == nullptr ? "" : source, N);
}

struct Event {
  const char* id;
  const char* name;
  const char* greeting;
  const char* message;
  const char* theme;
  uint8_t month;
  uint8_t day;
  uint8_t priority;
  uint8_t rule;
  uint8_t duration;
  const CustomHolidayConfig* options;
};

constexpr Event builtins[] = {
    {"new-year", "New Year's Day", "Happy New Year, Meg!", "One sleepy stretch at a time.", "newyear", 1, 1, 40, 0, 1, nullptr},
    {"valentines", "Valentine's Day", "Be my Valentine, Meg?", "A tiny heart, just for you.", "valentines", 2, 14, 45, 0, 1, nullptr},
    {"st-patrick", "St Patrick's Day", "A lucky day for Meg!", "Save a jig for me.", "patrick", 3, 17, 55, 0, 1, nullptr},
    {"easter", "Easter Sunday", "Happy Easter, Meg!", "Did that egg just move?", "easter", 0, 0, 70, 1, 1, nullptr},
    {"easter-monday", "Easter Monday", "Picnic time, Meg!", "Follow the butterflies.", "picnic", 0, 0, 65, 2, 1, nullptr},
    {"halloween", "Halloween", "Don't look back, Meg.", "That window was empty a moment ago.", "halloween", 10, 31, 90, 0, 1, nullptr},
    {"christmas-eve", "Christmas Eve", "Hear the bells, Meg?", "Just one more sleep.", "eve", 12, 24, 95, 0, 1, nullptr},
    {"christmas", "Christmas Day", "Merry Christmas, Meg", "Made with love.", "christmas", 12, 25, 100, 0, 1, nullptr},
    {"st-stephens", "St Stephen's Day", "Rest easy, Meg.", "A warm hearth and a little nap.", "stephens", 12, 26, 85, 0, 1, nullptr},
    {"new-years-eve", "New Year's Eve", "Almost midnight, Meg!", "Make a wish before the bells.", "nye", 12, 31, 50, 0, 1, nullptr},
};
constexpr uint8_t builtinCount = sizeof(builtins) / sizeof(*builtins);
static_assert(builtinCount == 10, "Adjust the occurrence table for new holidays");

// Events borrow their strings. Keep just an index and dates per occurrence in
// RAM, never the whole configuration or a year's worth of artwork metadata.
Event eventAt(const AppConfig& config, uint8_t source) {
  if (source < builtinCount) {
    Event e = builtins[source];
    if (!strcmp(e.id, "christmas")) {
      if (*config.greeting) e.greeting = config.greeting;
      if (*config.personalMessage) e.message = config.personalMessage;
    }
    for (uint8_t i = 0; i < config.customHolidayCount; ++i) {
      const auto& c = config.customHolidays[i];
      if (strcmp(c.id, e.id)) continue;
      e.options = &c;
      if (*c.name) e.name = c.name;
      if (*c.greeting) e.greeting = c.greeting;
      if (*c.message) e.message = c.message;
      if (*c.theme && strcmp(c.theme, "custom")) e.theme = c.theme;
      e.duration = c.duration;
      e.priority = c.priority;
      break;
    }
    return e;
  }
  const auto& c = config.customHolidays[source - builtinCount];
  return {c.id, *c.name ? c.name : c.id,
          *c.greeting ? c.greeting : "A special day, Meg!",
          *c.message ? c.message : "Time to celebrate.", c.theme,
          c.month, c.day, c.priority, c.rule, c.duration, &c};
}

int32_t ordinal(int32_t key) {
  return civilOrdinal(key / 10000, key / 100 % 100, key % 100);
}

int32_t dateFor(const Event& e, int year) {
  uint8_t m = e.month, d = e.day;
  if (e.rule) {
    easterDate(year, m, d);
    if (e.rule == 2 && ++d == 32) { ++m; d = 1; }
  }
  if (m < 1 || m > 12 || !d ||
      civilOrdinal(year, m, d) >= civilOrdinal(year + (m == 12), m % 12 + 1, 1))
    return 0;  // e.g. 29 February in a non-leap year
  return year * 10000 + m * 100 + d;
}

// Midnight is unambiguous in Dublin. Changeover Sundays themselves start
// under the old offset. Arithmetic is independent of host timezone/time_t
// width and matches GMT0IST,M3.5.0/1,M10.5.0/2 used by the clock.
int32_t lastSunday(int year, int month) {
  const int32_t end = civilOrdinal(year, month, 31);
  return end - (end + 4) % 7;  // 1970-01-01 was Thursday
}

}  // namespace

bool HolidayManager::begin(const AppConfig& config) {
  config_ = &config;
  now_ = 0;
  acks_ = Acknowledgements{};
  preferencesReady_ = preferences_.begin("meg-holiday", false);
  if (preferencesReady_) {
    const size_t size = preferences_.getBytesLength("acks");
    if (size == 0) {
      // Read the previous firmware's single key without writing on startup.
      if (preferences_.getString("dismissed", acks_.keys[0], sizeof(acks_.keys[0])))
        acks_.cursor = 1;
    } else if (size != sizeof(acks_) ||
               preferences_.getBytes("acks", &acks_, size) != size ||
               acks_.version != 1 || acks_.cursor >= 16) {
      // Do not overwrite a newer or unreadable record.
      acks_ = Acknowledgements{};
      preferencesReady_ = false;
    }
  }
  rebuild(0);
  return preferencesReady_;
}

void HolidayManager::update(const ClockSnapshot& clock) {
  const int32_t today = clock.timeValid && clock.epoch ? clock.localDayKey : 0;
  const uint32_t previous = now_;
  now_ = today ? clock.epoch : 0;
  if (today != lastDayKey_) rebuild(today);
  else if (previous != now_ && nextStart_) setCountdown(nextStart_, snapshot_);
}

bool HolidayManager::precedes(const Occurrence& a, const Occurrence& b) const {
  if (a.active != b.active) return a.active;
  if (!a.active && a.start != b.start) return a.start < b.start;
  if (a.priority != b.priority) return a.priority > b.priority;
  return strcmp(eventAt(*config_, a.source).id, eventAt(*config_, b.source).id) < 0;
}

void HolidayManager::rebuild(int32_t today) {
  count_ = 0;
  nextStart_ = 0;
  lastDayKey_ = today;
  snapshot_ = HolidaySnapshot{};
  // On a cold boot an arbitrary leap year sorts the catalogue, never a clock,
  // display date for movable feasts, countdown, or automatic greeting.
  const int year = today ? today / 10000 : 2024;
  const int32_t day = today ? ordinal(today) : 0;
  Occurrence next = {};
  for (uint8_t i = 0; i < builtinCount + config_->customHolidayCount; ++i) {
    const Event e = eventAt(*config_, i);
    if (!*e.id || (e.options && !e.options->enabled)) continue;
    if (i >= builtinCount) {
      bool duplicate = false;
      for (const Event& b : builtins) duplicate |= !strcmp(b.id, e.id);
      if (duplicate) continue;
    }
    int32_t active = 0, future = 0;
    // The prior year covers long events straddling Jan 1; up to eight
    // years ahead covers the leap-day gap across a non-leap century.
    for (int y = today ? year - 1 : year; y <= year + 8; ++y) {
      int32_t start = dateFor(e, y);
      if (!start) continue;
      if (start > today) { future = start; break; }
      if (day - ordinal(start) < e.duration) active = start;
    }
    if (!active && !future) continue;
    Occurrence item{active ? active : future, i, e.priority, active != 0};
    uint8_t pos = count_++;
    while (pos && precedes(item, items_[pos - 1])) {
      items_[pos] = items_[pos - 1];
      --pos;
    }
    items_[pos] = item;
    Occurrence candidate{future, i, e.priority, false};
    if (future && (!next.start || precedes(candidate, next))) next = candidate;
  }
  if (!today) {
    copyString(snapshot_.nextName, "Waiting for time");
    return;
  }
  snapshot_.dateKnown = true;
  if (count_ && items_[0].active) {
    browse(0, snapshot_);
    snapshot_.experiencePending = !acknowledged(items_[0]);
  }
  if (next.start) {
    const Event e = eventAt(*config_, next.source);
    copyString(snapshot_.nextId, e.id);
    copyString(snapshot_.nextName, e.name);
    copyString(snapshot_.nextTheme, e.theme);
    copyString(snapshot_.nextGreeting, e.greeting);
    nextStart_ = next.start;
    setCountdown(next.start, snapshot_);
  }
}

void HolidayManager::setCountdown(int32_t start, HolidaySnapshot& d) const {
  const int year = start / 10000;
  d.nextYear = year;
  d.nextMonth = start / 100 % 100;
  d.nextDay = start % 100;
  const int32_t day = ordinal(start);
  const bool summer = !strcmp(config_->timezone, "Europe/Dublin") &&
                      day > lastSunday(year, 3) && day <= lastSunday(year, 10);
  const int64_t seconds = int64_t(day) * 86400 - (summer ? 3600 : 0) - now_;
  const uint32_t minutes = seconds > 0 ? (seconds + 59) / 60 : 0;
  d.daysUntilNext = minutes / 1440;
  d.hoursUntilNext = minutes / 60 % 24;
  d.minutesUntilNext = minutes % 60;
}

bool HolidayManager::browse(uint8_t index, HolidaySnapshot& d) const {
  if (index >= count_) return false;
  const Occurrence& item = items_[index];
  const Event e = eventAt(*config_, item.source);
  d = HolidaySnapshot{};
  d.activeToday = item.active;
  d.dateKnown = lastDayKey_ != 0;
  copyString(d.activeId, e.id);
  copyString(d.activeName, e.name);
  copyString(d.greeting, e.greeting);
  copyString(d.message, e.message);
  copyString(d.theme, e.theme);
  if (e.options) {
    copyString(d.palette, e.options->palette);
    copyString(d.props, e.options->props);
    copyString(d.costume, e.options->costume);
    copyString(d.animation, e.options->animation);
  }
  if (d.dateKnown) {
    snprintf(d.activeKey, sizeof(d.activeKey), "%08ld:%s", long(item.start), e.id);
    setCountdown(item.start, d);
  } else if (!e.rule) {
    d.nextMonth = e.month;
    d.nextDay = e.day;
  }
  return true;
}

bool HolidayManager::acknowledged(const Occurrence& active) const {
  for (const auto& key : acks_.keys) {
    if (!strncmp(key, snapshot_.activeKey, sizeof(key))) return true;
    // A lower-priority event may outlive the one Meg already greeted.
    // Keep its scene and replay available, without a second automatic popup.
    if (active.start < lastDayKey_ && !strncmp(key, snapshot_.activeKey, 9))
      return true;
  }
  return false;
}

void HolidayManager::dismissActiveExperience() {
  if (!snapshot_.experiencePending) return;
  copyString(acks_.keys[acks_.cursor], snapshot_.activeKey);
  acks_.cursor = (acks_.cursor + 1) % 16;
  if (preferencesReady_ &&
      preferences_.putBytes("acks", &acks_, sizeof(acks_)) != sizeof(acks_))
    preferencesReady_ = false;
  snapshot_.experiencePending = false;
}

void HolidayManager::snapshot(HolidaySnapshot& destination) const {
  destination = snapshot_;
}
