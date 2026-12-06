// The little notes ("Volim te", "Imaš ti to!" ...) that sometimes appear on the break screen after a block she
// finished. Plain C++ (no Arduino): the randomness and the time come in as arguments, so the PC tests can
// check the rules. The state (when the last one was shown) is only kept in memory.
//
// Rules: only offered after a counted block. Each time there is a 1 in kOneIn chance (about one every other
// day for 6-8 blocks a day). Never twice within kMinGapSeconds, and if none was shown for kMaxGapSeconds the
// next block always gets one, so it never feels forgotten. Never the same note twice in a row.
#pragma once
#include <stdint.h>

namespace LoveNotes {

constexpr uint32_t kOneIn = 12;
constexpr uint32_t kMinGapSeconds = 20UL * 3600;
constexpr uint32_t kMaxGapSeconds = 72UL * 3600;

// Returns the note to show now, or nullptr for none. `random` is any 32-bit random number;
// nowUnix = 0 (no clock) means no note.
const char* maybeChoose(uint32_t nowUnix, uint32_t random);

// For tests and the simulator.
void reset();
void forceNext();     // the next call to maybeChoose gives a note whatever the rules say

}  // namespace LoveNotes
