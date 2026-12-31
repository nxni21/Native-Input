# Native Input 2.6.3

## !IMPORTANT!

**Close the game and PengVIn completely before switching keybindings.** The Mods checkbox leaves the selected key file in place. Use **Native Input Setup** to switch both together. Keep your current key file and saved profiles when updating.

> [!WARNING]
> Keep **Enter / Exit vehicle / Slim Jim** and **Drop carried item** on separate keys. Sharing a key can make you smash a window when you try to enter a vehicle with loot.
>
> F2 warns about this pair and about assigning five or more actions to one key or mouse button. Press **Esc** to cancel or **Enter** to assign anyway. Select a key in F2 to see what shares it.

**Updating from 2.6.2** — Primary storage prompts now follow **Context action / Interact**. Dropping an extra loot bag follows **Drop carried item**. Check both in F2 if you customized those prompts. Restart the game if F2 reports pending changes.

If F2 says your profile does not match after installing 2.6.0, close PengVIn and run **1 — Install** with the current setup tool. It repairs the settings format without resetting your saved slots.

## Install or uninstall keybindings

1. Open `~/.local/share/PengVIn/mods/native-input/` in your file manager. If you set `XDG_DATA_HOME`, start in that folder instead of `~/.local/share`. Press **Ctrl+H** to show hidden folders.
2. Double-click **Native Input Setup** (`native-input.desktop`). Choose **Allow Launching** if prompted.
3. Type a number and press **Enter**.

| Choice | What happens |
| --- | --- |
| **1 — Install** | Enables Native Input and keyboard and mouse support, then selects your Native Input bindings. |
| **2 — Uninstall** | Disables Native Input and restores your previous key file, or PengVIn’s built-in controls if that file is unavailable. Your saved bindings and profiles stay on disk. |
| **0 — Cancel** | Exits without changing anything. |

When you see **Done. Open PengVIn normally.**, press **Enter** to close the terminal. You can launch PengVIn normally from then on. Run Setup again only when switching controls.

**Choose 2 before removing the mod from PengVIn.** If the mod is already gone, select **Built-in** or your previous key file in PengVIn and restart.

If the shortcut won’t open or you use a custom mods folder, open a terminal inside the installed `native-input` folder and run

```sh
chmod +x native-input-setup
./native-input-setup
```

## About Native Input

**Author** — nxni21

**Platform** — Linux x86-64 · PengVIn 0.3.3 · Mod ABI 1.6 · Cairo

Native Input adds an in-game keyboard and mouse editor to GTA VI on PengVIn. Press **F2** to remap controls, save layouts and adjust mouse behavior for the phone, map, vehicles and gym. **Ctrl+F2** opens the editor if you change the shortcut.

Setup uses `~/.config/PengVIn/native-input/jf-touch.txt` so existing layouts and profile slots keep working. If that file is missing, Setup copies `keys.txt` from the same configuration folder or uses the bundled defaults. It saves a copy of PengVIn’s settings in `config.before-switch.toml` before switching profiles.

## Quick start

| Action | Default controls |
| --- | --- |
| Edit a binding | Press **F2**, search for an action, then click its key. Use **+** for a second key or **×** to clear the row. |
| Use the phone | Middle-click to open, left-click to tap, drag to swipe, scroll to browse and right-click to go back. |
| Use the phone camera | Press **Up** or **Down** to zoom. Use the mouse wheel to cycle filters. |
| Show health and stamina | Press **Z** on foot or in a vehicle. |
| Toggle Focus | Press **Caps Lock** or **F10** once to enter Focus and again to exit. |
| Navigate the map | Press **M** or **F1**. Use **F2 → Mouse / Camera** to enable cursor navigation. |
| Select a weapon | Hold **Tab**, point at a slot and release **Tab**. |
| Open vehicle settings | Hold **Q**. Scroll between categories and use **LMB** and **E** to browse. |

If the game uses different keys from F2, close PengVIn and run Setup again with **1**. Restart the game whenever F2 reports pending changes.

## Gameplay, phone and menu controls

These are the bundled defaults. Existing profiles may use different keys. Check **F2 → Settings → All actions** before changing a saved layout.

| Action | How to use it |
| --- | --- |
| Switch character | Hold **Alt**, then left-click to switch. Release **Alt** to return to normal controls. |
| Interact | Press **E** to sit, pick up jewelry or open primary storage. Specialized prompts have their own bindings. |
| Enter a vehicle with loot | Press **F** for vehicle entry or the break-in menu. Use **R** to drop a carried item and **G** to smash a window. |
| Control a TV | Hold **RMB** while facing the TV or use the seated menu. Hold **↑/↓** for volume or **←/→** for channels. Press **V** to enter or exit Watch mode. |
| Aim zoom / Toggle scope | Hold **RMB** to aim and press **B** to zoom or toggle the scope, depending on the weapon. |
| Browse Gallery | Press **H** at the Gallery prompt, including in vehicles. Use **Left/Right** to browse and hold **LMB** to zoom. |
| Handle calls | Right-click to refuse an incoming call or end the current call. |
| Adjust a BuckMe amount | Tap the amount arrows or hold **Left/Right** to repeat. Press **Enter** to select the highlighted option. |
| Talk from a vehicle | Hold **RMB** on a local or your RydeMe driver. Use **R** to greet or defuse and **F** to provoke when offered. |
| Browse tattoos | Use **Left/Right** or **A/D** to browse designs. |
| Read character details | Scroll the mouse wheel in the **Jason & Lucia** tab. |
| Mark a point of interest | Press **F6** on the map. |
| Hook or unhook a trailer | Press **T** at the prompt. |

## Reporting issues

Reproduce the issue and send **native-input.log** from **Mods → Native Input → Open folder** (`~/.local/share/PengVIn/mods/.pengvin/data/native-input/`) with a short description of the expected result and the approximate time. The log records build and profile checks, active modes, hooks, and selected input routing decisions. It includes vehicle model IDs and the key codes involved in motorcycle swaps. It does not record typed text or a full history of keystrokes. Nothing is uploaded automatically. The previous session or previous 512 KiB segment is kept as `native-input.log.previous`. A disabled mod cannot create a log.

## Change the F2 menu shortcut manually

Close the game and open `/home/[user]/.config/PengVIn/native-input/jf-touch.txt`. Replace `[user]` with your Linux username. Search for `# JF_PANEL =` (line 350 in the bundled profile).

To use F9, change `# JF_PANEL = F2` to `# JF_PANEL = F9`. Keep the leading `#` and spaces. Save and restart PengVIn. **Ctrl+F2** remains available as a recovery shortcut.

## Binding profiles

Open **F2 → Settings** and select Profile 1, 2 or 3.

- **Save** copies your current bindings into the selected slot. Click again to confirm an overwrite.
- **Load** replaces the active bindings with the saved set. Save your current layout first if you want to keep it.
- **Reset** restores the active bindings to the bundled defaults after a second click. Saved slots remain available.

Slots are stored beside the active file as `jf-touch.txt.slot1` through `jf-touch.txt.slot3`. They contain bindings only. Mouse sensitivity and other session settings stay unchanged.

**Live changes** apply to Open controls, mouse steering, gym grip and push, and previous/next map location. PengVIn 0.3.3 reads its own bindings at startup. Restart the game when the panel reports pending changes, including after loading a different layout.

### Export your keybindings

1. Open **F2 → Settings**. Export uses your active layout. To share a saved profile, select it and click **Load** first.
2. Click **Export**. In the Save dialog, choose a folder such as Desktop or Downloads.
3. Keep **export.txt** or choose another name ending in `.txt`, then click **Save**. Share that file. It includes the menu shortcut and editable bindings. Your saved slots and session settings remain private.

### Import someone else’s keybindings

1. Open **F2 → Settings → Import**.
2. Browse to **import.txt**, **export.txt** or another Native Input 2.0 export. Click **Open**. You can keep the file in its original folder.
3. Native Input checks the file and automatically replaces your active bindings. You can skip **Load**. Your three saved slots stay unchanged. To keep the new layout in a slot, select it and click **Save**.
4. Restart the game if F2 reports pending PengVIn changes. **Ctrl+F2** still opens the menu if the imported layout changes its shortcut.

Before applying an import, Native Input backs up your previous layout to `~/.config/PengVIn/native-input/jf-touch.txt.before-import`. To undo the last import, close the game and copy that backup over `jf-touch.txt` in the same folder.

The file picker uses KDialog or Zenity. If the game stays in front, use **Alt+Tab** to reach the dialog. Cancelling leaves your bindings unchanged. Shared files start with `# Native Input 2.0 bindings`. You can also select a full Native Input 1.3.3 or 2.0 `jf-touch.txt` backup. Choose the file directly inside the backup folder. The nested `native-input/keys.txt` is the packaged layout. When importing 1.3.3, unchanged legacy defaults move to the current controls, retired actions are skipped and custom bindings are retained.

## Phone and gym settings

Open **F2 → Settings**. All three switches default to On each session. Hold **F3** for WAINK. **F4** is assigned to Script RB.

- **Phone touchscreen On** uses the mouse for taps, drags, scrolling and right-click Back. Press Esc or right-click to go back or exit. Rebind these under **F2 → Phone → Phone back / Exit**.
- **Phone touchscreen Off** uses the arrows to navigate, Enter to select, and Backspace or Esc to go back. Use the **Use phone** binding to open the phone in either mode.
### Lifting weights

With **Gym mouse controls** on, hold the **right mouse button** to grip the weight. Move up to lift and slowly down to lower. Lowering too quickly can drop the weight and cost stamina. Release the button to end the set.

The pink meter to the right of your character tracks your mouse position. The center line marks where you first pressed the button. Move above or below that point to fill the corresponding half of the meter.

To use PengVIn’s typing controls, turn **Gym mouse controls** off before starting a set.

### Treadmill and exercise bike

Enable **Gym mouse controls** and **Treadmill/cycle function**. Move the mouse around the dial without clicking. Start at the top and move clockwise to increase effort. Hold your position to maintain effort or return to the center to rest. The game lowers effort gradually.

The weight meter stays hidden during cardio. The mouse icon and automatic pushes stop when the dial disappears. Turn off **Treadmill/cycle function** to use the keyboard for cardio while keeping mouse controls for weights.

## Map

Press **M** or **F1** once. Set the game’s View Button to Map. Under **F2 → Mouse / Camera**, enable **Use mouse cursor to move in map** to make the circle follow the pointer. This disables WASD panning only while the map is open. Turn the option off for keyboard panning. In that mode, open the list with Right Arrow before using WASD in it. Leave WASD assigned to movement in the bindings file.

| Action | Default input |
| --- | --- |
| Pan | Hold left mouse and drag |
| Set a destination | Left click or Enter |
| Zoom outdoors | Mouse wheel |
| Leave an interior map | Scroll down unless the game locks the interior view. |
| Open the location list | Right Arrow or D (cursor mode) |
| Browse locations | Up/Down arrows or W/S |
| Close the list | Left Arrow or A |
| Go back or exit | Esc |

**Map drag sensitivity** changes how far the map moves without affecting pointer speed. Choose 0.0 to disable dragging or 1.0 for full movement. The slider uses 0.1 steps and defaults to 0.7 each session. Use the circular arrow to reset it.

**Pause menu Map** — Keep both Focus Mode bindings assigned. The tested defaults are **Caps Lock** and **F10**. If Map is greyed out, reset **Focus mode / Action** in F2 and restart the game.

## Reserved gameplay keys

During normal gameplay, Native Input intercepts **Up, Down and Right** on foot and **Left, Up and Down** while driving to prevent controller shortcuts. These keys remain reserved even if you rebind them in F2 or have no profile. Map and phone navigation still use the arrows. Unassigned **J** and **L** are kept free for other mods.

## Customize controls

![Native Input keyboard and mouse bindings](F2-preview.png)

Search for an action or select a key on the diagram to see what uses it. Click a binding to replace it, **+** to add an alternate, or **×** to clear the row. Right-click removes one binding. Open **Settings → All actions** to see specialized controls.

- **Phone** — Middle-click to open, left-click to tap, drag to swipe, scroll with the wheel and right-click to go back. Choose **F2 → Settings → Phone touchscreen** to switch input modes.
- **Take beer** — Press F at the prompt. If you assign the same key to Take beer and camera view, the beer prompt takes priority.
- **Bicycle** — Hold **W** to pedal, **Shift** to speed up and **S** to brake. Use **Ctrl** for a wheelie.
- **Motorcycle** — Use **Ctrl** for a wheelie. **Shift** takes over the previous Ctrl action.
- **Contextual actions** — Press **G** to break open a door. Throw defaults to left-click. For bottles, cans and glasses, hold left-click to aim, move the mouse to adjust the arc, then release to throw. Rebind them separately under **F2 → Key Bindings → On foot**. Zoom, dance and intimidate still use their own prompts.
- **Weapon wheel** — Hold Tab, point the visible cursor at a weapon or item and release Tab to select it. Scroll up for the next item or down for the previous one.
- **Combat** — Press **R** for melee attacks and pushes. While aiming with a compatible weapon, press B for the sight. N switches firing mode.
- **Vehicles** — Hold Mouse 4 and move horizontally to steer. Hold **Q** for the vehicle and radio menu. Scroll between categories. Press **LMB** for the previous selection or **E** for the next. Hold Y for radio on foot. Press **R** for melee from a vehicle and **H** for headlights. Use `-` and `=` for radio volume down and up. Previous and next track are unbound by default.
- **Horn and boost** — Press E to honk. In a nitrous-equipped car, accelerate and press Shift to boost. Restart after changing these bindings.

## Build and test

Install Rust stable, GCC, pkg-config, Cairo development headers and the PengVIn SDK headers. From the repository root run `bash source/port/build.sh`. Append the path to your game executable to verify the supported function signatures. The build produces `native-input/libni.so`.

Build the setup tool with `cargo build --release --locked --manifest-path source/port/setup/Cargo.toml`. Copy `source/port/setup/target/release/native-input-setup` into `native-input/` before packaging.

## Credits and license

Linux adaptation of [jfmmm’s JF PC Native Controls](https://git.gtahub.st/jfmmm/jf-pc-native-controls), version 1.3.3 at `d0c7879795ae853cf8e7224a59cb2d51a32fca97`. Distributed under [GPL-3.0-or-later](LICENSE).

## Default bindings

The bundled profile has 227 actions. Open **F2 → Settings → All actions** to see them all. Click **+** to assign an unbound action.

### General

| Action | Default |
| --- | --- |
| Open map | `M`, `F1` |
| Map / Open locations | `ArrowRight` |
| Map / Recenter | `Shift` |
| Map / 3D view | `C` |
| Map / Exit | `Esc`, `M` |
| Map / Set destination | `Enter`, `LeftClick` |
| Map / Invite Lucia or Jason | `Space` |
| Map / Add marker | `F` |
| Map / Close locations | `ArrowLeft` |
| Map / Previous location | `ArrowUp` |
| Map / Next location | `ArrowDown` |
| Pause | `P`, `Esc` |
| First / Third person | `V` |
| Cinematic camera (in camera menu) | `R` |
| Next camera (in camera menu) | `Space` |
| Focus | `V`, `RightClick` |
| Lock onto a person | `RightClick` |
| Character selector (hold) | `Alt` |
| Radio on foot (hold) | `Y` |
| Radio on / off (on foot) | `E` |
| Script RB | `F4` |
| Next character (in selector) | `LeftClick` |
| Controller View fallback | `F1` |
| Minimap (hold for camera menu) | `Z` |
| Context action / Interact (including primary storage prompts) | `E` |
| Buy | `E` |
| Vault keypad / Enter digit | `R` |
| Menu select | `Enter`, `LeftClick` |
| Menu back | `Esc`, `RightClick` |
| Menu tab left | `Q` |
| Menu tab right | `E` |
| Menu down | `ArrowDown`, `WheelDown` |
| Menu up | `WheelUp`, `ArrowUp` |
| Menu left | `ArrowLeft`, `WheelUp` |
| Menu right | `ArrowRight`, `WheelDown` |
| Skip cutscene / sequence | `Enter` |
| Exit activity | `Esc` |
| View notification | `F1` |
| Sell | `R` |
| Photo mode | `Home` |
| Photo studio (pause menu) | `F` |
| Open controls | `F2` |
| Message box confirm | `Enter` |
| Message box back | `Esc` |
| Set destination | `C` |
| Clear destination | `Backspace` |
| View place on map | `M` |
| House radio volume | `G` |
| Previous radar marker | `Q` |
| Next radar marker | `E` |
| Scroll up | `WheelUp` |
| Scroll down | `WheelDown` |
| Menu cancel (script) | `Esc` |
| Menu left stick click | `Shift` |
| Menu right stick click | `C` |
| Menu confirm button | `Enter` |
| Menu option | `F` |
| Next prompt page | `E` |
| Map point of interest | `F6` |
| Previous menu tab (alternate) | `WheelDown`, `Z` |
| Next menu tab (alternate) | `WheelUp`, `X` |
| Secondary social action | `E` |
| Script left shoulder | `Q` |
| Script right trigger | `LeftClick` |
| Context left trigger | `RightClick` |
| Context right trigger | `LeftClick` |
| Context back | `Backspace` |
| Secondary context action | `F` |
| Confirm prompt | `Enter` |
| Special shop action | `F` |
| Pay bounty | `B` |
| Change currency | `Shift` |
| Show HUD | `Z` |
| Change radar mode | `Z` |
| Focus mode / Action | `CapsLock`, `F10` |

### On foot

| Action | Default |
| --- | --- |
| Rob | `E` |
| Move forward / Accelerate | `W` |
| Move back / Brake | `S` |
| Move / steer left | `A` |
| Move / steer right | `D` |
| Sprint | `Shift` |
| Jump | `Space` |
| Enter / Exit vehicle / Slim Jim | `F` |
| Crouch / Stealth | `Ctrl` |
| Look behind | `C` |
| Dive | `Ctrl` |
| Walk / Partial press | `Insert` |
| Pick up / Carry | `R` |
| Drop carried item | `R` |
| Greet / Defuse | `R` |
| Threaten / Provoke | `F` |
| Swim up | `Space` |
| Inspect item | `LeftClick` |
| Talk | `Home` |
| Use quick item | `I` |
| Sit (hold) | `E` |
| Alternate loot | `R` |
| Taunt | `H` |
| Track animal | `U` |
| Inspect target | `U` |
| Equip quick item | `Tab` |
| Stow / Take stash bag / Confirm | `Space` |
| Cinematic shot | `C` |
| Eat / Drink / Use held item | `V` |
| Inspect / Item prompt | `V` |
| Square context prompts | `F` |
| Smash window | `G` |
| Right trigger prompt | `LeftClick` |
| Lock-on confirm | `G` |
| Toggle lock-on | `Space` |
| Release item | `Backspace` |
| Take beer | `F` |
| Throw | `LeftClick` |
| Break Open | `G` |
| Wheelie | `Ctrl` |
| Motorcycle lean forward | `Shift` |

### Combat

| Action | Default |
| --- | --- |
| Melee attack | `R` |
| Aim | `RightClick` |
| Take cover | `Q` |
| Detonate | `G` |
| Reload | `R` |
| Grab / Release | `T` |
| Block / Dodge | `Space` |
| Fire weapon | `LeftClick` |
| Switch shoulder | `X` |
| Scope zoom in | `WheelUp` |
| Scope zoom out | `WheelDown` |
| Weapon flashlight (while aiming) | `H` |
| Tag target (binoculars) | `LeftClick` |
| Weapon wheel / Loadout (hold) | `Tab` |
| Switch weapons / items | `R` |
| Swap items in hands | `WheelUp`, `WheelDown` |
| Cover aim | `Q` |
| Switch firing mode | `N` |
| Aim zoom / Toggle scope | `B` |
| Next weapon | `WheelUp` |
| Previous weapon | `WheelDown` |
| Holster weapon | `Tab` |
| Next item in slot (in weapon wheel) | `WheelUp` |
| Previous item in slot (in weapon wheel) | `WheelDown` |
| Weapon info | `C` |
| Zombix / Heal | `F` |
| Adrenaline | `G` |
| Previous hat style | `1` |
| Next hat style | `2` |
| Equip hat, glasses, mask / Use item | `E` |
| Next radial slot | `WheelUp` |
| Previous radial slot | `WheelDown` |

### Vehicles

| Action | Default |
| --- | --- |
| Radio / Volume down | `Minus` |
| Radio / Volume up | `Equals` |
| Radio Previous Selection | `LeftClick` |
| Radio / Next option (vehicle) | `E` |
| Vehicle settings | `Q` |
| Cycle headlights | `H` |
| Hook / unhook trailer | `T` |
| Claw | `LeftClick` |
| Steer with mouse (hold) | `Mouse4` |
| Aim from a vehicle | `RightClick` |
| Reload in a vehicle | `R` |
| Fire as passenger | `LeftClick` |
| Previous weapon in vehicle | `WheelDown` |
| Next weapon in vehicle | `WheelUp` |
| Change seat | `H` |
| Next track | Unbound |
| Previous track | Unbound |
| Toggle headlights | `H` |
| Radio / Menu up (Vehicle) | `WheelUp` |
| Radio / Menu down (On Demand) | `WheelDown` |
| Radio / Next tab | `R` |
| Holster in a vehicle | `Tab` |
| Grappling hook | `Home` |
| Zoom from boat | `LeftClick` |
| Vehicle / Trailer prompts | `Home` |
| Vehicle cancel prompt | `Backspace` |
| Radio / Turn on or off | `R` |

### Car / Bike / Boat

| Action | Default |
| --- | --- |
| Fire drive-by weapon | `LeftClick` |
| Handbrake | `Space` |
| Car horn | `E` |
| Turn signal left | `J` |
| Turn signal right | `K` |
| Duck in the seat (hold) | `X` |
| Bicycle sprint | `Shift` |
| Bicycle bunny hop | `Space` |
| Bicycle bell | `E` |
| Car boost | `Shift` |
| Vehicle jump | `Space` |
| Melee from vehicle | `R` |

### Aircraft

| Action | Default |
| --- | --- |
| Yaw left | `Z` |
| Yaw right | `C` |
| Fire | `LeftClick`, `Space` |
| Roll left | `Numpad4` |
| Roll right | `Numpad6` |
| Pitch forward | `Shift`, `Numpad5` |
| Pitch back | `Ctrl`, `Numpad8` |
| Vertical flight mode | `Home` |
| Next weapon in aircraft | `WheelUp` |
| Previous weapon in aircraft | `WheelDown` |

### Parachute

| Action | Default |
| --- | --- |
| Open parachute | `LeftClick`, `F` |
| Detach | `F` |
| Brake left | `Q` |
| Brake right | `E` |
| Smoke | `X` |
| Fire while parachuting | `LeftClick` |
| Holster while parachuting | `Tab` |

### Phone

| Action | Default |
| --- | --- |
| Use phone | `MiddleClick` |
| WAINK app (hold) | `F3` |
| End/refuse call | `RightClick` |
| Phone down / TV volume down | `ArrowDown` |
| Phone left | `ArrowLeft` |
| Phone right | `ArrowRight` |
| Gallery | `H` |
| Gallery zoom | `LeftClick` |
| Camera zoom in | `ArrowUp` |
| Camera zoom out | `ArrowDown` |
| Camera next filter | `WheelUp` |
| Camera previous filter | `WheelDown` |
| Phone navigate up | `ArrowUp` |
| Phone select | `Enter` |
| Phone back / Exit | `Esc`, `RightClick` |
| Turn vehicle card page | `C` |
| WAiNK IT / Scan target / Study | `V` |

### LAB

| Action | Default |
| --- | --- |
| Lift / Gym effort | `E` |
| Push harder (tap) | `LeftClick` |
| Gym / Grip, pull and return | `RightClick` |
| Hook fish | `LeftClick` |
| Dance prompt | `LeftClick` |
| Right minigame action | `LeftClick` |
