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
fn standard_table(doc: &mut DocumentMut, name: &str) -> Result<()> {
    match doc.get(name) {
        None => doc[name] = toml_edit::table(),
        Some(item) if item.is_table() => doc[name].as_table_mut().unwrap().set_implicit(false),
        Some(item) if item.is_inline_table() => {
            let table = item.as_inline_table().unwrap().clone().into_table();
            doc[name] = toml_edit::Item::Table(table);
            doc.as_table_mut()
                .key_mut(name)
                .unwrap()
                .leaf_decor_mut()
                .set_suffix("");
        }
        _ => return Err(format!("Expected a table for {name}").into()),
    }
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
    standard_table(&mut doc, "input")?;
    standard_table(&mut mods, "enabled")?;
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
        // Upgrade only unchanged Focus and horizontal menu defaults. Preserve slot row numbers.
        if choice == "1" {
            let text = fs::read_to_string(&profile)?;
            let before = "INPUT_SPECIAL_ABILITY = CapsLock if INPUT_SPECIAL_ABILITY unless INPUT_SPECIAL_ABILITY\nINPUT_SPECIAL_ABILITY_ACTION = CapsLock unless INPUT_MAP_MENU_OPTION + INPUT_SPECIAL_ABILITY_EXIT\nINPUT_SPECIAL_ABILITY_EXIT = CapsLock if INPUT_SPECIAL_ABILITY unless INPUT_SPECIAL_ABILITY";
            let after = "INPUT_SPECIAL_ABILITY = CapsLock unless INPUT_MAP_MENU_OPTION, F10\nINPUT_SPECIAL_ABILITY_ACTION = CapsLock, F10\nINPUT_SPECIAL_ABILITY_EXIT = CapsLock, F10";
            let updated = text
                .replacen(before, after, 1)
                .replace(
                    "INPUT_GAME_MENU_LEFT = WheelUp\nINPUT_GAME_MENU_LEFT = ArrowLeft\n",
                    "INPUT_GAME_MENU_LEFT = ArrowLeft\nINPUT_GAME_MENU_LEFT = WheelUp\n",
                )
                .replace(
                    "INPUT_GAME_MENU_RIGHT = WheelDown\nINPUT_GAME_MENU_RIGHT = ArrowRight\n",
                    "INPUT_GAME_MENU_RIGHT = ArrowRight\nINPUT_GAME_MENU_RIGHT = WheelDown\n",
                );
            if updated != text {
                let backup_path = root.join("jf-touch.before-2.6.1.txt");
                if !backup_path.exists() {
                    save(&backup_path, text.as_bytes())?;
                }
                save(&profile, updated.as_bytes())?;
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
    println!("Native Input v2.6.1  •  Keybindings\n\nClose PengVIn before continuing.\n\n  1   Install     Use Native Input controls\n  2   Uninstall   Restore previous controls\n  0   Cancel\n\nYour saved profiles and mod files will be kept.\n");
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

#[test]
fn install_and_restore_fresh_and_inline_configs() -> Result<()> {
    for (config, state) in [
        ("", ""),
        (
            "input = { sensitivity = 3, keyboard_mouse = false }",
            "enabled = { other = true }",
        ),
    ] {
        let home = tempfile::tempdir()?;
        let folder = home.path().join("mods/native-input");
        let path = home.path().join(".config/PengVIn/config.toml");
        let toggles = home.path().join("mods/.pengvin/state.toml");
        for dir in [&folder, path.parent().unwrap(), toggles.parent().unwrap()] {
            fs::create_dir_all(dir)?;
        }
        for file in ["libni.so", "mod.toml", "keys.txt"] {
            fs::write(folder.join(file), "# JF_PANEL")?;
        }
        fs::write(&path, config)?;
        fs::write(&toggles, state)?;
        for choice in ["1", "1", "2"] {
            apply(home.path(), &folder, choice)?;
            let text = fs::read_to_string(&path)?;
            assert!(
                text.contains("[input]") && text.lines().any(|l| l.starts_with("key_binds = "))
            );
            let doc = text.parse::<DocumentMut>()?;
            let mods = fs::read_to_string(&toggles)?.parse::<DocumentMut>()?;
            assert!(mods["enabled"].is_table());
            assert_eq!(
                mods["enabled"]["native-input"].as_bool(),
                Some(choice == "1")
            );
            if !config.is_empty() {
                assert_eq!(mods["enabled"]["other"].as_bool(), Some(true));
                assert_eq!(doc["input"]["sensitivity"].as_integer(), Some(3));
                assert_eq!(
                    doc["input"]["keyboard_mouse"].as_bool(),
                    Some(choice == "1")
                );
            }
        }
    }
    Ok(())
}
