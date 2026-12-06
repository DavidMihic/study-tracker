#include "ui/icons.h"
#include <math.h>
#include "drivers/display.h"

namespace {

constexpr float kPi = 3.14159265f;

// A line with round ends, `radius` pixels from the centre line to the edge (so radius 2 = 5 px thick).
void roundLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t radius, uint16_t color) {
  Adafruit_ST7789& t = Display::tft();
  const int16_t steps = max(abs(x1 - x0), abs(y1 - y0));
  if (steps == 0) { t.fillCircle(x0, y0, radius, color); return; }
  for (int16_t i = 0; i <= steps; i++) {
    t.fillCircle(x0 + (int32_t)(x1 - x0) * i / steps, y0 + (int32_t)(y1 - y0) * i / steps, radius, color);
  }
}

// A rectangle centred exactly on cx, `half` pixels to each side (so 2 * half + 1 wide), drawn row by row. The
// Adafruit fillRoundRect rounds its left and right corners differently when the width is odd, which made the
// house lopsided. radius 0 = square corners; roundBottom false = only the top corners are rounded.
void symRoundRect(int16_t cx, int16_t top, int16_t half, int16_t height, int16_t radius, bool roundBottom,
                  uint16_t color) {
  for (int16_t row = 0; row < height; row++) {
    const int16_t fromBottom = height - 1 - row;
    int16_t d = -1;                                   // distance from the nearest rounded edge, if any
    if (row < radius) d = row;
    else if (roundBottom && fromBottom < radius) d = fromBottom;
    int16_t inset = 0;
    if (d >= 0) {
      const float dy = radius - d - 0.5f;
      inset = radius - (int16_t)(sqrtf((float)radius * radius - dy * dy) + 0.5f);
    }
    Display::tft().fillRect(cx - half + inset, top + row, 2 * (half - inset) + 1, 1, color);
  }
}

// A triangle with rounded corners: the three corner points are given already pulled in by `r`.
void roundTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t r,
                   uint16_t color) {
  Display::tft().fillTriangle(x0, y0, x1, y1, x2, y2, color);
  roundLine(x0, y0, x1, y1, r, color);
  roundLine(x1, y1, x2, y2, r, color);
  roundLine(x2, y2, x0, y0, r, color);
}

// A rectangle that starts at distance r0 from the centre and ends at r1, pointing in direction `angle`
// (radians), halfWidth wide on each side. Drawn as two triangles.
void spoke(int16_t cx, int16_t cy, float angle, float r0, float r1, float halfWidth, uint16_t color) {
  float ux = cosf(angle), uy = sinf(angle);   // along the spoke
  float px = -uy, py = ux;                    // across it
  int16_t ax = cx + (int16_t)lroundf(ux * r0 + px * halfWidth), ay = cy + (int16_t)lroundf(uy * r0 + py * halfWidth);
  int16_t bx = cx + (int16_t)lroundf(ux * r0 - px * halfWidth), by = cy + (int16_t)lroundf(uy * r0 - py * halfWidth);
  int16_t dx = cx + (int16_t)lroundf(ux * r1 + px * halfWidth), dy = cy + (int16_t)lroundf(uy * r1 + py * halfWidth);
  int16_t ex = cx + (int16_t)lroundf(ux * r1 - px * halfWidth), ey = cy + (int16_t)lroundf(uy * r1 - py * halfWidth);
  Adafruit_ST7789& t = Display::tft();
  t.fillTriangle(ax, ay, bx, by, dx, dy, color);
  t.fillTriangle(bx, by, ex, ey, dx, dy, color);
}

}  // namespace

namespace Icons {

void draw(Icon icon, int16_t cx, int16_t cy, uint16_t color, uint16_t background) {
  Adafruit_ST7789& t = Display::tft();
  switch (icon) {
    case Icon::Play:
      roundTriangle(cx - 6, cy - 10, cx - 6, cy + 10, cx + 10, cy, 3, color);
      break;

    case Icon::Pause:
      t.fillRoundRect(cx - 11, cy - 13, 9, 26, 4, color);
      t.fillRoundRect(cx + 2, cy - 13, 9, 26, 4, color);
      break;

    case Icon::Stop:
      t.fillRoundRect(cx - 12, cy - 12, 24, 24, 7, color);
      break;

    case Icon::Gear:
      // A round body with eight round bumps for teeth and a hole: friendly cog.
      for (int k = 0; k < 8; k++) {
        t.fillCircle(cx + (int16_t)lroundf(cosf(k * kPi / 4) * 11.5f), cy + (int16_t)lroundf(sinf(k * kPi / 4) * 11.5f), 3, color);
      }
      t.fillCircle(cx, cy, 11, color);
      t.fillCircle(cx, cy, 4, background);
      break;

    case Icon::Book:
      t.fillRoundRect(cx - 12, cy - 14, 24, 28, 5, color);         // cover
      t.fillRoundRect(cx - 7, cy - 11, 16, 20, 3, background);     // pages (leaves the spine on the left)
      t.fillRoundRect(cx - 3, cy - 6, 9, 3, 1, color);             // two lines of text
      t.fillRoundRect(cx - 3, cy, 9, 3, 1, color);
      break;

    case Icon::Home: {
      // Everything is centred exactly on cx, so the house is symmetric. Roof: a 45 degree triangle, one pixel
      // wider on each side per row (peak 3 px wide at cy - 12, eaves 29 px wide). Then walls and an arched door.
      for (int i = 0; i < 14; i++) {
        const int half = 1 + i;
        t.fillRect(cx - half, cy - 12 + i, 2 * half + 1, 1, color);
      }
      symRoundRect(cx, cy - 3, 11, 15, 3, true, color);          // walls
      symRoundRect(cx, cy + 4, 3, 10, 3, false, background);     // door
      break;
    }

    case Icon::Check:
      roundLine(cx - 10, cy, cx - 3, cy + 8, 2, color);
      roundLine(cx - 3, cy + 8, cx + 10, cy - 8, 2, color);
      break;

    case Icon::Cross:
      roundLine(cx - 9, cy - 9, cx + 9, cy + 9, 2, color);
      roundLine(cx - 9, cy + 9, cx + 9, cy - 9, 2, color);
      break;

    case Icon::Snowflake:
      // Six arms, each with two pairs of side branches (one near the middle, one near the tip) and a
      // little fork at the end: reads as a crystal, not an asterisk.
      for (int k = 0; k < 6; k++) {
        const float a = k * kPi / 3;
        spoke(cx, cy, a, 0, 15, 0.9f, color);
        const float radii[2] = {6.0f, 10.5f};
        const float lengths[2] = {3.0f, 3.5f};
        for (int j = 0; j < 2; j++) {
          const int16_t bx = cx + (int16_t)lroundf(cosf(a) * radii[j]);
          const int16_t by = cy + (int16_t)lroundf(sinf(a) * radii[j]);
          spoke(bx, by, a + kPi / 4, 0, lengths[j], 0.6f, color);
          spoke(bx, by, a - kPi / 4, 0, lengths[j], 0.6f, color);
        }
      }
      t.fillCircle(cx, cy, 1, color);
      break;

    case Icon::Sun:
      t.fillCircle(cx, cy, 7, color);
      for (int k = 0; k < 8; k++) {
        float a = k * kPi / 4;
        roundLine(cx + (int16_t)lroundf(cosf(a) * 11), cy + (int16_t)lroundf(sinf(a) * 11),
                  cx + (int16_t)lroundf(cosf(a) * 14), cy + (int16_t)lroundf(sinf(a) * 14), 1, color);
      }
      break;

    case Icon::Star: {
      // Five points: outer radius 8, inner 3.5, filled as a fan of triangles from the centre.
      int16_t px[10], py[10];
      for (int k = 0; k < 10; k++) {
        float r = (k % 2 == 0) ? 8.0f : 3.5f;
        float a = -kPi / 2 + k * kPi / 5;
        px[k] = cx + (int16_t)lroundf(cosf(a) * r);
        py[k] = cy + (int16_t)lroundf(sinf(a) * r);
      }
      for (int k = 0; k < 10; k++) t.fillTriangle(cx, cy, px[k], py[k], px[(k + 1) % 10], py[(k + 1) % 10], color);
      break;
    }

    case Icon::Back:
      roundTriangle(cx - 8, cy, cx + 5, cy - 9, cx + 5, cy + 9, 3, color);
      break;

    case Icon::BackSmall:
      roundTriangle(cx - 3, cy, cx + 3, cy - 4, cx + 3, cy + 4, 1, color);
      break;

    case Icon::Chart:
      t.fillRoundRect(cx - 13, cy + 1, 8, 13, 3, color);
      t.fillRoundRect(cx - 4, cy - 6, 8, 20, 3, color);
      t.fillRoundRect(cx + 5, cy - 14, 8, 28, 3, color);
      break;

    case Icon::Return:
      roundLine(cx - 6, cy - 6, cx - 6, cy + 3, 1, color);              // down ...
      roundLine(cx - 6, cy + 3, cx + 3, cy + 3, 1, color);              // ... then right
      roundTriangle(cx + 6, cy + 3, cx + 2, cy - 1, cx + 2, cy + 7, 1, color);   // arrow head
      break;
  }
}

}  // namespace Icons
