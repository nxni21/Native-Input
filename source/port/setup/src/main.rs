use serde_json::{json, Value};
use std::{
    env, fs,
    io::{self, Write},
    path::Path,
};
use toml_edit::{value, DocumentMut};
type Result<T> = std::result::Result<T, Box<dyn std::error::Error>>;
fn save(path: &Path, data: &[u8]) -> Result<()> {
    let mut tmp = tempfile::NamedTempFile::new_in(path.parent().unwrap())?;
    tmp.write_all(data)?;
    tmp.as_file().sync_all()?;
    tmp.persist(path)?;
    Ok(())
}
fn apply(home: &Path, folder: &Path, choice: &str) -> Result<()> {
    let enable = choice != "2";
    let config = home.join(".config/PengVIn");
    let path = config.join("config.toml");
    let root = config.join("native-input");
    let profile = root.join("jf-touch.txt");
    let legacy = root.join("keys.txt");
    let backup = root.join("previous-bindings.json");
    let state = folder.parent().unwrap().join(".pengvin/state.toml");
    if !state.is_file() || !path.is_file() {
        return Err("Select Native Input in Mods and close PengVIn first.".into());
    }
    let lock = fs::File::options()
        .create(true)
        .append(true)
        .open(config.join("config.toml.lock"))?;
    lock.try_lock()?;
    let original = fs::read_to_string(&path)?;
    let old = fs::read_to_string(&state)?;
    let mut doc = original.parse::<DocumentMut>()?;
    let mut mods = old.parse::<DocumentMut>()?;
    let input = doc.get("input");
    let key = input.and_then(|i| i.get("key_binds"));
    let current = match key {
        Some(k) => k.as_str().ok_or("Save inline bindings to a file first.")?,
        None => "built-in",
    }
    .to_owned();
    let keyboard = input
        .and_then(|i| i.get("keyboard_mouse"))
        .and_then(|v| v.as_bool())
        .unwrap_or(true);
    let old_mod = folder.parent().unwrap().join("jf-touch");
    let managed_file = |p: &Path| {
        p == profile
            || p == legacy
            || p == folder.join("keys.txt")
            || p == old_mod.join("keys.txt")
            || (p.parent() == Some(root.as_path())
                && p.file_name()
                    .and_then(|n| n.to_str())
                    .is_some_and(|n| n.starts_with("jf-touch.") && n.ends_with("-test.txt")))
    };
    let managed = managed_file(Path::new(&current));
    fs::create_dir_all(&root)?;
    if enable {
        if !folder.join("libni.so").is_file() || !folder.join("mod.toml").is_file() {
            return Err("Missing mod files.".into());
        }
        if !profile.exists() {
            let seed = fs::read_to_string(if legacy.is_file() {
                legacy.clone()
            } else {
                folder.join("keys.txt")
            })?;
            if !seed.contains("JF_PANEL") {
                return Err("Invalid Native Input profile.".into());
            }
            let mut tmp = tempfile::NamedTempFile::new_in(&root)?;
            tmp.write_all(seed.as_bytes())?;
            tmp.persist_noclobber(&profile)?;
        }
        if !profile.is_file() {
            return Err("Missing Native Input profile.".into());
        }
        // Upgrade the original guarded Focus defaults only. Preserve slot row numbers.
        if choice == "1" {
            let text = fs::read_to_string(&profile)?;
            let before = "INPUT_SPECIAL_ABILITY = CapsLock if INPUT_SPECIAL_ABILITY unless INPUT_SPECIAL_ABILITY\nINPUT_SPECIAL_ABILITY_ACTION = CapsLock unless INPUT_MAP_MENU_OPTION + INPUT_SPECIAL_ABILITY_EXIT\nINPUT_SPECIAL_ABILITY_EXIT = CapsLock if INPUT_SPECIAL_ABILITY unless INPUT_SPECIAL_ABILITY";
            let after = "INPUT_SPECIAL_ABILITY = CapsLock unless INPUT_MAP_MENU_OPTION, F10\nINPUT_SPECIAL_ABILITY_ACTION = CapsLock, F10\nINPUT_SPECIAL_ABILITY_EXIT = CapsLock, F10";
            if text.contains(before) {
                let backup_path = root.join("jf-touch.before-focus.txt");
                if !backup_path.exists() {
                    save(&backup_path, text.as_bytes())?;
                }
                save(&profile, text.replacen(before, after, 1).as_bytes())?;
            }
        }
        if !managed {
            save(
                &backup,
                json!({"key_binds":current,"keyboard_mouse":keyboard})
                    .to_string()
                    .as_bytes(),
            )?;
        }
        doc["input"]["key_binds"] = value(profile.to_str().ok_or("Invalid path")?);
        doc["input"]["keyboard_mouse"] = value(true);
    } else if managed {
        let prev: Value = if backup.try_exists()? {
            serde_json::from_slice(&fs::read(&backup)?)?
        } else {
            Value::Null
        };
        let target = prev["key_binds"]
            .as_str()
            .filter(|s| Path::new(s).is_file() && !managed_file(Path::new(s)))
            .unwrap_or("built-in");
        doc["input"]["key_binds"] = value(target);
        doc["input"]["keyboard_mouse"] = value(prev["keyboard_mouse"].as_bool().unwrap_or(true));
    }
    if mods
        .get("enabled")
        .and_then(|t| t.get("jf-touch"))
        .is_some()
    {
        mods["enabled"]["jf-touch"] = value(false);
    }
    mods["enabled"]["native-input"] = value(enable);
    let new = doc.to_string();
    let toggles = mods.to_string();
    if fs::read_to_string(&path)? != original || fs::read_to_string(&state)? != old {
        return Err("Settings changed. Close PengVIn and retry.".into());
    }
    if new != original {
        save(&root.join("config.before-switch.toml"), original.as_bytes())?;
        save(&path, new.as_bytes())?;
    }
    if toggles != old {
        if let Err(e) = save(&state, toggles.as_bytes()) {
            if new != original {
                save(&path, original.as_bytes())?;
            }
            return Err(e);
        }
    }
    Ok(())
}
fn run() -> Result<()> {
    let home = env::var_os("HOME").ok_or("HOME is missing")?;
    let exe = env::current_exe()?;
    let folder = exe.parent().unwrap();
    if folder.file_name().and_then(|s| s.to_str()) != Some("native-input") {
        return Err("Run from the installed native-input folder.".into());
    }
    println!("Native Input v2.6.0  •  Keybindings\n\nClose PengVIn before continuing.\n\n  1   Install     Use Native Input controls\n  2   Uninstall   Restore previous controls\n  0   Cancel\n\nYour saved profiles and mod files will be kept.\n");
    print!("Choose [1, 2 or 0]  ");
    io::stdout().flush()?;
    let mut line = String::new();
    io::stdin().read_line(&mut line)?;
    if !matches!(line.trim(), "1" | "2") {
        return Ok(());
    }
    apply(Path::new(&home), folder, line.trim())?;
    println!("\nDone. Open PengVIn normally.");
    Ok(())
}
fn main() {
    let result = run();
    if let Err(e) = &result {
        eprintln!("Setup failed. {e}");
    }
    println!("Press Enter to close.");
    let _ = io::stdin().read_line(&mut String::new());
    if result.is_err() {
        std::process::exit(1)
    }
}
