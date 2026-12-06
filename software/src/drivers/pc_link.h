// Talks to the "Study Tracker" PC program over the USB cable (the same USB serial port the board always has).
// The PC asks, the device answers; it never sends anything by itself. Text commands, one per line:
//   HELLO     -> "STUDY 1 <unix time or 0>"            (is this the study tracker? protocol version, clock)
//   SUBJECTS  -> "SUBJECTS <n>", n lines "id|year|semesters|elective|name", "END"
//   LOG       -> "LOG <bytes>", a newline, the raw /sessions.log bytes, a newline, "END"
//   SAVE      -> "SAVE <bytes>", a newline, the raw /save.bin bytes, a newline, "END"
// Both files check themselves (a CRC in every log record and in the save file), so the PC verifies them.
// Editing (the PC program's edit mode, only while the device is idle on Home; each answers "OK" or "ERROR ..."):
//   PUTLOG <bytes> + raw bytes   replaces the whole session log (refused unless every record is undamaged)
//   ADJUST <id> <seconds> <blocks>  corrects a subject's totals by a difference
//   COMMIT                       saves the totals to flash
// The PC program backs up both files before it edits anything.
#pragma once

namespace PcLink {

// Call every loop(). Does nothing unless the PC has sent something.
void update();

}  // namespace PcLink
