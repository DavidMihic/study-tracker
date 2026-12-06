# Study Tracker

A small desk gadget for studying: a **soft Pomodoro timer** that never interrupts you, plus a **tracker** that
remembers how long you studied each subject. One dial, one button, a 2" colour screen. The interface is in
Croatian and the subject list is a medical school curriculum.

The idea in one paragraph: a study block counts up. At the target time (25 minutes by default) the device gives
a gentle nudge, but it keeps counting and never stops by itself. The block ends only when you press the dial,
and then a break starts. Everything is saved, so unplugging the device in the middle of a block loses almost
nothing.

> The pictures below are screenshots from the browser simulator in `simulator/`, which runs the real firmware
> compiled to WebAssembly. They are not photos of the device.

| Home | Card menu | Studying |
|---|---|---|
| ![Home](docs/screenshots/home.png) | ![Home menu](docs/screenshots/homeMenu.png) | ![Studying with progress ring](docs/screenshots/studyingMenuRing.png) |

| Pick a subject | Statistics | Evening mode |
|---|---|---|
| ![Subject picker](docs/screenshots/picker.png) | ![Weekly statistics](docs/screenshots/statsWeek.png) | ![Evening mode settings](docs/screenshots/night.png) |

| Target reached | Screensaver |
|---|---|
| ![Target reached](docs/screenshots/targetReached.png) | ![Screensaver](docs/screenshots/screensaver.png) |

## What it does

- **Study blocks** with a count-up timer, pause, a progress ring towards the target and a soft nudge when the
  target is reached. Then a break timer.
- **Subjects**: the whole curriculum is built into the firmware (by year and semester, electives in folders).
  Favourites and the most studied subjects come first.
- **Statistics** on the device: today, this week, earlier weeks, with a bar chart per day. The Home screen
  shows how long you have studied today.
- **Evening mode**: an optional setting that dims the backlight from a chosen time (default 20:00) until the
  study day starts at 05:00, to a chosen level. It never makes the screen brighter than the normal setting.
- **Screensaver** after two minutes of idle: a clock and a heartbeat (ECG) line on a dark background.
- **Power-cut safe**: settings, totals and the running block are saved to flash; the block comes back after a
  power cut. Old forgotten blocks finish themselves.
- **PC program** (`tools/study-export`): plug the device in, double-click, and a folder with a statistics
  web page and the raw data appears on the desktop. There is also an edit mode for fixing a forgotten block.

![Statistics page on the PC (example data)](docs/screenshots/statistika.png)

## Hardware

| Part | Notes |
|---|---|
| Adafruit Feather RP2040 | the only microcontroller board; USB-C powered, no battery |
| 2.0" ST7789 display, 320x240, SPI | backlight pin driven directly by a GPIO with PWM (no transistor) |
| EC11 rotary encoder with push switch | the only input |
| DS3231 real-time clock module | keeps the time and date |
| Active buzzer module | nudge and button feedback |
| Slide switch (EN to GND) | soft power off |

The case is 3D printed (bottom panel with 4 screws into heat-set inserts). The schematic is in `electrical/`
(Altium, with a PDF) and the CAD files are in `hardware/`.

## Repository layout

| Folder | Contents |
|---|---|
| `software/` | the firmware (PlatformIO, C++, arduino-pico), its PC tests and `CLAUDE.md` with the design decisions |
| `simulator/` | the firmware in a web browser (Emscripten), also makes the screenshots |
| `tools/study-export/` | the PC program (Rust): export, statistics page, edit mode |
| `electrical/`, `hardware/` | schematic and 3D models |
| `subjects.json` | the curriculum the subject list was made from |

## Build and flash the firmware

Needs [PlatformIO](https://platformio.org). In `software/`:

```
pio run -e feather            # build
pio run -e feather -t upload  # build and upload
pio test -e native            # logic tests on the PC (no board needed)
pio test -e native_curriculum # tests on the real subject list
```

On some Windows setups the upload step does not find the board by itself; the workaround (a 1200-baud touch
and copying the `.uf2` to the `RPI-RP2` drive) is described in `software/CLAUDE.md`, section 3. Holding BOOTSEL
while plugging in the USB cable also works, then copy `software/.pio/build/feather/firmware.uf2` to the drive.

The curriculum lives in `software/src/data/subjects.cpp`. Each subject has a permanent numeric id that is saved in
flash: add new subjects, but never change or reuse an id.

## The PC program

`tools/study-export` builds to a single small `.exe` (`cargo build --release`, Rust). With the device plugged in,
double-click it: it reads the study data over USB, saves it to `Desktop/Study Tracker/` (a JSON file, a backup of
the raw device files and `statistika.html`) and opens the statistics page in the browser. Details, the USB
protocol and the edit mode are in `tools/study-export/README.md`.

## Browser simulator

`simulator/` compiles the real firmware to WebAssembly so the whole device can be tried in a browser, including
skipping time and simulating a power cut. See `simulator/README.md` for the setup (Emscripten) and
`./build.sh` for the build.

## For contributors (and for Claude Code)

`software/CLAUDE.md` holds the project context and the decisions that were already made, and
`software/.claude/skills/` has notes on the storage format, the UI and the hardware measurements. The code is
written to be read: plain C++ modules without hardware (`data/`, `app/semester`, `app/stats`, `ui/format`) are
covered by the PC tests, and the hardware lives in `drivers/`.
