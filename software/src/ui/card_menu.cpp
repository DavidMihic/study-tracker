#include "ui/card_menu.h"
#include "config/config.h"
#include "ui/sound.h"
#include "drivers/display.h"
#include "ui/colors.h"

namespace {

constexpr int16_t kCardHeight = 64;
constexpr int16_t kCardTop = CardMenu::kBandTop + 4;
constexpr int16_t kGap = 8;
constexpr int16_t kMaxCardWidth = 96;

// Each card has its own pastel, picked by what it does.
struct Tint { uint16_t fill, ink; };
Tint tintFor(Icons::Icon icon) {
  using I = Icons::Icon;
  switch (icon) {
    case I::Play: case I::Check:               return {Colors::kGreen, Colors::kGreenInk};
    case I::Book: case I::Home: case I::Snowflake: return {Colors::kBlue, Colors::kBlueInk};
    case I::Chart: case I::Pause: case I::Sun: return {Colors::kYellow, Colors::kYellowInk};
    case I::Gear: case I::Stop: case I::Cross: return {Colors::kPink, Colors::kPinkInk};
    default:                                   return {Colors::kCard, Colors::kMuted};
  }
}

}  // namespace

void CardMenu::layout() {
  int16_t room = Config::kScreenWidth - 2 * kGap;
  cardWidth_ = (room - (count_ - 1) * kGap) / count_;
  if (cardWidth_ > kMaxCardWidth) cardWidth_ = kMaxCardWidth;
  int16_t total = count_ * cardWidth_ + (count_ - 1) * kGap;
  left_ = (Config::kScreenWidth - total) / 2;
}

void CardMenu::open(const Card* cards, uint8_t count, uint32_t nowMs, uint8_t selected, uint32_t timeoutMs) {
  if (count > kMaxCards) count = kMaxCards;
  count_ = count;
  for (uint8_t i = 0; i < count_; i++) cards_[i] = cards[i];
  selected_ = (selected < count_) ? selected : 0;
  open_ = true;
  lastInputMs_ = nowMs;
  timeoutMs_ = timeoutMs;

  Display::tft().fillRect(0, kBandTop, Config::kScreenWidth, Config::kScreenHeight - kBandTop,
                          Colors::kBackground);
  layout();
  for (uint8_t i = 0; i < count_; i++) drawCard(i);
}

void CardMenu::close() {
  if (!open_) return;
  open_ = false;
  Display::tft().fillRect(0, kBandTop, Config::kScreenWidth, Config::kScreenHeight - kBandTop,
                          Colors::kBackground);
}

void CardMenu::drawCard(uint8_t index) {
  Adafruit_ST7789& t = Display::tft();
  bool selected = (index == selected_);
  int16_t x = left_ + index * (cardWidth_ + kGap);
  const Tint tint = tintFor(cards_[index].icon);
  // Selected: the full pastel with a dark outline. Not selected: the same pastel, much paler, no outline.
  uint16_t fill = selected ? tint.fill : Colors::mix(tint.fill, Colors::kBackground, 150);
  uint16_t ink = selected ? Colors::kText : tint.ink;

  // The outline is always drawn (in the background colour when not selected) so the card never changes size.
  uint16_t outline = selected ? Colors::kText : Colors::kBackground;
  t.fillRoundRect(x, kCardTop, cardWidth_, kCardHeight, 14, outline);
  t.fillRoundRect(x + 3, kCardTop + 3, cardWidth_ - 6, kCardHeight - 6, 11, fill);

  Icons::draw(cards_[index].icon, x + cardWidth_ / 2, kCardTop + 24, ink, fill);

  const char* label = cards_[index].label;
  int16_t width = Display::textWidth(Display::Font::Small, label);
  int16_t baseline = kCardTop + kCardHeight - 8 + Display::fontDescent(Display::Font::Small);
  Display::drawText(Display::Font::Small, x + (cardWidth_ - width) / 2, baseline, label, ink);
}

CardMenu::Result CardMenu::onEvent(const Input::Event& event, uint32_t nowMs) {
  if (!open_) return Result::None;
  lastInputMs_ = nowMs;

  if (event.type == Input::Event::Type::Turn) {
    int target = (int)selected_ + event.delta;
    if (target >= 0 && target < (int)count_) {
      uint8_t old = selected_;
      selected_ = (uint8_t)target;
      drawCard(old);          // only the two cards that changed
      drawCard(selected_);
      Sound::turn();
    }
    return Result::None;
  }
  if (event.type == Input::Event::Type::Click) return Result::Chosen;
  return Result::None;        // a long press does nothing here
}

CardMenu::Result CardMenu::update(uint32_t nowMs) {
  if (open_ && timeoutMs_ > 0 && nowMs - lastInputMs_ >= timeoutMs_) return Result::TimedOut;
  return Result::None;
}
