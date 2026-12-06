// The colour palette (RGB565, the format the display uses). Change a colour here, not in the screens.
// Plain C++ (no Arduino), so it can be included anywhere.
//
// Light theme after the designer's tips: cream background, dark-but-not-black text, pastel blue / pink /
// yellow / green for buttons. Palette 1 is the soft one, palette 2 the cooler "professional" one; pick with
// -DSTUDY_PALETTE=2 (the simulator build script reads the PALETTE environment variable).
//
// Two kinds of colour per hue: the pastel (large fills: cards, selection) and its ink (a darker shade of the
// same hue, for text or icons that sit on the cream background or on a pastel fill).
#pragma once
#include <stdint.h>

#ifndef STUDY_PALETTE
#define STUDY_PALETTE 1
#endif

namespace Colors {

// 0xRRGGBB -> RGB565.
constexpr uint16_t rgb(uint32_t hex) {
  return (uint16_t)(((hex >> 8) & 0xF800) | ((hex >> 5) & 0x07E0) | ((hex >> 3) & 0x001F));
}

// Mixes two colours: 0 = all a, 255 = all b. Used for the paler "not selected" card tints.
constexpr uint16_t mix(uint16_t a, uint16_t b, uint8_t amount) {
  const int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  const int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  const int r = ar + (br - ar) * amount / 255;
  const int g = ag + (bg - ag) * amount / 255;
  const int bl = ab + (bb - ab) * amount / 255;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

#if STUDY_PALETTE == 2
// Palette 2: nearly white with a hint of blue, vivid accents.
constexpr uint16_t kBackground = rgb(0xF8F8FC);
constexpr uint16_t kCard       = rgb(0xECEEF8);   // neutral card / row tint
constexpr uint16_t kText       = rgb(0x24243A);
constexpr uint16_t kMuted      = rgb(0x6E6E86);
constexpr uint16_t kDim        = rgb(0xA9AAC2);   // small decorations (list-row arrows)

constexpr uint16_t kBlue   = rgb(0xB9AEFA);   // purple-blue
constexpr uint16_t kPink   = rgb(0xFFA9A3);   // coral
constexpr uint16_t kYellow = rgb(0xF6D177);
constexpr uint16_t kGreen  = rgb(0x9FE0AA);

constexpr uint16_t kBlueInk   = rgb(0x5A43D6);
constexpr uint16_t kPinkInk   = rgb(0xC8453F);
constexpr uint16_t kYellowInk = rgb(0x9A6A00);
constexpr uint16_t kGreenInk  = rgb(0x2F8E44);
#else
// Palette 1: soft. Cream and beige with pastel accents.
constexpr uint16_t kBackground = rgb(0xEBDDBC);
constexpr uint16_t kCard       = rgb(0xDCCBA8);
constexpr uint16_t kText       = rgb(0x2E2A27);
constexpr uint16_t kMuted      = rgb(0x6F665B);
constexpr uint16_t kDim        = rgb(0xA89B86);

constexpr uint16_t kBlue   = rgb(0xB7CBEF);
constexpr uint16_t kPink   = rgb(0xF5BBDA);
constexpr uint16_t kYellow = rgb(0xF7DB6E);
constexpr uint16_t kGreen  = rgb(0xA9BD7F);

constexpr uint16_t kBlueInk   = rgb(0x3D5C9E);
constexpr uint16_t kPinkInk   = rgb(0xB24A82);
constexpr uint16_t kYellowInk = rgb(0x9C7200);
constexpr uint16_t kGreenInk  = rgb(0x4B7132);
#endif

// Roles. Screens use these names.
constexpr uint16_t kAccent    = kBlueInk;     // titles, the big clock and timer
constexpr uint16_t kGood      = kGreenInk;    // "done" things: target reached, switch on, totals
constexpr uint16_t kWarning   = kYellowInk;   // paused, notices (text)
constexpr uint16_t kBad       = rgb(0xC4442F);
constexpr uint16_t kSelection = kBlue;        // the selected list row
constexpr uint16_t kStar      = kYellow;      // favourite star (a fill, so the pastel is right)

// Dark screensaver: the lit room stays calm at night.
constexpr uint16_t kNightBackground = rgb(0x14120F);
constexpr uint16_t kNightText       = rgb(0xD9D0C0);
constexpr uint16_t kNightAccent     = rgb(0xB7CBEF);
constexpr uint16_t kNightTrace      = rgb(0xC8E58F);

}  // namespace Colors
