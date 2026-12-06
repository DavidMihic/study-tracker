#include "app/love_notes.h"
#include "ui/strings.h"

namespace {

uint32_t lastShownUnix = 0;       // 0 = nothing shown yet since start (the first call starts the clock)
int lastIndex = -1;
bool forced = false;

}  // namespace

namespace LoveNotes {

void reset() { lastShownUnix = 0; lastIndex = -1; forced = false; }
void forceNext() { forced = true; }

const char* maybeChoose(uint32_t nowUnix, uint32_t random) {
  if (nowUnix == 0) return nullptr;
  if (lastShownUnix == 0 && !forced) lastShownUnix = nowUnix;      // starts the "none for days" count now

  bool show = forced;
  if (!show) {
    const uint32_t since = nowUnix >= lastShownUnix ? nowUnix - lastShownUnix : 0;
    if (since >= kMaxGapSeconds) show = true;
    else if (since >= kMinGapSeconds) show = (random % kOneIn) == 0;
  }
  if (!show) return nullptr;
  forced = false;

  // Another note than last time: pick among the others.
  uint32_t pick = (random / kOneIn) % (Strings::kLoveNoteCount - 1);
  if (lastIndex >= 0 && pick >= (uint32_t)lastIndex) pick++;
  lastIndex = (int)pick;
  lastShownUnix = nowUnix;
  return Strings::kLoveNotes[pick];
}

}  // namespace LoveNotes
