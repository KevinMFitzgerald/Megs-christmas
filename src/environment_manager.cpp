#include "environment_manager.h"

#include <string.h>

void EnvironmentManager::update(const ClockSnapshot& clock,
                                const HolidaySnapshot& holiday,
                                const WeatherSnapshot& weather,
                                bool previewHoliday) {
  snapshot_.weather = weather;
  snapshot_.night = clock.timeValid &&
                    (clock.localHour < 6 || clock.localHour >= 20);
  snapshot_.month = clock.localMonth;
  snapshot_.holidayActive = holiday.activeToday;
  snapshot_.previewingHoliday = !holiday.activeToday && previewHoliday;
  if (holiday.activeToday) {
    strlcpy(snapshot_.theme, holiday.theme, sizeof(snapshot_.theme));
  } else if (previewHoliday && holiday.nextTheme[0] != '\0') {
    strlcpy(snapshot_.theme, holiday.nextTheme, sizeof(snapshot_.theme));
  } else {
    strlcpy(snapshot_.theme, "neutral", sizeof(snapshot_.theme));
  }
}
