# Study Tracker izvoz (PC program)

Reads the study data from the device over USB, saves it on the desktop and opens a statistics page.

**For her:** plug the device into the computer with the USB cable, double-click `Study Tracker izvoz.exe`.
A folder `Study Tracker` appears on the desktop with `statistika.html` (opens by itself in the browser),
`podaci.json` (all blocks, for anything more complicated) and `sigurnosne kopije` (a backup of the raw
device files, one dated folder per export). It only reads, nothing on the device is changed.

**Build (David):** `cargo build --release` in this folder, then copy `target/release/study-export.exe`
and rename it `Study Tracker izvoz.exe`. Tests: `cargo test`. Needs the Rust toolchain only to build;
the exe has no dependencies. Windows is the target, but the code also builds on macOS and Linux.

## How it works
- Firmware side: `software/src/drivers/pc_link.*` answers text commands on the USB serial port
  (HELLO, SUBJECTS, LOG, SAVE; read-only). The program finds the port (USB vendor 0x239A first), checks the
  answer to HELLO, then downloads the subject list (so names always match the firmware), `/sessions.log`
  and `/save.bin`.
- Never open the port at 1200 baud: that reboots the board into its bootloader. The program uses 115200.
- Log records are 12 bytes (start, counted seconds, subject id, crc16); damaged ones are skipped and
  counted. Times are the device's own clock (no time zone), read as UTC so the hours match the clock.
- `src/statistika.html` is a self-contained page; the program replaces the `/*PODACI*/null` marker with
  the data, so it opens with a double-click (no server). A study day starts at 05:00, like on the device.

## Edit mode (David only)
`Uredi podatke.bat` (or `"Study Tracker izvoz.exe" --uredi`), device on the Home screen. It backs up the
device files (`sigurnosne kopije/<date>_prije-uredivanja`), then a text menu: `lista`, `t` (duration),
`p` (subject), `s` (start), `d` (delete), `n` (new block), `spremi`, `izlaz`. Nothing is written until
`spremi` and a yes; then it sends the new log (`PUTLOG`, refused by the device unless every record's
checksum is right and no block/break is running), corrects each subject's totals by the difference
(`ADJUST`), saves (`COMMIT`) and reads the log back to check it equals what was sent.
