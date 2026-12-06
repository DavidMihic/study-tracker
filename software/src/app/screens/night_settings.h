// Evening dimming submenu of the settings: the on/off switch first, then how dim the screen gets in the
// evening and from what time (those two are greyed out and locked while the switch is off). Click on a row lets you change it with the dial (click again
// = done). While she changes the level, the screen shows that level, so she sees what she is choosing.
// "Natrag" returns to the settings.
#pragma once
#include "app/screens/screen.h"
#include "drivers/text_field.h"

class NightSettingsScreen : public Screen {
 public:
  void enter() override;
  void onEvent(const Input::Event& event) override;
  void update() override;

 private:
  enum Row : uint8_t { kSwitch, kLevel, kStart, kBack, kRowCount };

  void valueText(uint8_t row, char* out, size_t size) const;
  void changeValue(int delta);
  void drawRows();

  TextField title_, hint_;
  TextField label_[kRowCount], value_[kRowCount];
  uint8_t selected_ = 0;
  bool editing_ = false;
  bool dirty_ = true;
};
