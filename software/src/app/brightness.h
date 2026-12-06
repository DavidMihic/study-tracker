// The backlight level that is actually shown: her brightness setting, lowered in the evening if evening
// dimming is on, and limited while the screensaver runs. Everything that needs to change the backlight goes
// through here, so these rules live in one place.
#pragma once
#include <stdint.h>

namespace Brightness {

// Work out the level now and set the backlight (also at start-up, after the clock is running).
void refresh();

// Call every loop: re-checks the time of day about once per second and changes the backlight only when the
// level changed (so the evening dimming begins and ends by itself).
void update(uint32_t nowMs);

// The screensaver limits the level while it runs.
void setScreensaver(bool on);

// While she is changing a brightness setting, show exactly that level (ignoring the evening rules) so she
// sees what she is choosing. endPreview() goes back to the normal rules.
void preview(uint8_t level);
void endPreview();

}  // namespace Brightness
