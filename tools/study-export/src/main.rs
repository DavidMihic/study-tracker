// Study tracker export. Double-click it with the device plugged in: it reads the study data over USB,
// saves it in a folder on the desktop (a JSON file plus a backup of the raw files) and opens a statistics
// page in the browser. It only reads: nothing is changed on the device.
mod device;
mod edit;
mod output;

use std::io::{self, BufRead};

fn main() {
    show_unicode_in_console();
    println!("Study Tracker - izvoz podataka");
    println!("------------------------------");

    let code = match run() {
        Ok(()) => 0,
        Err(message) => {
            println!();
            println!("Nije uspjelo: {message}");
            1
        }
    };

    println!();
    println!("Pritisni Enter za zatvaranje.");
    let _ = io::stdin().lock().lines().next();
    std::process::exit(code);
}

fn run() -> Result<(), String> {
    let edit_mode = std::env::args().any(|a| a == "--uredi");
    println!("Tražim uređaj...");
    let mut link = device::connect()?;
    println!("Uređaj pronađen ({}).", link.port_name);

    println!("Čitam podatke...");
    let data = link.read_all()?;
    if edit_mode {
        println!("NAČIN UREĐIVANJA (samo za Davida). Na uređaju mora biti početni zaslon.");
        return edit::run(&mut link, data);
    }
    println!("Pročitano blokova učenja: {}.", data.blocks.len());
    if data.damaged > 0 {
        println!("(Preskočeno oštećenih zapisa: {}.)", data.damaged);
    }

    let folder = output::write_all(&data)?;
    println!("Podaci spremljeni u: {}", folder.display());
    output::open_in_browser(&folder.join("statistika.html"));
    println!("Statistika se otvara u pregledniku.");
    Ok(())
}

// So the Croatian letters show properly in the Windows console window.
fn show_unicode_in_console() {
    #[cfg(windows)]
    {
        let _ = std::process::Command::new("cmd").args(["/C", "chcp 65001 >nul"]).status();
    }
}
