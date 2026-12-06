#include "app/screens/night_settings.h"
#include "app/brightness.h"
#include "app/navigation.h"
#include "app/persistence.h"
#include "config/study_rules.h"
#include "data/progress.h"
#include "drivers/display.h"
#include "ui/colors.h"
#include "ui/sound.h"
#include "ui/strings.h"

using Align = TextField::Align;
using Display::Font;
using Icons::Icon;

namespace {

constexpr int16_t kRowsY = 40;
constexpr int16_t kRowHeight = 32;
constexpr int16_t kLabelWidth = 200;
constexpr int16_t kValueWidth = 120;
constexpr int kStepPercent = 5;

int levelPercent() {
  const int exact = Progress::nightBrightness() * 100 / 255;
  return ((exact + kStepPercent / 2) / kStepPercent) * kStepPercent;
}

}  // namespace

void NightSettingsScreen::enter() {
  Display::clear(Colors::kBackground);
  Brightness::endPreview();

  title_.configure(0, 4, 292, 32, Font::Heading, Align::Left, Colors::kAccent, Colors::kBackground, 8);
  hint_.configure(0, 208, 292, 22, Font::Small, Align::Center, Colors::kMuted);
  for (uint8_t r = 0; r < kRowCount; r++) {
    int16_t y = kRowsY + r * kRowHeight;
    label_[r].configure(0, y, kLabelWidth, kRowHeight - 2, Font::Body, Align::Left, Colors::kText,
                        Colors::kBackground, 12);
    label_[r].setPill(TextField::Pill::Left);
    value_[r].configure(kLabelWidth, y, kValueWidth, kRowHeight - 2, Font::Body, Align::Right,
                        Colors::kMuted, Colors::kBackground, 6);
    value_[r].setPill(TextField::Pill::Right);
  }
  title_.set(Strings::kNightTitle);

  selected_ = kSwitch;
  editing_ = false;
  dirty_ = true;
}

void NightSettingsScreen::valueText(uint8_t row, char* out, size_t size) const {
  out[0] = '\0';
  if (row == kSwitch) {
    snprintf(out, size, "%s", Progress::nightDim() ? Strings::kOn : Strings::kOff);
  } else if (row == kLevel) {
    snprintf(out, size, Strings::kBrightnessFormat, (unsigned)levelPercent());
  } else if (row == kStart) {
    const unsigned minutes = (unsigned)Progress::nightStartSlot() * 30;
    snprintf(out, size, Strings::kTimeFormat, minutes / 60, minutes % 60);
  }
}

void NightSettingsScreen::changeValue(int delta) {
  if (selected_ == kLevel) {
    int percent = levelPercent() + delta * kStepPercent;
    if (percent < kStepPercent) percent = kStepPercent;      // never fully dark
    if (percent > 100) percent = 100;
    Progress::setNightBrightness((uint8_t)(percent * 255 / 100));
    Brightness::preview(Progress::nightBrightness());
  } else if (selected_ == kStart) {
    int slot = (int)Progress::nightStartSlot() + delta;
    if (slot < 0) slot = 0;                                   // the setter clamps; this only avoids wrapping
    Progress::setNightStartSlot((uint8_t)slot);
  }
}

void NightSettingsScreen::onEvent(const Input::Event& event) {
  switch (event.type) {
    case Input::Event::Type::Turn:
      if (editing_) {
        changeValue(event.delta);
        Persistence::requestSave();     // written once the dial stops moving
      } else {
        int target = (int)selected_ + event.delta;
        if (target < 0 || target >= (int)kRowCount) break;
        selected_ = (uint8_t)target;
      }
      Sound::turn();
      dirty_ = true;
      break;

    case Input::Event::Type::Click:
      Sound::press();
      if (selected_ == kBack) {
        Brightness::endPreview();
        Nav::go(ScreenId::Settings);
        return;
      }
      if (selected_ == kSwitch) {              // a switch: click flips it
        Progress::setNightDim(!Progress::nightDim());
        Brightness::refresh();
        Persistence::requestSave();
        dirty_ = true;
        break;
      }
      if (!Progress::nightDim()) break;        // the other rows are locked while the switch is off
      editing_ = !editing_;
      if (selected_ == kLevel) {
        if (editing_) Brightness::preview(Progress::nightBrightness());
        else Brightness::endPreview();
      }
      dirty_ = true;
      break;

    case Input::Event::Type::LongPress:
      break;
  }
}

void NightSettingsScreen::update() {
  if (!dirty_) return;
  drawRows();
  hint_.set(editing_ ? Strings::kSettingsEditHint : Strings::kSettingsHint);
  dirty_ = false;
}

void NightSettingsScreen::drawRows() {
  for (uint8_t r = 0; r < kRowCount; r++) {
    const bool selected = (r == selected_);
    const uint16_t background = selected ? Colors::kSelection : Colors::kBackground;

    if (r == kBack) label_[r].setIcon(Icon::BackSmall, Colors::kDim, TextField::IconSide::Before);
    const char* label = r == kSwitch ? Strings::kNightSwitch : r == kLevel ? Strings::kSettingBrightness
                      : r == kStart ? Strings::kNightStart : Strings::kBack;
    const bool locked = (r == kLevel || r == kStart) && !Progress::nightDim();   // greyed out
    label_[r].set(label, locked ? Colors::kMuted : Colors::kText, background);

    char value[16];
    valueText(r, value, sizeof value);
    uint16_t color = (selected && editing_) ? Colors::kGood : (selected ? Colors::kText : Colors::kMuted);
    if (r == kSwitch && Progress::nightDim()) color = Colors::kGood;
    if (locked) color = Colors::kDim;
    value_[r].set(value, color, background);
  }
}
