// Studying: a count-up timer. At the target time there is one gentle nudge (soft beeps and a colour
// change), then it just keeps counting. Nothing ever stops it except her. A click opens the card menu:
// pause / resume, stop, settings (the menu closes by itself after 15 s and then changes nothing).
#pragma once
#include "app/screens/screen.h"
#include "drivers/text_field.h"
#include "ui/card_menu.h"

class StudyingScreen : public Screen {
 public:
  void enter() override;
  void onEvent(const Input::Event& event) override;
  void update() override;

 private:
  enum class Shown : uint8_t { Running, Paused, Reached };

  void openMenu();
  void closeMenu();
  void stopStudying();
  void drawStatus(Shown state);   // the line under the timer and the timer colour
  void drawTimer();

  // Progress ring around the timer while the block is below its target: a pale track of round dots, filled
  // clockwise from the top. It is removed when the target is reached (the timer keeps counting).
  void updateRing(Shown state, uint32_t now);
  void drawRingDots(int from, int to, uint16_t color);

  TextField subject_, timer_, target_, hint_;
  CardMenu menu_;
  bool redraw_ = true;
  Shown shown_ = Shown::Running;
  bool statusDrawn_ = false;
  bool ringVisible_ = false;
  bool ringDirty_ = true;      // something painted over the ring (the card menu): draw all of it again
  int ringFilled_ = 0;         // how many dots are filled on the screen
  uint16_t ringColor_ = 0;

  // Power came back while the block was running: beep until she touches the device, so the block can
  // never sit paused unnoticed.
  bool alertActive_ = false;
  uint32_t nextAlertMs_ = 0;
};
