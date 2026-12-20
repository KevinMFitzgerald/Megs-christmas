// Native tests drive the same two managers linked into the ESP32 application.
// Dates are injected as Dublin wall time plus a known offset, never host TZ.
#include "holiday_manager.h"
#include "pet_manager.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace {
int checks = 0;
#define CHECK(expr) do { ++checks; if (!(expr)) { \
  fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

ClockSnapshot at(int32_t key, int hour = 0, int minute = 0, int utcOffset = 0) {
  ClockSnapshot c;
  c.timeValid = true;
  c.localDayKey = key;
  c.localYear = key / 10000;
  c.localMonth = key / 100 % 100;
  c.localDay = key % 100;
  c.localHour = hour;
  c.localMinute = minute;
  tm t = {};
  t.tm_year = c.localYear - 1900;
  t.tm_mon = c.localMonth - 1;
  t.tm_mday = c.localDay;
  t.tm_hour = hour;
  t.tm_min = minute;
#ifdef _WIN32
  c.epoch = static_cast<uint32_t>(_mkgmtime(&t) - utcOffset * 3600);
#else
  c.epoch = static_cast<uint32_t>(timegm(&t) - utcOffset * 3600);
#endif
  return c;
}

HolidaySnapshot read(HolidayManager& mgr, const ClockSnapshot& c) {
  mgr.update(c);
  HolidaySnapshot h;
  mgr.snapshot(h);
  return h;
}

PetSnapshot read(PetManager& mgr, const ClockSnapshot& c) {
  mgr.update(c.timeValid, c.epoch, c.localDayKey, c.localHour);
  PetSnapshot p;
  mgr.snapshot(p);
  return p;
}

void act(PetManager& mgr, PetAction action, const ClockSnapshot& c) {
  mgr.act(action, c.epoch, c.localDayKey);
}

CustomHolidayConfig& add(AppConfig& cfg, const char* id, int month, int day,
                         int priority = 40, int duration = 1) {
  auto& e = cfg.customHolidays[cfg.customHolidayCount++];
  strlcpy(e.id, id, sizeof(e.id));
  e.month = month;
  e.day = day;
  e.priority = priority;
  e.duration = duration;
  return e;
}

void calendar() {
  Preferences::reset();
  AppConfig config;
  HolidayManager mgr;
  CHECK(mgr.begin(config));
  HolidaySnapshot h = read(mgr, ClockSnapshot{});
  CHECK(!h.dateKnown && !h.activeToday && !h.experiencePending);
  CHECK(mgr.browseCount() == 10);
  for (uint8_t i = 0; i < mgr.browseCount(); ++i) {
    CHECK(mgr.browse(i, h));
    CHECK(!h.dateKnown && !h.nextYear && !h.activeToday && !h.experiencePending);
    CHECK(strstr(h.greeting, "Meg") && *h.message);
  }
  CHECK(!mgr.browse(mgr.browseCount(), h));
  CHECK(!Preferences::writes());

  h = read(mgr, at(20261223, 23, 59));
  CHECK(!h.activeToday && !h.daysUntilNext && !h.hoursUntilNext && h.minutesUntilNext == 1);
  CHECK(!strcmp(h.nextId, "christmas-eve"));
  const char* themes[] = {"eve", "christmas", "stephens"};
  for (int day = 24; day <= 26; ++day) {
    const auto midnight = at(20261200 + day);
    h = read(mgr, midnight);
    CHECK(h.activeToday && h.experiencePending);
    CHECK(!strcmp(h.theme, themes[day - 24]));
    if (day == 25) {
      CHECK(!strcmp(h.greeting, "Merry Christmas, Meg"));
      CHECK(!strcmp(h.message, "Made with love."));
    }
    HolidaySnapshot replay;
    CHECK(mgr.browse(0, replay) && replay.activeToday && !replay.experiencePending);
    CHECK(!strcmp(h.activeKey, replay.activeKey));
    CHECK(mgr.browse(1, replay) && !replay.activeToday);
    CHECK(read(mgr, midnight).experiencePending);
    // Cold boot before OK -> still pending. Dismiss, reboot, same outfit.
    HolidayManager beforeOK;
    CHECK(beforeOK.begin(config) && read(beforeOK, midnight).experiencePending);
    const auto n = Preferences::writes();
    mgr.dismissActiveExperience();
    mgr.dismissActiveExperience();
    CHECK(Preferences::writes() == n + 1);
    HolidayManager reboot;
    CHECK(reboot.begin(config));
    CHECK(!read(reboot, ClockSnapshot{}).activeToday);
    h = read(reboot, at(20261200 + day, 9));
    CHECK(h.activeToday && !h.experiencePending && !strcmp(h.theme, themes[day - 24]));
    CHECK(!read(mgr, at(20261200 + day, 23, 59)).experiencePending);
  }
  CHECK(!read(mgr, at(20261227)).activeToday);
  CHECK(!read(mgr, at(20261224)).experiencePending);  // correction
  CHECK(read(mgr, at(20271224)).experiencePending);   // next occurrence
  h = read(mgr, at(20261231, 23, 59));
  CHECK(!strcmp(h.theme, "nye") && h.nextYear == 2027 && h.minutesUntilNext == 1);
  h = read(mgr, at(20270101));
  CHECK(!strcmp(h.theme, "newyear") && !strcmp(h.nextId, "valentines"));
  CHECK(!strcmp(read(mgr, at(20260317)).theme, "patrick"));
  CHECK(!strcmp(read(mgr, at(20261031)).theme, "halloween"));
  CHECK(!strcmp(read(mgr, at(20260405, 0, 0, 1)).theme, "easter"));
  CHECK(!strcmp(read(mgr, at(20260406, 0, 0, 1)).theme, "picnic"));
  CHECK(!strcmp(read(mgr, at(20270328)).theme, "easter"));
  CHECK(!strcmp(read(mgr, at(20270329, 0, 0, 1)).theme, "picnic"));
  CHECK(!strcmp(read(mgr, at(20240401, 0, 0, 1)).theme, "picnic"));
  CHECK(!read(mgr, ClockSnapshot{}).experiencePending);
  puts("PASS calendar: catalogue, greetings, Easter, year rollover, Christmas sequence, preview, reboot");
}

void clockChanges() {
  Preferences::reset();
  AppConfig config;
  add(config, "after-spring", 3, 30);
  add(config, "after-autumn", 10, 26);
  add(config, "leap", 2, 29);
  HolidayManager mgr;
  CHECK(mgr.begin(config));
  HolidaySnapshot h = read(mgr, at(20260329));
  CHECK(!h.daysUntilNext && h.hoursUntilNext == 23 && !h.minutesUntilNext);
  h = read(mgr, at(20260329, 0, 59));
  CHECK(h.hoursUntilNext == 22 && h.minutesUntilNext == 1);
  h = read(mgr, at(20260329, 2, 0, 1));
  CHECK(h.hoursUntilNext == 22 && !h.minutesUntilNext);
  h = read(mgr, at(20261025, 0, 0, 1));
  CHECK(h.daysUntilNext == 1 && h.hoursUntilNext == 1 && !h.minutesUntilNext);
  h = read(mgr, at(20261025, 1, 15, 1));
  CHECK(h.hoursUntilNext == 23 && h.minutesUntilNext == 45);
  h = read(mgr, at(20261025, 1, 15, 0));
  CHECK(h.hoursUntilNext == 22 && h.minutesUntilNext == 45);
  h = read(mgr, at(20260228));
  CHECK(!h.activeToday && !strcmp(h.nextId, "st-patrick"));
  bool foundLeap = false;
  for (uint8_t i = 0; i < mgr.browseCount(); ++i) {
    CHECK(mgr.browse(i, h));
    if (!strcmp(h.activeId, "leap")) foundLeap = h.nextYear == 2028;
  }
  CHECK(foundLeap);
  h = read(mgr, at(20280228, 23, 59));
  CHECK(h.minutesUntilNext == 1 && !strcmp(h.nextId, "leap"));
  CHECK(!strcmp(read(mgr, at(20280229)).activeId, "leap"));
  CHECK(!read(mgr, at(20280301)).activeToday);
  puts("PASS countdown: Dublin 23/25-hour days, repeated hour, leap-day search");
}

void overlaps() {
  Preferences::reset();
  AppConfig config;
  add(config, "zzz", 12, 31, 110, 3);
  auto& event = add(config, "aaa", 12, 31, 110, 2);
  strlcpy(event.palette, "halloween", sizeof(event.palette));
  strlcpy(event.props, "picnic", sizeof(event.props));
  strlcpy(event.animation, "valentines", sizeof(event.animation));
  strlcpy(event.costume, "patrick", sizeof(event.costume));
  add(config, "ignored", 12, 31, 255).enabled = false;
  add(config, "valentines", 1, 1).enabled = false;
  add(config, "movable", 1, 1, 99).rule = 2;
  HolidayManager mgr;
  CHECK(mgr.begin(config) && mgr.browseCount() == 12);
  HolidaySnapshot h = read(mgr, at(20261230));
  CHECK(!strcmp(h.nextId, "aaa"));
  h = read(mgr, at(20261231));
  CHECK(!strcmp(h.activeKey, "20261231:aaa") && h.experiencePending);
  CHECK(!strcmp(h.palette, "halloween") && !strcmp(h.props, "picnic"));
  CHECK(!strcmp(h.animation, "valentines") && !strcmp(h.costume, "patrick"));
  CHECK(mgr.browse(1, h) && h.activeToday && !strcmp(h.activeId, "zzz"));
  CHECK(mgr.browse(2, h) && h.activeToday && !strcmp(h.activeId, "new-years-eve"));
  mgr.dismissActiveExperience();
  h = read(mgr, at(20270101));
  CHECK(!h.experiencePending && !strcmp(h.activeKey, "20261231:aaa"));
  h = read(mgr, at(20270102));
  CHECK(!h.experiencePending && !strcmp(h.activeKey, "20261231:zzz"));
  CHECK(!read(mgr, at(20270103)).activeToday);
  CHECK(!read(mgr, at(20270214)).activeToday);
  CHECK(!strcmp(read(mgr, at(20270329, 0, 0, 1)).activeId, "movable"));
  puts("PASS events: stable priority, overlaps, duration, enabled, custom wardrobe and movable dates");
}

void care() {
  Preferences::reset();
  AppConfig config;
  PetManager first;
  CHECK(first.begin(config));
  const auto pending = ClockSnapshot{};
  act(first, PetAction::Attention, pending);
  CHECK(!Preferences::writes());
  act(first, PetAction::Feed, pending);
  act(first, PetAction::Play, pending);
  CHECK(Preferences::writes() == 2);
  PetSnapshot p = read(first, pending);
  CHECK(p.carePending && !p.caredForToday && !p.careStreak && !p.lastFedEpoch);

  PetManager pet;
  CHECK(pet.begin(config));
  CHECK(read(pet, pending).carePending);
  const auto today = at(20261223, 23, 59);
  p = read(pet, today);
  CHECK(p.caredForToday && p.careStreak == 1 && !p.carePending && p.dailyCareMask == 3);
  CHECK(p.lastFedEpoch == today.epoch && p.lastPlayedEpoch == today.epoch);
  const size_t writes = Preferences::writes();
  for (int i = 0; i < 100; ++i) act(pet, PetAction::Feed, today);
  CHECK(Preferences::writes() == writes && read(pet, today).careStreak == 1);
  act(pet, PetAction::Care, today);
  CHECK(read(pet, today).dailyCareMask == 7);
  CHECK(!read(pet, pending).caredForToday);
  act(pet, PetAction::Care, pending);
  CHECK(read(pet, today).careStreak == 1);  // same date, deferred twice

  auto midnight = at(20261224);
  p = read(pet, midnight);
  CHECK(!p.caredForToday && p.careStreak == 1);
  act(pet, PetAction::Attention, midnight);
  CHECK(!read(pet, midnight).caredForToday);
  act(pet, PetAction::Care, midnight);
  p = read(pet, midnight);
  CHECK(p.careStreak == 2 && p.lastCaredEpoch == midnight.epoch);
  PetManager update;
  CHECK(update.begin(config));
  CHECK(read(update, midnight).careStreak == 2);
  act(update, PetAction::Play, today);  // clock goes backwards
  CHECK(read(update, today).careStreak == 1);
  CHECK(read(update, midnight).careStreak == 2);
  act(update, PetAction::Play, midnight);
  CHECK(read(update, midnight).careStreak == 2);
  const auto late = at(20261226);
  p = read(update, late);
  CHECK(p.mood == PetMood::Lonely && !p.careStreak && !p.caredForToday);
  act(update, PetAction::Play, late);
  CHECK(read(update, late).careStreak == 1);
  puts("PASS care: offline queue, one credit, taps, midnight, skipped days, correction, bounded writes, restart");

  for (int32_t key : {20261231, 20280228, 20280229, 20260329, 20261025}) {
    Preferences::reset();
    PetManager dates;
    CHECK(dates.begin(config));
    const auto a = at(key, 0, 0, key == 20261025);
    const auto b = at(key == 20261231 ? 20270101 : key == 20280229 ? 20280301 : key + 1,
                      0, 0, key == 20260329);
    act(dates, PetAction::Feed, a);
    act(dates, PetAction::Play, b);
    CHECK(read(dates, b).careStreak == 2);
  }
  puts("PASS care streak: civil year rollover, leap day and both Irish clock changes");
}

void migration() {
  Preferences::reset();
  AppConfig config;
  Preferences nvs;
  CHECK(nvs.begin("meg-holiday"));
  nvs.putString("dismissed", "20261225:christmas");
  HolidayManager pre;
  CHECK(pre.begin(config));
  CHECK(!read(pre, at(20261225)).experiencePending);
  CHECK(read(pre, at(20261226)).experiencePending);
  pre.dismissActiveExperience();
  HolidayManager post;
  CHECK(post.begin(config) && !read(post, at(20261225)).experiencePending);
  CHECK(!read(post, at(20261226)).experiencePending);

  struct V1 {
    uint16_t version;
    uint8_t hunger, happiness, energy, cleanliness, mask, reserved;
    uint16_t streak;
    uint32_t fed, played, groomed, decay;
    int32_t current, last;
  };
  static_assert(sizeof(V1) == 36, "v1 layout mismatch");
  const auto when = at(20261223);
  V1 old{1, 78, 82, 90, 84, 9, 0, 7, when.epoch, 0, 0, when.epoch, 20261223, 20261223};
  nvs.end();
  CHECK(nvs.begin("meg-pet"));
  nvs.putBytes("pet", &old, sizeof(old));
  PetManager upgrade;
  CHECK(upgrade.begin(config));
  CHECK(nvs.getBytesLength("pet") > sizeof(old));
  const auto p = read(upgrade, when);
  CHECK(p.hunger == 78 && p.careStreak == 7 && p.dailyCareMask == 1 && p.lastFedEpoch == when.epoch);
  PetManager restart;
  CHECK(restart.begin(config));
  act(restart, PetAction::Care, at(20261224));
  CHECK(read(restart, at(20261224)).careStreak == 8);
  old.mask = 8;  // old firmware incorrectly credited attention
  nvs.putBytes("pet", &old, sizeof(old));
  PetManager attention;
  CHECK(attention.begin(config));
  CHECK(!read(attention, when).caredForToday);
  old.version = 99;
  nvs.putBytes("pet", &old, sizeof(old));
  const auto n = Preferences::writes();
  PetManager future;
  CHECK(!future.begin(config));
  act(future, PetAction::Play, when);
  CHECK(Preferences::writes() == n);
  puts("PASS migration: prior single acknowledgement and 36-byte pet, attention-only bug, rollback protection");
}
}  // namespace

int main() {
  calendar();
  clockChanges();
  overlaps();
  care();
  migration();
  printf("PASS calendar and care: %d checks\n", checks);
}
