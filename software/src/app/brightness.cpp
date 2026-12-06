#include "app/brightness.h"
#include "app/night_mode.h"
#include "config/config.h"
#include "data/progress.h"
#include "drivers/backlight.h"
#include "drivers/rtc_clock.h"

namespace {

bool screensaver = false;
bool previewing = false;
uint8_t previewLevel = 0;
int applied = -1;                 // what was last sent to the backlight (-1 = nothing yet)
uint32_t lastCheckMs = 0;
constexpr uint32_t kCheckEveryMs = 1000;

uint8_t wantedLevel() {
  if (previewing) return previewLevel;

  bool night = false;
  if (Progress::nightDim() && Rtc::isAvailable()) {          // without a clock the evening is unknown: no dimming
    const DateTime now = Rtc::now();
    night = NightMode::isNight((uint16_t)(now.hour() * 60 + now.minute()), Progress::nightStartSlot());
  }
  uint8_t level = NightMode::level(Progress::brightness(), Progress::nightDim(), Progress::nightBrightness(), night);
  if (screensaver && level > Config::kScreensaverBrightness) level = Config::kScreensaverBrightness;
  return level;
}

}  // namespace

namespace Brightness {

void refresh() {
  const uint8_t level = wantedLevel();
  if ((int)level == applied) return;
  Backlight::set(level);
  applied = level;
}

void update(uint32_t nowMs) {
  if (nowMs - lastCheckMs < kCheckEveryMs) return;
  lastCheckMs = nowMs;
  refresh();
}

void setScreensaver(bool on) {
  screensaver = on;
  refresh();
}

void preview(uint8_t level) {
  previewing = true;
  previewLevel = level;
  refresh();
}

void endPreview() {
  previewing = false;
  refresh();
}

}  // namespace Brightness
