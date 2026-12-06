#include "app/night_mode.h"
#include "config/study_rules.h"

namespace NightMode {

bool isNight(uint16_t minuteOfDay, uint8_t startSlot) {
  const uint16_t start = (uint16_t)startSlot * 30;
  const uint16_t end = (uint16_t)StudyRules::kStudyDayStartHour * 60;
  if (start > end) return minuteOfDay >= start || minuteOfDay < end;   // the usual case: evening to morning
  return minuteOfDay >= start && minuteOfDay < end;                    // a start before the end hour: same day
}

uint8_t level(uint8_t normal, bool dimmingOn, uint8_t nightLevel, bool night) {
  if (dimmingOn && night && nightLevel < normal) return nightLevel;
  return normal;
}

}  // namespace NightMode
