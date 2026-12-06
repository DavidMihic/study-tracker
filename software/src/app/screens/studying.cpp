#include "app/screens/studying.h"
#include <math.h>
#include "app/app_state.h"
#include "app/navigation.h"
#include "app/persistence.h"
#include "data/progress.h"
#include "data/session_log.h"
#include "data/subjects.h"
#include "ui/sound.h"
#include "drivers/display.h"
#include "drivers/rtc_clock.h"
#include "ui/colors.h"
#include "ui/format.h"
#include "ui/strings.h"

using Align = TextField::Align;
using Display::Font;
using Icons::Icon;

namespace {
constexpr uint32_t kAlertRepeatMs = 20000;   // the power-cut alert repeats until she touches the device

// The progress ring. Its inner edge (kRingRadius - kDotRadius) must stay clear of the timer and target fields,
// which are narrowed to fit inside it (see enter()), because a field's background fill would wipe the ring.
constexpr int16_t kRingCx = 160, kRingCy = 126;
constexpr int16_t kRingRadius = 72;
constexpr int16_t kDotRadius = 4;
constexpr int kRingDots = 150;              // 25 min / 150 = one dot every 10 s
constexpr float kPi = 3.14159265f;
}

void StudyingScreen::enter() {
  Display::clear(Colors::kBackground);

  subject_.configure(10, 14, 300, 34, Font::Heading, Align::Center, Colors::kText);
  // Timer and target text sit inside the progress ring, so these two fields are narrow (110 and 108 px). The timer field must stay 54 px high: the digits are taller than 46 px and
  // anything outside the field is never erased.
  timer_.configure(105, 91, 110, 54, Font::Clock, Align::Center, Colors::kAccent);
  target_.configure(106, 146, 108, 20, Font::Body, Align::Center, Colors::kMuted);
  hint_.configure(10, 208, 300, 22, Font::Small, Align::Center, Colors::kMuted);

  menu_.close();
  subject_.set(Subjects::at(AppState::session().subjectIndex()).name);
  subject_.restartMarquee(millis());
  if (Persistence::restoredSession()) {     // opened right after a power cut
    alertActive_ = Persistence::restoredWasRunning();
    nextAlertMs_ = millis();
    hint_.set(Strings::kRestoredNotice);
    Persistence::acknowledgeRestored();
  } else {
    hint_.set(Strings::kMenuHint);
  }

  statusDrawn_ = false;
  ringVisible_ = false;
  ringDirty_ = true;
  ringFilled_ = 0;
  redraw_ = true;
}

void StudyingScreen::openMenu() {
  const bool paused = AppState::session().isPaused();
  const CardMenu::Card cards[] = {
    paused ? CardMenu::Card{Icon::Play, Strings::kCardResume} : CardMenu::Card{Icon::Pause, Strings::kCardPause},
    {Icon::Stop, Strings::kCardStop},
    {Icon::Gear, Strings::kCardSettings},
  };
  menu_.open(cards, 3, millis());
}

void StudyingScreen::closeMenu() {
  menu_.close();
  hint_.invalidate();
  hint_.set(Strings::kMenuHint);
  ringDirty_ = true;     // the menu band covered the lower part of the ring
  redraw_ = true;
}

void StudyingScreen::stopStudying() {
  Session& session = AppState::session();
  uint32_t length = session.endStudy(Rtc::now().unixtime());

  AppState::LastBlock& last = AppState::lastBlock();
  last.seconds = length;
  last.counted = Session::isCounted(length);
  if (last.counted) {
    Progress::recordSession(session.subjectIndex(), length);
    SessionLog::append({session.startedUnix(), length, Subjects::at(session.subjectIndex()).id});
  }
  Persistence::saveNow();   // the new total is saved and the running block is cleared

  Sound::pressLong();
  Nav::go(ScreenId::Break);
}

void StudyingScreen::onEvent(const Input::Event& event) {
  alertActive_ = false;   // any touch means she has seen it

  // With the menu closed only a click does anything, and it only opens the menu, so a stray turn or
  // press can never change the session.
  if (!menu_.isOpen()) {
    if (event.type == Input::Event::Type::Click) {
      Sound::press();
      openMenu();
    }
    return;
  }

  if (menu_.onEvent(event, millis()) != CardMenu::Result::Chosen) return;
  Session& session = AppState::session();
  Sound::press();

  switch (menu_.chosen()) {
    case 0:   // pause / resume
      if (session.isPaused()) session.resume(Rtc::now().unixtime());
      else session.pause(Rtc::now().unixtime());
      Persistence::saveNow();
      closeMenu();
      redraw_ = true;
      break;
    case 1:
      stopStudying();
      break;
    case 2:
      AppState::settingsReturn() = ScreenId::Studying;
      Nav::go(ScreenId::Settings);
      break;
  }
}

void StudyingScreen::update() {
  Session& session = AppState::session();
  if (menu_.isOpen() && menu_.update(millis()) == CardMenu::Result::TimedOut) closeMenu();
  subject_.marquee(millis());   // a long subject name slides

  if (alertActive_ && (int32_t)(millis() - nextAlertMs_) >= 0) {
    Sound::powerRestored();                 // silent if she switched this alert off in the settings
    nextAlertMs_ = millis() + kAlertRepeatMs;
  }

  bool tick = Rtc::secondChanged();
  if (tick || redraw_) {
    uint32_t now = Rtc::now().unixtime();

    // The nudge: once, when the target is reached. The timer keeps running.
    if (session.nudgeDue(now)) Sound::nudge();

    Shown state = session.isPaused() ? Shown::Paused
                : session.targetReached(now) ? Shown::Reached : Shown::Running;
    updateRing(state, now);
    if (!statusDrawn_ || state != shown_) drawStatus(state);
    drawTimer();
    redraw_ = false;
  }
}

void StudyingScreen::drawStatus(Shown state) {
  shown_ = state;
  statusDrawn_ = true;
  char text[40];
  switch (state) {
    case Shown::Paused:
      timer_.setColors(Colors::kWarning, Colors::kBackground);
      target_.set(Strings::kPaused, Colors::kWarning, Colors::kBackground);
      break;
    case Shown::Reached:
      timer_.setColors(Colors::kGood, Colors::kBackground);
      target_.set(Strings::kTargetReached, Colors::kGood, Colors::kBackground);
      break;
    case Shown::Running:
      snprintf(text, sizeof text, Strings::kTargetFormat, (unsigned)(AppState::session().targetSeconds() / 60));
      timer_.setColors(Colors::kAccent, Colors::kBackground);
      target_.set(text, Colors::kMuted, Colors::kBackground);
      break;
  }
}

void StudyingScreen::drawTimer() {
  char text[16];
  const uint32_t elapsed = AppState::session().elapsedSeconds(Rtc::now().unixtime());
  if (ringVisible_ && elapsed >= 3600) {
    // A target over an hour: "1:07:03" is wider than the inside of the ring, so show hours and minutes only.
    snprintf(text, sizeof text, "%lu:%02lu", (unsigned long)(elapsed / 3600), (unsigned long)((elapsed / 60) % 60));
  } else {
    Format::elapsed(text, sizeof text, elapsed);
  }
  timer_.set(text);
}

void StudyingScreen::drawRingDots(int from, int to, uint16_t color) {
  for (int i = from; i < to; i++) {
    const float angle = -kPi / 2 + 2 * kPi * i / kRingDots;    // dot 0 at the top, clockwise
    const int16_t x = kRingCx + (int16_t)lroundf(cosf(angle) * kRingRadius);
    const int16_t y = kRingCy + (int16_t)lroundf(sinf(angle) * kRingRadius);
    // While the card menu is open its band (y >= kBandTop) belongs to the menu: never draw into it. The ring is
    // drawn again completely when the menu closes (closeMenu sets ringDirty_), so nothing is lost.
    if (menu_.isOpen() && y + kDotRadius >= CardMenu::kBandTop) continue;
    Display::tft().fillCircle(x, y, kDotRadius, color);
  }
}

// The ring shows how much of the target has passed. It exists only while the target is not reached: at the
// target it is erased and the timer simply keeps counting. Only the newly filled dots are drawn each second.
void StudyingScreen::updateRing(Shown state, uint32_t now) {
  const Session& session = AppState::session();
  if (session.targetReached(now)) {       // also while paused after the target: no ring any more
    if (ringVisible_) {
      drawRingDots(0, kRingDots, Colors::kBackground);
      ringVisible_ = false;
    }
    // Without the ring the timer and the (long) message can use the whole width. Both are redrawn this tick.
    timer_.setBounds(10, 300);
    target_.setBounds(10, 300);
    return;
  }
  const uint32_t target = session.targetSeconds();
  if (target == 0) return;
  int filled = 1 + (int)((uint64_t)session.elapsedSeconds(now) * kRingDots / target);   // the first dot shows at once
  if (filled > kRingDots) filled = kRingDots;
  const uint16_t color = (state == Shown::Paused) ? Colors::kYellow : Colors::kBlue;

  if (!ringVisible_ || ringDirty_ || color != ringColor_ || filled < ringFilled_) {
    // First draw, covered by the menu, colour change, or the target was lengthened: draw everything again.
    drawRingDots(0, kRingDots, Colors::kCard);
    drawRingDots(0, filled, color);
    ringVisible_ = true;
    ringDirty_ = false;
  } else if (filled > ringFilled_) {
    drawRingDots(ringFilled_, filled, color);
  }
  ringFilled_ = filled;
  ringColor_ = color;
}
