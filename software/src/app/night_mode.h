// Evening dimming rules. Plain C++ (no Arduino), so the PC tests can check it. app/brightness applies them.
// "Night" runs from the start time (half hours since midnight) until the study day starts at
// StudyRules::kStudyDayStartHour (05:00), across midnight.
#pragma once
#include <stdint.h>

namespace NightMode {

// True if this time of day (minutes since midnight) is inside the evening period.
bool isNight(uint16_t minuteOfDay, uint8_t startSlot);

// The backlight level to use: the normal level, or the lower of it and the evening level while it is night.
uint8_t level(uint8_t normal, bool dimmingOn, uint8_t nightLevel, bool night);

}  // namespace NightMode
