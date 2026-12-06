// Edit mode (for David, not for her): fix study blocks on the device, for instance one she forgot to end.
// Started with `--uredi`. It backs up the device's files first, lets you change / delete / add blocks in a
// small text menu, and only on "spremi" writes the new session log to the device and corrects the subject
// totals by the difference. Nothing is written before that.
use crate::device::{self, Block, Data, Link};
use crate::output;
use std::io::{self, Write};

#[derive(Clone)]
struct Entry {
    number: usize,          // the number shown in the list (stays the same while editing)
    block: Block,
    original: bool,         // was in the device log at the start
}

pub fn run(link: &mut Link, data: Data) -> Result<(), String> {
    let backup = output::backup_raw(&data, "prije-uredivanja")?;
    println!("Sigurnosna kopija je spremljena u: {}", backup.display());
    println!();

    let mut entries: Vec<Entry> = data
        .blocks
        .iter()
        .enumerate()
        .map(|(i, b)| Entry { number: i + 1, block: b.clone(), original: true })
        .collect();
    let mut next_number = entries.len() + 1;
    let mut changed = false;
    let mut shown = 20usize;

    help();
    list(&entries, &data, shown);
    loop {
        let line = ask("> ");
        let words: Vec<&str> = line.split_whitespace().collect();
        let Some(&command) = words.first() else { continue };
        match command {
            "pomoc" | "?" => help(),
            "lista" => {
                shown = words.get(1).and_then(|n| n.parse().ok()).unwrap_or(20);
                list(&entries, &data, shown);
            }
            "d" => {
                let Some(at) = pick(&entries, words.get(1)) else { continue };
                let gone = entries.remove(at);
                println!("Obrisan blok {}.", describe(&gone, &data));
                changed = true;
            }
            "t" => {
                let Some(at) = pick(&entries, words.get(1)) else { continue };
                let minutes = match words.get(2).and_then(|m| m.parse::<u32>().ok()) {
                    Some(m) => m,
                    None => match ask("Novo trajanje u minutama: ").trim().parse::<u32>() {
                        Ok(m) => m,
                        Err(_) => { println!("To nije broj."); continue }
                    },
                };
                if minutes == 0 || minutes > 12 * 60 { println!("Trajanje mora biti između 1 minute i 12 sati."); continue }
                entries[at].block.seconds = minutes * 60;
                println!("Promijenjeno: {}", describe(&entries[at], &data));
                changed = true;
            }
            "p" => {
                let Some(at) = pick(&entries, words.get(1)) else { continue };
                let Some(id) = choose_subject(&data) else { continue };
                entries[at].block.subject_id = id;
                println!("Promijenjeno: {}", describe(&entries[at], &data));
                changed = true;
            }
            "s" => {
                let Some(at) = pick(&entries, words.get(1)) else { continue };
                let Some(start) = ask_time() else { continue };
                entries[at].block.start = start;
                println!("Promijenjeno: {}", describe(&entries[at], &data));
                changed = true;
            }
            "n" => {
                let Some(start) = ask_time() else { continue };
                let Ok(minutes) = ask("Trajanje u minutama: ").trim().parse::<u32>() else { println!("To nije broj."); continue };
                if minutes == 0 || minutes > 12 * 60 { println!("Trajanje mora biti između 1 minute i 12 sati."); continue }
                let Some(id) = choose_subject(&data) else { continue };
                let entry = Entry { number: next_number, block: Block { start, seconds: minutes * 60, subject_id: id }, original: false };
                next_number += 1;
                println!("Dodano: {}", describe(&entry, &data));
                entries.push(entry);
                changed = true;
            }
            "spremi" => {
                if !changed { println!("Nema promjena za spremanje."); continue }
                if save(link, &data, &entries)? {
                    return Ok(());
                }
            }
            "izlaz" => {
                if changed && !yes("Promjene nisu spremljene. Izaći bez spremanja?") { continue }
                println!("Ništa nije promijenjeno na uređaju.");
                return Ok(());
            }
            _ => println!("Nepoznata naredba. Upiši ? za popis naredbi."),
        }
    }
}

fn help() {
    println!("Naredbe (broj je broj bloka iz popisa):");
    println!("  lista [n]      prikaži zadnjih n blokova (zadano 20)");
    println!("  t broj [min]   promijeni trajanje bloka");
    println!("  p broj         promijeni predmet bloka");
    println!("  s broj         promijeni početak bloka");
    println!("  d broj         obriši blok");
    println!("  n              dodaj novi blok");
    println!("  spremi         zapiši promjene na uređaj");
    println!("  izlaz          izađi bez spremanja");
    println!();
}

fn subject_name(data: &Data, id: u16) -> String {
    data.subjects.iter().find(|s| s.id == id).map(|s| s.name.clone()).unwrap_or_else(|| format!("predmet {id}"))
}

fn describe(entry: &Entry, data: &Data) -> String {
    format!(
        "#{} {} | {} | {} min",
        entry.number,
        format_time(entry.block.start),
        subject_name(data, entry.block.subject_id),
        (entry.block.seconds + 30) / 60
    )
}

fn list(entries: &[Entry], data: &Data, count: usize) {
    if entries.is_empty() {
        println!("Dnevnik učenja je prazan.");
        return;
    }
    let mut order: Vec<&Entry> = entries.iter().collect();
    order.sort_by_key(|e| std::cmp::Reverse(e.block.start));
    for entry in order.into_iter().take(count) {
        println!("  {}{}", describe(entry, data), if entry.original { "" } else { "  (novo)" });
    }
    println!();
}

fn pick(entries: &[Entry], word: Option<&&str>) -> Option<usize> {
    let number: usize = match word.and_then(|w| w.trim_start_matches('#').parse().ok()) {
        Some(n) => n,
        None => { println!("Upiši broj bloka, npr. 'd 12'."); return None }
    };
    let at = entries.iter().position(|e| e.number == number);
    if at.is_none() { println!("Blok {number} ne postoji (možda je obrisan)."); }
    at
}

fn choose_subject(data: &Data) -> Option<u16> {
    loop {
        let query = ask("Dio imena predmeta (prazno = odustani): ");
        let query = query.trim().to_lowercase();
        if query.is_empty() { return None }
        let found: Vec<_> = data.subjects.iter().filter(|s| s.name.to_lowercase().contains(&query)).take(9).collect();
        if found.is_empty() { println!("Nema takvog predmeta."); continue }
        for (i, s) in found.iter().enumerate() { println!("  {}  {}", i + 1, s.name); }
        let answer = ask("Broj predmeta (prazno = pretraži ponovno): ");
        if let Ok(n) = answer.trim().parse::<usize>() {
            if n >= 1 && n <= found.len() { return Some(found[n - 1].id) }
        }
    }
}

fn ask_time() -> Option<u32> {
    let answer = ask("Datum i vrijeme početka (npr. 5.12.2026 18:30): ");
    let parsed = parse_time(answer.trim());
    if parsed.is_none() { println!("Ne razumijem to. Format: 5.12.2026 18:30"); }
    parsed
}

// Shows the changes and, after a yes, writes them. Returns Ok(true) when everything was written.
fn save(link: &mut Link, data: &Data, entries: &[Entry]) -> Result<bool, String> {
    let mut sorted: Vec<Block> = entries.iter().map(|e| e.block.clone()).collect();
    sorted.sort_by_key(|b| (b.start, b.subject_id));

    // What changes in each subject's totals: new blocks minus old blocks.
    let mut deltas: Vec<(u16, i64, i64)> = Vec::new();
    let mut add = |id: u16, seconds: i64, blocks: i64| {
        match deltas.iter_mut().find(|d| d.0 == id) {
            Some(d) => { d.1 += seconds; d.2 += blocks; }
            None => deltas.push((id, seconds, blocks)),
        }
    };
    for b in &data.blocks { add(b.subject_id, -(b.seconds as i64), -1); }
    for b in &sorted { add(b.subject_id, b.seconds as i64, 1); }
    deltas.retain(|d| d.1 != 0 || d.2 != 0);

    println!();
    println!("Blokova prije: {}, poslije: {}.", data.blocks.len(), sorted.len());
    for (id, seconds, blocks) in &deltas {
        println!("  {}: {:+} min, {:+} blokova", subject_name(data, *id), seconds / 60, blocks);
    }
    if !yes("Zapisati promjene na uređaj?") { return Ok(false) }

    let bytes = device::encode_log(&sorted);
    link.put_log(&bytes)?;
    for (id, seconds, blocks) in &deltas {
        link.adjust(*id, *seconds, *blocks)?;
    }
    link.commit()?;

    // Read it back: the device must hold exactly what was sent.
    let check = link.read_file_public("LOG")?;
    if check != bytes {
        return Err("Provjera nakon zapisivanja nije prošla: dnevnik na uređaju se razlikuje od poslanog. \
                    Sigurnosna kopija je u mapi 'sigurnosne kopije'.".into());
    }
    println!("Gotovo. Promjene su zapisane na uređaj i provjerene.");
    Ok(true)
}

fn ask(prompt: &str) -> String {
    print!("{prompt}");
    let _ = io::stdout().flush();
    let mut line = String::new();
    let _ = io::stdin().read_line(&mut line);
    line.trim_end().to_string()
}

fn yes(question: &str) -> bool {
    let answer = ask(&format!("{question} (d/n) "));
    matches!(answer.trim().to_lowercase().as_str(), "d" | "da" | "y" | "yes")
}

// ---- time of the device's clock <-> text (no time zone: the clock is used as it reads) ----

fn days_from_civil(y: i64, m: i64, d: i64) -> i64 {
    let y = if m <= 2 { y - 1 } else { y };
    let era = y.div_euclid(400);
    let yoe = y.rem_euclid(400);
    let mp = (m + 9) % 12;
    let doy = (153 * mp + 2) / 5 + d - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146097 + doe - 719468
}

pub fn parse_time(text: &str) -> Option<u32> {
    let text = text.replace('.', " ").replace(':', " ");
    let numbers: Vec<i64> = text.split_whitespace().filter_map(|p| p.parse().ok()).collect();
    if numbers.len() != 5 { return None }
    let (d, m, y, h, min) = (numbers[0], numbers[1], numbers[2], numbers[3], numbers[4]);
    if !(1..=31).contains(&d) || !(1..=12).contains(&m) || !(2020..=2100).contains(&y) || !(0..24).contains(&h) || !(0..60).contains(&min) {
        return None;
    }
    let unix = days_from_civil(y, m, d) * 86400 + h * 3600 + min * 60;
    u32::try_from(unix).ok()
}

pub fn format_time(unix: u32) -> String {
    let stamp = output::stamp(unix);               // 2026-12-06_15-24-46
    let (date, time) = stamp.split_once('_').unwrap_or((&stamp, ""));
    let mut d = date.split('-');
    let (y, m, day) = (d.next().unwrap_or(""), d.next().unwrap_or(""), d.next().unwrap_or(""));
    let mut t = time.split('-');
    format!("{}. {}. {} {}:{}", day.trim_start_matches('0'), m.trim_start_matches('0'), y, t.next().unwrap_or(""), t.next().unwrap_or(""))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn time_round_trips() {
        let unix = parse_time("6.12.2026 15:24").unwrap();
        assert_eq!(unix, 1_796_570_640);
        assert_eq!(format_time(unix), "6. 12. 2026 15:24");
        assert_eq!(parse_time("6. 12. 2026. 15:24"), Some(unix));
    }

    #[test]
    fn bad_times_are_refused() {
        assert_eq!(parse_time("31.13.2026 10:00"), None);
        assert_eq!(parse_time("5.12.2026"), None);
        assert_eq!(parse_time("5.12.2026 25:00"), None);
    }
}
