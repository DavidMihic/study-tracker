// Writes the exported data: <Desktop>\Study Tracker\podaci.json, statistika.html and a backup of the raw
// device files in a dated folder. Opens the statistics page in the browser.
use crate::device::Data;
use std::fs;
use std::path::{Path, PathBuf};

const PAGE: &str = include_str!("statistika.html");

pub fn write_all(data: &Data) -> Result<PathBuf, String> {
    let desktop = dirs::desktop_dir().or_else(dirs::home_dir).ok_or("ne mogu pronaći radnu površinu")?;
    let folder = desktop.join("Study Tracker");
    fs::create_dir_all(&folder).map_err(|e| format!("ne mogu napraviti mapu {} ({e})", folder.display()))?;

    // A backup of the raw files every time, so an export can never lose anything.
    let backup = folder.join("sigurnosne kopije").join(stamp(data.device_time));
    fs::create_dir_all(&backup).map_err(|e| format!("ne mogu napraviti mapu za kopiju ({e})"))?;
    write(&backup.join("sessions.log"), &data.raw_log)?;
    write(&backup.join("save.bin"), &data.raw_save)?;

    let json = to_json(data);
    write(&folder.join("podaci.json"), json.as_bytes())?;
    // The page carries its own copy of the data, so it opens with a double-click (no server needed).
    // "</" is escaped so the data can never end the script tag early.
    let page = PAGE.replace("/*PODACI*/null", &json.replace("</", "<\\/"));
    write(&folder.join("statistika.html"), page.as_bytes())?;
    Ok(folder)
}

// A copy of the device's raw files in a dated folder (every export and every edit makes one).
pub fn backup_raw(data: &Data, label: &str) -> Result<PathBuf, String> {
    let desktop = dirs::desktop_dir().or_else(dirs::home_dir).ok_or("ne mogu pronaći radnu površinu")?;
    let name = if label.is_empty() { stamp(data.device_time) } else { format!("{}_{}", stamp(data.device_time), label) };
    let backup = desktop.join("Study Tracker").join("sigurnosne kopije").join(name);
    fs::create_dir_all(&backup).map_err(|e| format!("ne mogu napraviti mapu za kopiju ({e})"))?;
    write(&backup.join("sessions.log"), &data.raw_log)?;
    write(&backup.join("save.bin"), &data.raw_save)?;
    Ok(backup)
}

fn write(path: &Path, bytes: &[u8]) -> Result<(), String> {
    fs::write(path, bytes).map_err(|e| format!("ne mogu spremiti {} ({e})", path.display()))
}

pub fn open_in_browser(path: &Path) {
    #[cfg(windows)]
    let _ = std::process::Command::new("cmd").arg("/C").arg("start").arg("").arg(path).spawn();
    #[cfg(target_os = "macos")]
    let _ = std::process::Command::new("open").arg(path).spawn();
    #[cfg(all(unix, not(target_os = "macos")))]
    let _ = std::process::Command::new("xdg-open").arg(path).spawn();
}

fn json_string(text: &str) -> String {
    let mut out = String::from("\"");
    for c in text.chars() {
        match c {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            c if (c as u32) < 0x20 => out.push_str(&format!("\\u{:04x}", c as u32)),
            c => out.push(c),
        }
    }
    out.push('"');
    out
}

// Times are unix seconds of the device's own clock (local time, no time zone): the page reads them as UTC
// so the hours shown are the hours on the clock.
fn to_json(data: &Data) -> String {
    let mut s = String::new();
    s.push_str(&format!("{{\"exportedAt\":{},\"damagedRecords\":{},\"subjects\":[", data.device_time, data.damaged));
    for (i, subject) in data.subjects.iter().enumerate() {
        if i > 0 {
            s.push(',');
        }
        s.push_str(&format!(
            "{{\"id\":{},\"year\":{},\"semesters\":{},\"elective\":{},\"name\":{}}}",
            subject.id, subject.year, subject.semesters, subject.elective, json_string(&subject.name)
        ));
    }
    s.push_str("],\"blocks\":[");
    for (i, block) in data.blocks.iter().enumerate() {
        if i > 0 {
            s.push(',');
        }
        s.push_str(&format!("{{\"start\":{},\"seconds\":{},\"subject\":{}}}", block.start, block.seconds, block.subject_id));
    }
    s.push_str("]}");
    s
}

// "2026-12-06_18-42-10" from the device clock (days to civil date: Howard Hinnant's algorithm).
pub fn stamp(unix: u32) -> String {
    if unix == 0 {
        return "bez-sata".into();
    }
    let days = (unix / 86400) as i64;
    let secs = unix % 86400;
    let z = days + 719468;
    let era = z.div_euclid(146097);
    let doe = z.rem_euclid(146097);
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let day = doy - (153 * mp + 2) / 5 + 1;
    let month = if mp < 10 { mp + 3 } else { mp - 9 };
    let year = yoe + era * 400 + if month <= 2 { 1 } else { 0 };
    format!("{year:04}-{month:02}-{day:02}_{:02}-{:02}-{:02}", secs / 3600, secs % 3600 / 60, secs % 60)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn stamp_matches_a_known_date() {
        assert_eq!(stamp(1_796_570_686), "2026-12-06_15-24-46");
    }

    #[test]
    fn json_strings_are_escaped() {
        assert_eq!(json_string("a\"b\\c"), "\"a\\\"b\\\\c\"");
    }
}
