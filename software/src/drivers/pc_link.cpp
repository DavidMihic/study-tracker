#include "drivers/pc_link.h"
#include <Arduino.h>
#include <vector>
#include "app/app_state.h"
#include "app/persistence.h"
#include "data/progress.h"
#include "data/save_format.h"
#include "data/subjects.h"
#include "drivers/flash_store.h"
#include "drivers/rtc_clock.h"

namespace {

constexpr int kProtocolVersion = 1;
char line[48];
size_t lineLength = 0;

void sendHello() {
  Serial.printf("STUDY %d %lu\n", kProtocolVersion, Rtc::isAvailable() ? (unsigned long)Rtc::now().unixtime() : 0UL);
}

void sendSubjects() {
  Serial.printf("SUBJECTS %u\n", (unsigned)Subjects::count());
  for (size_t i = 0; i < Subjects::count(); i++) {
    const Subjects::Subject& s = Subjects::at(i);
    Serial.printf("%u|%u|%u|%u|%s\n", (unsigned)s.id, (unsigned)s.year, (unsigned)s.semesters, s.elective ? 1u : 0u, s.name);
  }
  Serial.println("END");
}

void sendLog() {
  SessionLog::Backend* log = FlashStore::logBackend();
  const size_t size = log->size();
  Serial.printf("LOG %u\n", (unsigned)size);
  uint8_t chunk[256];
  for (size_t offset = 0; offset < size;) {
    size_t n = log->read(offset, chunk, sizeof chunk);
    if (n == 0) break;                       // a read error: the PC sees the file is short and says so
    Serial.write(chunk, n);
    offset += n;
  }
  Serial.print("\nEND\n");
}

void sendSave() {
  static uint8_t buffer[SaveFormat::kMaxBytes];
  const size_t n = FlashStore::backend()->read(buffer, sizeof buffer);
  Serial.printf("SAVE %u\n", (unsigned)n);
  Serial.write(buffer, n);
  Serial.print("\nEND\n");
}

// ---- editing (David's PC program). Only while no study block or break is on screen.
constexpr size_t kMaxLogBytes = 128 * 1024;    // about 10 000 blocks, nearly 10 years of study

bool idle() { return AppState::session().phase() == Session::Phase::Idle; }

// "PUTLOG <bytes>" and then that many raw bytes: replaces the whole session log (checked first).
void receiveLog(size_t length) {
  if (!idle()) { Serial.println("ERROR busy"); return; }
  if (length > kMaxLogBytes || length % SessionLog::kRecordBytes != 0) { Serial.println("ERROR size"); return; }
  std::vector<uint8_t> bytes(length);
  Serial.setTimeout(5000);
  if (Serial.readBytes((char*)bytes.data(), length) != length) { Serial.println("ERROR incomplete"); return; }
  if (!SessionLog::isValidLog(bytes.data(), length)) { Serial.println("ERROR damaged"); return; }
  Serial.println(SessionLog::replaceAll(bytes.data(), length) ? "OK" : "ERROR write");
}

// "ADJUST <subject id> <seconds> <blocks>": corrects the totals of a subject by a difference.
void adjust(const char* arguments) {
  unsigned id = 0;
  long seconds = 0, sessions = 0;
  if (sscanf(arguments, "%u %ld %ld", &id, &seconds, &sessions) != 3) { Serial.println("ERROR arguments"); return; }
  if (!idle()) { Serial.println("ERROR busy"); return; }
  const int index = Subjects::indexOfId((uint16_t)id);
  if (index < 0) { Serial.println("ERROR subject"); return; }
  Progress::adjustStats((size_t)index, (int32_t)seconds, (int32_t)sessions);
  Serial.println("OK");
}

void handle(const char* command) {
  unsigned long length = 0;
  if (sscanf(command, "PUTLOG %lu", &length) == 1) receiveLog((size_t)length);
  else if (!strncmp(command, "ADJUST ", 7)) adjust(command + 7);
  else if (!strcmp(command, "COMMIT")) { Persistence::saveNow(); Serial.println("OK"); }
  else if (!strcmp(command, "HELLO")) sendHello();
  else if (!strcmp(command, "SUBJECTS")) sendSubjects();
  else if (!strcmp(command, "LOG")) sendLog();
  else if (!strcmp(command, "SAVE")) sendSave();
  else Serial.println("ERROR unknown command");
}

}  // namespace

namespace PcLink {

void update() {
  while (Serial.available() > 0) {
    const int c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      line[lineLength] = 0;
      lineLength = 0;
      handle(line);
    } else if (lineLength < sizeof line - 1) {
      line[lineLength++] = (char)c;
    } else {
      lineLength = 0;                        // far too long to be a command: start over
    }
  }
}

}  // namespace PcLink
