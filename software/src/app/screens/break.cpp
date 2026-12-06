#include "app/screens/break.h"
#include "app/app_state.h"
#include "app/love_notes.h"
#include "app/navigation.h"
#include "app/persistence.h"
#include "data/progress.h"
#include "ui/sound.h"
#include "drivers/display.h"
#include "drivers/rtc_clock.h"
#include "ui/colors.h"
#include "ui/format.h"
#include "ui/strings.h"

using Align = TextField::Align;
using Display::Font;
using Icons::Icon;

void BreakScreen::enter() {
  Display::clear(Colors::kBackground);

  title_.configure(10, 14, 300, 34, Font::Heading, Align::Center, Colors::kText);
  timer_.configure(10, 70, 300, 54, Font::Clock, Align::Center, Colors::kAccent);
  lastBlock_.configure(10, 134, 300, 26, Font::Body, Align::Center, Colors::kGood);
  hint_.configure(10, 208, 300, 22, Font::Small, Align::Center, Colors::kMuted);
  note_.configure(10, 172, 300, 28, Font::Body, Align::Center, Colors::kPinkInk);

  menu_.close();
  title_.set(Strings::kBreak);
  hint_.set(Strings::kMenuHint);

  const AppState::LastBlock& last = AppState::lastBlock();
  char text[48];
  if (last.counted) {
    char duration[24];
    Format::duration(duration, sizeof duration, last.seconds);
    snprintf(text, sizeof text, Strings::kLastBlockFormat, duration);
    lastBlock_.set(text, Colors::kGood, Colors::kBackground);
    // Only after a block that counted: now and then a little note instead of nothing.
    noteText_ = LoveNotes::maybeChoose(Rtc::isAvailable() ? Rtc::now().unixtime() : 0, ((uint32_t)millis() + Rtc::now().unixtime()) * 2654435761u);
  } else {
    lastBlock_.set(Strings::kBlockNotCounted, Colors::kMuted, Colors::kBackground);
    noteText_ = nullptr;
  }
  drawNote();
  redraw_ = true;
}

void BreakScreen::drawNote() {
  note_.invalidate();
  if (noteText_) note_.set(noteText_, Colors::kPinkInk, Colors::kBackground);
}

void BreakScreen::closeMenu() {
  menu_.close();
  hint_.invalidate();
  hint_.set(Strings::kMenuHint);
  drawNote();                  // the menu covered it
}

void BreakScreen::onEvent(const Input::Event& event) {
  Session& session = AppState::session();

  if (!menu_.isOpen()) {
    if (event.type == Input::Event::Type::Click) {
      Sound::press();
      const CardMenu::Card cards[] = {
        {Icon::Play, Strings::kCardNewBlock},
        {Icon::Home, Strings::kCardHome},
      };
      menu_.open(cards, 2, millis());
    }
    return;
  }

  if (menu_.onEvent(event, millis()) != CardMenu::Result::Chosen) return;
  Sound::press();

  if (menu_.chosen() == 0) {   // another block on the same subject
    uint32_t target = (uint32_t)Progress::targetMinutes() * 60;
    size_t subject = session.subjectIndex();
    session.endBreak();
    session.startStudy(Rtc::now().unixtime(), subject, target);
    Persistence::saveNow();
    Nav::go(ScreenId::Studying);
  } else {
    session.endBreak();
    Nav::go(ScreenId::Home);
  }
}

void BreakScreen::update() {
  if (menu_.isOpen() && menu_.update(millis()) == CardMenu::Result::TimedOut) closeMenu();

  if (Rtc::secondChanged() || redraw_) {
    char text[16];
    Format::elapsed(text, sizeof text, AppState::session().elapsedSeconds(Rtc::now().unixtime()));
    timer_.set(text);
    redraw_ = false;
  }
}
