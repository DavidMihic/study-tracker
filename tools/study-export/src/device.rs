// The conversation with the device over its USB serial port (see software/src/drivers/pc_link.h).
use std::io::{Read, Write};
use std::time::{Duration, Instant};

const BAUD: u32 = 115200;           // never 1200: opening a port at 1200 baud reboots the board into its bootloader
const ADAFRUIT_VID: u16 = 0x239A;
const RECORD_BYTES: usize = 12;

pub struct Subject {
    pub id: u16,
    pub year: u8,
    pub semesters: u8,
    pub elective: bool,
    pub name: String,
}

#[derive(Clone)]
pub struct Block {
    pub start: u32,       // unix time of the local clock (the device has no time zone)
    pub seconds: u32,
    pub subject_id: u16,
}

pub struct Data {
    pub device_time: u32,
    pub subjects: Vec<Subject>,
    pub blocks: Vec<Block>,
    pub damaged: usize,
    pub raw_log: Vec<u8>,
    pub raw_save: Vec<u8>,
}

pub struct Link {
    port: Box<dyn serialport::SerialPort>,
    pub port_name: String,
    device_time: u32,
}

// Looks at the USB serial ports (Adafruit boards first) and returns the one that answers like the tracker.
pub fn connect() -> Result<Link, String> {
    let mut ports = serialport::available_ports().map_err(|e| format!("Ne mogu pročitati USB portove ({e})."))?;
    ports.sort_by_key(|p| match &p.port_type {
        serialport::SerialPortType::UsbPort(usb) if usb.vid == ADAFRUIT_VID => 0,
        serialport::SerialPortType::UsbPort(_) => 1,
        _ => 2,
    });
    if ports.is_empty() {
        return Err("Uređaj nije pronađen. Provjeri je li USB kabel spojen i uređaj uključen.".into());
    }
    for info in ports {
        if let Some(link) = try_port(&info.port_name) {
            return Ok(link);
        }
    }
    Err("Nijedan od spojenih uređaja ne odgovara kao Study Tracker. \
         Provjeri kabel (mora prenositi podatke, ne samo napajanje) i pokušaj ponovno."
        .into())
}

fn try_port(name: &str) -> Option<Link> {
    let mut port = serialport::new(name, BAUD).timeout(Duration::from_millis(100)).open().ok()?;
    let _ = port.write_data_terminal_ready(true);
    for _ in 0..3 {
        let _ = port.clear(serialport::ClearBuffer::Input);
        if port.write_all(b"HELLO\n").is_err() {
            return None;
        }
        if let Ok(line) = read_line(&mut port, Duration::from_millis(1200)) {
            let parts: Vec<&str> = line.split_whitespace().collect();
            if parts.len() >= 3 && parts[0] == "STUDY" && parts[1] == "1" {
                let time = parts[2].parse().unwrap_or(0);
                return Some(Link { port, port_name: name.to_string(), device_time: time });
            }
        }
    }
    None
}

fn read_line(port: &mut Box<dyn serialport::SerialPort>, limit: Duration) -> Result<String, String> {
    let deadline = Instant::now() + limit;
    let mut bytes = Vec::new();
    let mut byte = [0u8; 1];
    while Instant::now() < deadline {
        match port.read(&mut byte) {
            Ok(1) => {
                if byte[0] == b'\n' {
                    return Ok(String::from_utf8_lossy(&bytes).trim_end_matches('\r').to_string());
                }
                bytes.push(byte[0]);
            }
            _ => {}
        }
    }
    Err("uređaj ne odgovara".into())
}

fn read_exact(port: &mut Box<dyn serialport::SerialPort>, length: usize, limit: Duration) -> Result<Vec<u8>, String> {
    let deadline = Instant::now() + limit;
    let mut bytes = vec![0u8; length];
    let mut got = 0;
    while got < length {
        if Instant::now() > deadline {
            return Err("podaci su stigli nepotpuni".into());
        }
        match port.read(&mut bytes[got..]) {
            Ok(n) => got += n,
            Err(ref e) if e.kind() == std::io::ErrorKind::TimedOut => {}
            Err(e) => return Err(format!("greška pri čitanju ({e})")),
        }
    }
    Ok(bytes)
}

impl Link {
    fn command(&mut self, command: &str) -> Result<(), String> {
        let _ = self.port.clear(serialport::ClearBuffer::Input);
        self.port.write_all(format!("{command}\n").as_bytes()).map_err(|e| format!("greška pri slanju ({e})"))
    }

    fn read_subjects(&mut self) -> Result<Vec<Subject>, String> {
        self.command("SUBJECTS")?;
        let header = read_line(&mut self.port, Duration::from_secs(3))?;
        let count: usize = header.strip_prefix("SUBJECTS ").and_then(|n| n.parse().ok()).ok_or("neočekivan odgovor uređaja")?;
        let mut subjects = Vec::with_capacity(count);
        for _ in 0..count {
            let line = read_line(&mut self.port, Duration::from_secs(3))?;
            let mut parts = line.splitn(5, '|');
            let mut number = || parts.next().and_then(|p| p.parse::<u32>().ok());
            if let (Some(id), Some(year), Some(semesters), Some(elective)) = (number(), number(), number(), number()) {
                let name = parts.next().unwrap_or("").to_string();
                subjects.push(Subject { id: id as u16, year: year as u8, semesters: semesters as u8, elective: elective != 0, name });
            }
        }
        let end = read_line(&mut self.port, Duration::from_secs(3))?;
        if end != "END" {
            return Err("popis predmeta nije potpun".into());
        }
        Ok(subjects)
    }

    // A file sent as "<NAME> <length>\n<bytes>\nEND\n".
    fn read_file(&mut self, name: &str) -> Result<Vec<u8>, String> {
        self.command(name)?;
        let header = read_line(&mut self.port, Duration::from_secs(3))?;
        let length: usize = header.strip_prefix(&format!("{name} ")).and_then(|n| n.parse().ok()).ok_or("neočekivan odgovor uređaja")?;
        let bytes = read_exact(&mut self.port, length, Duration::from_secs(20))?;
        let tail = read_exact(&mut self.port, 5, Duration::from_secs(3))?;
        if tail != b"\nEND\n" {
            return Err("datoteka s uređaja nije potpuna".into());
        }
        Ok(bytes)
    }

    pub fn read_file_public(&mut self, name: &str) -> Result<Vec<u8>, String> {
        self.read_file(name)
    }

    // One command that is answered with a single line: "OK" or "ERROR <reason>".
    fn expect_ok(&mut self, what: &str) -> Result<(), String> {
        let answer = read_line(&mut self.port, Duration::from_secs(8))?;
        match answer.as_str() {
            "OK" => Ok(()),
            "ERROR busy" => Err("Na uređaju mora biti početni zaslon (bez aktivnog bloka učenja ili pauze). Vrati ga na početni zaslon i pokušaj ponovno.".into()),
            other => Err(format!("uređaj je odbio {what} ({other})")),
        }
    }

    pub fn put_log(&mut self, bytes: &[u8]) -> Result<(), String> {
        let _ = self.port.clear(serialport::ClearBuffer::Input);
        self.port.write_all(format!("PUTLOG {}\n", bytes.len()).as_bytes()).map_err(|e| format!("greška pri slanju ({e})"))?;
        self.port.write_all(bytes).map_err(|e| format!("greška pri slanju ({e})"))?;
        self.expect_ok("novi dnevnik")
    }

    pub fn adjust(&mut self, subject: u16, seconds: i64, blocks: i64) -> Result<(), String> {
        self.command(&format!("ADJUST {subject} {seconds} {blocks}"))?;
        self.expect_ok("ispravak zbroja")
    }

    pub fn commit(&mut self) -> Result<(), String> {
        self.command("COMMIT")?;
        self.expect_ok("spremanje")
    }

    pub fn read_all(&mut self) -> Result<Data, String> {
        let subjects = self.read_subjects()?;
        let raw_log = self.read_file("LOG")?;
        let raw_save = self.read_file("SAVE")?;
        let (blocks, damaged) = parse_log(&raw_log);
        Ok(Data { device_time: self.device_time, subjects, blocks, damaged, raw_log, raw_save })
    }
}

// The standard CRC-32; a log record stores its low 16 bits.
fn crc32(bytes: &[u8]) -> u32 {
    let mut crc = 0xFFFF_FFFFu32;
    for &b in bytes {
        crc ^= b as u32;
        for _ in 0..8 {
            crc = (crc >> 1) ^ (0xEDB8_8320 & (0u32.wrapping_sub(crc & 1)));
        }
    }
    !crc
}

// The other direction: blocks to log bytes.
pub fn encode_log(blocks: &[Block]) -> Vec<u8> {
    let mut bytes = Vec::with_capacity(blocks.len() * RECORD_BYTES);
    for b in blocks {
        let mut record = Vec::with_capacity(RECORD_BYTES);
        record.extend_from_slice(&b.start.to_le_bytes());
        record.extend_from_slice(&b.seconds.to_le_bytes());
        record.extend_from_slice(&b.subject_id.to_le_bytes());
        let crc = (crc32(&record) & 0xFFFF) as u16;
        record.extend_from_slice(&crc.to_le_bytes());
        bytes.extend_from_slice(&record);
    }
    bytes
}

// Records are 12 bytes: start(4) seconds(4) subject(2) crc16(2), little-endian. A damaged one is skipped.
// A half record at the end (left by a power cut) is ignored.
pub fn parse_log(bytes: &[u8]) -> (Vec<Block>, usize) {
    let mut blocks = Vec::new();
    let mut damaged = 0;
    for record in bytes.chunks_exact(RECORD_BYTES) {
        let stored = u16::from_le_bytes([record[10], record[11]]);
        if stored != (crc32(&record[..10]) & 0xFFFF) as u16 {
            damaged += 1;
            continue;
        }
        blocks.push(Block {
            start: u32::from_le_bytes([record[0], record[1], record[2], record[3]]),
            seconds: u32::from_le_bytes([record[4], record[5], record[6], record[7]]),
            subject_id: u16::from_le_bytes([record[8], record[9]]),
        });
    }
    (blocks, damaged)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn crc32_known_value() {
        assert_eq!(crc32(b"123456789"), 0xCBF43926);
    }

    #[test]
    fn encoded_blocks_parse_back() {
        let blocks = vec![Block { start: 1_700_000_000, seconds: 1500, subject_id: 106 }, Block { start: 1_700_005_000, seconds: 600, subject_id: 7 }];
        let (parsed, damaged) = parse_log(&encode_log(&blocks));
        assert_eq!(damaged, 0);
        assert_eq!(parsed.len(), 2);
        assert_eq!((parsed[1].start, parsed[1].seconds, parsed[1].subject_id), (1_700_005_000, 600, 7));
    }

    #[test]
    fn parses_a_record_and_skips_a_damaged_one() {
        let mut record = Vec::new();
        record.extend_from_slice(&1_700_000_000u32.to_le_bytes());
        record.extend_from_slice(&1500u32.to_le_bytes());
        record.extend_from_slice(&106u16.to_le_bytes());
        let crc = (crc32(&record) & 0xFFFF) as u16;
        record.extend_from_slice(&crc.to_le_bytes());
        let mut bytes = record.clone();
        let mut bad = record.clone();
        bad[4] ^= 1;
        bytes.extend_from_slice(&bad);
        bytes.extend_from_slice(&[1, 2, 3]);       // a torn tail
        let (blocks, damaged) = parse_log(&bytes);
        assert_eq!(blocks.len(), 1);
        assert_eq!(damaged, 1);
        assert_eq!((blocks[0].start, blocks[0].seconds, blocks[0].subject_id), (1_700_000_000, 1500, 106));
    }
}
