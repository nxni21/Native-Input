# Native Input 2.0.4

Native Input adds keyboard and mouse controls to GTA VI on stock PengVIn. Rebind actions in-game with **F2**, use the mouse to tap and swipe on the phone, and point at locations on the map. The add-on uses PengVIn’s built-in RICO input system.

**2.0.4** · Linux x86-64 · PengVIn 0.3.3 (`868b0c82`) · Mod ABI 1.6

## Install or update

1. Close the game. Use **Native.Input.2.0.4.zip** for installation. The GitHub source archives require a build.
2. In PengVIn’s **Mods** tab, install the ZIP and enable the mod. For manual installation, extract the `jf-touch` folder into your configured mods directory. You should see `<mods>/jf-touch/mod.toml` alongside `libjf.so`. Keep the folder name when updating.
3. Enable **Keyboard and Mouse** in PengVIn. For a fresh profile, copy the included `keys.txt` to `~/.config/PengVIn/native-input/jf-touch.txt` and select it as the RICO key bindings file. Keep your existing profile if you are upgrading.
4. Restart PengVIn and press **F2** in-game. **Ctrl+F2** opens the panel if you have changed its shortcut.

## Change the F2 menu shortcut manually

Close the game and open `/home/[user]/.config/PengVIn/native-input/jf-touch.txt`. Replace `[user]` with your Linux username. Search for `# JF_PANEL =` (line 350 in the bundled profile).

To use F6, change `# JF_PANEL = F2` to `# JF_PANEL = F6`. Keep the leading `#` and spaces. Save and restart PengVIn. **Ctrl+F2** remains available as a recovery shortcut.

## Binding profiles

Open **F2 → Settings** and select Profile 1, 2 or 3.

- **Save** copies your current bindings into the selected slot. Click again to confirm an overwrite.
- **Load** replaces the active bindings with the saved set. Save your current layout first if you want to keep it.
- **Reset** restores the active bindings to the bundled defaults after a second click. Saved slots remain available.

Slots are stored beside the active file as `jf-touch.txt.slot1` through `jf-touch.txt.slot3`. They contain bindings only. Mouse sensitivity and other session settings stay unchanged.

**Live changes** apply to Open controls, mouse steering, gym grip and push, and previous/next map location. PengVIn 0.3.3 reads its own bindings at startup. Restart the game when the panel reports pending changes, including after loading a different layout.

If upgrading an older profile, remove the `INPUT_VEH_RADIO_WHEEL = X` line with the game closed. Keep `INPUT_VEH_OPEN_VEHICLE_MENU` for Vehicle settings.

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

The file picker uses KDialog or Zenity. If the game stays in front, use **Alt+Tab** to reach the dialog. Cancelling leaves your bindings unchanged. Shared files start with `# Native Input 2.0 bindings`. You can also select a full Native Input 1.3.3 or 2.0 `jf-touch.txt` backup. Choose the file directly inside the backup folder. The nested `jf-touch/keys.txt` is the packaged layout. When importing 1.3.3, unchanged legacy defaults move to the current controls, retired actions are skipped and custom bindings are retained.

## Phone and gym settings

Open **F2 → Settings**. All three switches default to On each session. F3 and F4 are free for other bindings.

- **Phone touchscreen On** uses the mouse for taps, drags, scrolling and right-click Back. Press Esc or right-click to go back or exit. Rebind these under **F2 → Phone → Phone back / Exit**.
- **Phone touchscreen Off** uses the arrows to navigate, Enter to select, and Backspace or Esc to go back. Use the **Use phone** binding to open the phone in either mode.
- **Gym mouse controls On** detects exercises automatically. Off disables the add-on’s mouse controls during workouts.
- **Treadmill/cycle function** controls the mouse dial while Gym mouse controls is on. Turn it off to keep the keyboard prompt without disabling weightlifting controls.

## Map

Press **M** or **F1** once. Set the game’s View Button to Map. Under **F2 → Mouse / Camera**, enable **Use mouse cursor to move in map** to make the circle follow the pointer. This disables WASD panning only while the map is open. Turn the option off for keyboard panning.

| Action | Default input |
| --- | --- |
| Pan | Hold left mouse and drag |
| Set a destination | Left click or Enter |
| Zoom outdoors | Mouse wheel |
| Open the location list | Right arrow |
| Browse locations | Up and Down arrows |
| Close the list | Left arrow |
| Go back or exit | Esc |

**Map drag sensitivity** changes how far the map moves without affecting pointer speed. Choose 0.0 to disable dragging or 1.0 for full movement. The slider uses 0.1 steps and defaults to 0.7 each session. Use the circular arrow to reset it.

## Reserved gameplay keys

During normal gameplay, Native Input intercepts **Z, Up, Down and Right** on foot and **Left, Up and Down** while driving to prevent controller shortcuts. These keys remain reserved even if you rebind them in F2 or have no profile. Map and phone navigation still use the arrows. Unassigned **J** and **L** are kept free for other mods.

## Customize controls

![Native Input keyboard and mouse bindings](F2-preview.png)

Search for an action or select a key on the diagram to see what uses it. Click a binding to replace it, **+** to add an alternate, or **×** to clear the row. Right-click removes one binding. Open **Settings → All actions** to see specialized controls.

- **Phone** — Middle-click to open, left-click to tap, drag to swipe, scroll with the wheel and right-click to go back. Choose **F2 → Settings → Phone touchscreen** to switch input modes.
- **Weapon wheel** — Hold Tab, point the visible cursor at a weapon or item and release Tab to select it. Scroll up for the next item or down for the previous one.
- **Combat** — While aiming with a compatible weapon, press B for the sight. N switches firing mode.
- **Vehicles** — Hold Mouse 4 and move horizontally to steer. Hold **Q** for the vehicle and radio menu. Scroll between categories. Press **Tab** for the previous station or **E** for the next. Hold Y for radio on foot. Press **R** for melee from a vehicle and **H** for headlights. Use `-` and `=` for radio volume down and up. Previous and next track are unbound by default.
- **Horn and boost** — Press E to honk. In a nitrous-equipped car, accelerate and press Shift to boost. While accelerating, E temporarily suppresses nitrous so the horn can sound. Shift takes priority if both are held. Restart after changing these bindings.
- **Gym** — On the treadmill, move the mouse around the dial without clicking. Turn clockwise from the top to increase effort. Hold your position to maintain input or return to the center to rest. The mod samples the game’s ring and sends pushes when it falls below the mouse position. Lowering effort takes time as the game lets the meter fall. The mouse icon and automatic pushes stop when the ring disappears. For weights, hold the right mouse button and move up or down. PengVIn retains its typing prompts.

## Build and test

Install Rust stable, GCC, pkg-config, Cairo development headers and the PengVIn SDK headers. From the repository root run `bash source/port/build.sh`. Append the path to your game executable to verify the supported function signatures. The build produces `jf-touch/libjf.so`.

For a fresh installation from a built checkout, `python3 install.py --check` previews the installer plan. The optional installer configures RICO and backs up settings. Read its prompts carefully if TrueKeys is installed.

## Credits and license

Linux adaptation of [jfmmm’s JF PC Native Controls](https://git.gtahub.st/jfmmm/jf-pc-native-controls), version 1.3.3 at `d0c7879795ae853cf8e7224a59cb2d51a32fca97`. Distributed under [GPL-3.0-or-later](LICENSE).

## Default bindings

These are the bundled defaults. Some keys perform different actions depending on the game context. Entries marked unbound can be assigned in F2.

| Action or input | Default |
| --- | --- |
| `MOVE_FORWARD` | `W` |
| `MOVE_BACK` | `S` |
| `MOVE_LEFT` | `A` |
| `MOVE_RIGHT` | `D` |
| `PARTIAL_PRESS` | `Insert` |
| `PAD_TRIANGLE` | `F` |
| `PAD_SQUARE` | `R` |
| `PAD_CROSS` | `Space` |
| `PAD_CIRCLE` | `Ctrl` |
| `PAD_L3` | `Shift` |
| `PAD_R3` | `C` |
| `PAD_R2` | `LeftClick` |
| `PAD_L2` | `RightClick` |
| `PAD_DPAD_UP` | `ArrowUp` |
| `PAD_DPAD_RIGHT` | `ArrowRight` |
| `PAD_OPTIONS` | `P` |
| `PAD_L1` | `Tab` |
| `PAD_R1` | `Q` |
| `PAD_DPAD_DOWN` | `Z` |
| `PAD_DPAD_LEFT` | `ArrowLeft` |
| `PAD_VIEW` | `F1` |
| `INPUT_FRONTEND_PAUSE` | `P, Esc if INPUT_FRONTEND_PAUSE unless exclusive INPUT_GAME_MENU_CANCEL + 0xed3bb0ff + RICO_ESC_PROMPT` |
| `INPUT_FRONTEND_PAUSE` | `Esc if INPUT_VEH_ACCELERATE unless exclusive INPUT_GAME_MENU_CANCEL + 0xed3bb0ff + RICO_ESC_PROMPT` |
| `INPUT_FRONTEND_PAUSE_ALTERNATE` | `Esc if INPUT_FRONTEND_PAUSE unless exclusive INPUT_GAME_MENU_CANCEL + 0xed3bb0ff + RICO_ESC_PROMPT` |
| `INPUT_FRONTEND_PAUSE_ALTERNATE` | `Esc if INPUT_VEH_ACCELERATE unless exclusive INPUT_GAME_MENU_CANCEL + 0xed3bb0ff + RICO_ESC_PROMPT` |
| `INPUT_FRONTEND_CANCEL` | `Esc, RightClick` |
| `INPUT_GAME_MENU_CANCEL` | `Esc, RightClick` |
| `INPUT_MAP_MENU_CANCEL` | `Esc, M` |
| `0xb28245d7` | `ArrowLeft if RICO_LEGEND_OPEN` |
| `INPUT_FRONTEND_RRIGHT` | `Esc` |
| `INPUT_SCRIPT_RRIGHT` | `Esc` |
| `INPUT_MINIGAME_QUIT` | `Esc` |
| `INPUT_QUIT` | `Esc` |
| `INPUT_MAP_MENU_RIGHT` | `ArrowRight` |
| `INPUT_MAP_MENU_LS` | `Shift` |
| `INPUT_MAP_MENU_RS` | `C` |
| `INPUT_FRONTEND_LS` | `Shift` |
| `INPUT_FRONTEND_RS` | `C` |
| `INPUT_GAME_MENU_LS` | `Shift` |
| `INPUT_GAME_MENU_RS` | `C` |
| `INPUT_FRONTEND_PHOTO_MODE` | `F` |
| `0x79767699` | `Enter` |
| `0xe7d49e21` | `Esc` |
| `INPUT_FEED_INTERACT` | `F1` |
| `INPUT_FEED_INTERACT_HOLD` | `F1` |
| `INPUT_MAP` | `M, F1` |
| `INPUT_ENTER` | `F` |
| `INPUT_VEH_EXIT` | `F` |
| `INPUT_LOOK_BEHIND` | `C` |
| `INPUT_CINEMATIC_CAM_CHANGE_SHOT` | `C` |
| `INPUT_CINEMATIC_CAM` | `R` |
| `0x7e29e406` | `V unless RICO_AIMING` |
| `INPUT_NEXT_CAMERA` | `Space` |
| `INPUT_SWITCH_CAMERA` | `V unless RICO_IN_VEHICLE + RICO_AIMING` |
| `INPUT_FOCUS_CAM` | `V, RightClick` |
| `INPUT_FOCUS_CAM_HOLD` | `V, RightClick` |
| `0x465e9946` | `V unless RICO_AIMING` |
| `0x465e9946` | `V if RICO_AIMING + INPUT_EMOTE_GREET + INPUT_OPEN_EMOTE_WHEEL + shown 0x465e9946` |
| `INPUT_ITEM_INSPECT_ZOOM` | `LeftClick` |
| `INPUT_SWITCH_SHOULDER` | `X` |
| `INPUT_SPRINT` | `Shift` |
| `INPUT_JUMP` | `Space` |
| `INPUT_DIVE_ASCEND` | `Space` |
| `INPUT_CONTEXT_LT` | `RightClick if prompt INPUT_CONTEXT_LT` |
| `INPUT_CONTEXT_A` | `Space` |
| `INPUT_CONTEXT_ACTION_ALT` | `Space` |
| `INPUT_CONTEXT_SECONDARY` | `F` |
| `INPUT_DUCK` | `Ctrl if INPUT_JUMP` |
| `INPUT_DIVE` | `Ctrl` |
| `INPUT_COVER` | `Q` |
| `INPUT_COVER_AIM` | `Q` |
| `INPUT_PICKUP_CARRIABLE` | `R` |
| `INPUT_PICKUP_CARRIABLE2` | `R` |
| `INPUT_PICKUP` | `R` |
| `INPUT_LOOT` | `E` |
| `INPUT_LOOT2` | `E` |
| `INPUT_LOOT3` | `R` |
| `INPUT_DROP` | `R` |
| `INPUT_ATTACK` | `LeftClick` |
| `0xc70bfbb8` | `F` |
| `INPUT_MELEE_ATTACK` | `R!` |
| `INPUT_MELEE_ATTACK_LIGHT` | `R!` |
| `INPUT_MELEE_ATTACK_HEAVY` | `R!` |
| `INPUT_MELEE_GRAPPLE_ATTACK` | `R!` |
| `INPUT_MELEE_GRAPPLE_ATTACK_LIGHT` | `R!` |
| `INPUT_MELEE_GRAPPLE_ATTACK_HEAVY` | `R!` |
| `INPUT_INTERACT_LOCKON_NEG` | `F` |
| `INPUT_INTERACT_NEG` | `F` |
| `INPUT_CONTEXT_X` | `F` |
| `INPUT_MELEE_BLOCK` | `Space!` |
| `INPUT_MELEE_COUNTER` | `Space!` |
| `INPUT_INTERACT_LOCKON_POS` | `R` |
| `INPUT_INTERACT_POS` | `R` |
| `INPUT_EMOTE_GREET` | `R` |
| `INPUT_RELOAD` | `R` |
| `INPUT_MELEE_GRAPPLE` | `T` |
| `INPUT_INTERACT_LOCKON_ROB` | `E` |
| `INPUT_INTERACT_LOCKON_Y` | `E` |
| `INPUT_CONTEXT_Y` | `E` |
| `0x55b98c7d` | `F` |
| `0x23a58864` | `F` |
| `0xf2bb78bb` | `F` |
| `0xf4d1b1f8` | `F` |
| `0x47496305` | `F` |
| `0xc231bb0f` | `F` |
| `0x1fea780a` | `F` |
| `0x3f6367b0` | `F` |
| `0x0dfbe25b` | `F` |
| `0x6c1d0dca` | `F` |
| `0xfedbb790` | `F` |
| `0x71d60860` | `F` |
| `0x28ca46bf` | `F` |
| `0x9fb6cb2d` | `F` |
| `0xab8c1145` | `F` |
| `0xa9f2f468` | `F` |
| `0x7b247722` | `G` |
| `INPUT_INTERACT_LOCKON_A` | `G` |
| `INPUT_EMOTE_TAUNT` | `H` |
| `INPUT_INTERACT_OPTION1` | `Space` |
| `INPUT_INTERACT_LOCKON_TOGGLE` | `Space` |
| `INPUT_INTERACT_LOCKON_TARGET_INFO` | `U` |
| `INPUT_INTERACT_LOCKON_TRACK_ANIMAL` | `U` |
| `INPUT_INTERACT_LOCKON_STUDY_BINOCULARS` | `V` |
| `INPUT_SPECIAL_ABILITY` | `CapsLock if INPUT_SPECIAL_ABILITY unless INPUT_SPECIAL_ABILITY` |
| `INPUT_SPECIAL_ABILITY_ACTION` | `CapsLock unless INPUT_MAP_MENU_OPTION + INPUT_SPECIAL_ABILITY_EXIT` |
| `INPUT_SPECIAL_ABILITY_EXIT` | `CapsLock if INPUT_SPECIAL_ABILITY unless INPUT_SPECIAL_ABILITY` |
| `INPUT_TOGGLE_HOLSTER` | `Tab` |
| `INPUT_SWITCH_FIRING_MODE` | `N` |
| `INPUT_TOGGLE_WEAPON_SCOPE` | `B` |
| `INPUT_SNIPER_ZOOM_IN_ONLY` | `WheelUp` |
| `INPUT_SNIPER_ZOOM_IN_SECONDARY` | `WheelUp` |
| `INPUT_SNIPER_ZOOM_OUT_ONLY` | `WheelDown` |
| `INPUT_SNIPER_ZOOM_OUT_SECONDARY` | `WheelDown` |
| `INPUT_VEH_HANDBRAKE` | `Space` |
| `INPUT_VEH_HANDBRAKE_ALT` | `Space` |
| `INPUT_VEH_JUMP` | `Space` |
| `INPUT_VEH_PUSHBIKE_JUMP` | `Space` |
| `INPUT_VEH_CAR_BOOST` | `Shift` |
| `INPUT_VEH_PUSHBIKE_SPRINT` | `Shift if INPUT_VEH_PUSHBIKE_FRONT_BRAKE` |
| `INPUT_VEH_PUSHBIKE_SPRINT_ALT` | `Shift` |
| `INPUT_VEH_DUCK` | `X` |
| `INPUT_VEHICLE_MELEE` | `R` |
| `INPUT_VEH_HORN` | `E` |
| `INPUT_VEH_HEADLIGHT` | `H` |
| `INPUT_VEH_SHUFFLE` | `H` |
| `INPUT_VEH_RELOAD` | `R` |
| `INPUT_VEH_TOGGLE_HOLSTER` | `Tab` |
| `INPUT_VEH_INDICATOR_LEFT` | `J` |
| `INPUT_VEH_INDICATOR_RIGHT` | `K` |
| `INPUT_VEH_CAR_AIM` | `RightClick unless RICO_PASSENGER` |
| `INPUT_VEH_PASSENGER_AIM` | `RightClick` |
| `0x69cf4b1f` | `WheelUp if RICO_RADIO_WHEEL_OPEN` |
| `0x7e8db55c` | `WheelDown if RICO_RADIO_WHEEL_OPEN` |
| `INPUT_VEH_NEXT_RADIO_TRACK` | Unbound |
| `INPUT_VEH_PREV_RADIO_TRACK` | Unbound |
| `INPUT_PARACHUTE_DEPLOY` | `LeftClick, F` |
| `INPUT_PARACHUTE_TOGGLE_HOLSTER` | `Tab` |
| `INPUT_SHOP_BUY` | `E` |
| `INPUT_SHOP_SELL` | `R` |
| `INPUT_SHOP_SPECIAL` | `F` |
| `INPUT_SHOP_BOUNTY` | `B` |
| `INPUT_SHOP_CHANGE_CURRENCY` | `Shift` |
| `INPUT_PHONE` | `MiddleClick^` |
| Phone back / Exit | Esc, Right-click |
| `INPUT_PLAYER_MENU` | `Y` |
| `INPUT_OPEN_WHEEL_MENU` | `Tab` |
| `0xc294bf44` | `Tab` |
| `INPUT_OPEN_VEHICLE_TRUNK_MENU` | `Tab` |
| `0xb8cf12de` | `Tab if RICO_RADIO_WHEEL_OPEN` |
| `INPUT_QUICK_EQUIP_ITEM` | `Tab` |
| `INPUT_SELECT_NEXT_WHEEL` | `R!` |
| `INPUT_HUD_QUICK_SELECT_NEXT_WHEEL` | `R!` |
| `0x1dfc62af` | `WheelUp!` |
| `0x038ac8cf` | `WheelDown!` |
| `0x2a0d44d3` | `C` |
| `0xCA856CEC` | `R unless RICO_WEAPON_WHEEL_OPEN` |
| `0xca856cec` | `E if RICO_WEAPON_WHEEL_OPEN` |
| `0x2401939b` | `F!` |
| `0xff9d2e42` | `F!` |
| `0xa3c6d24e` | `F!` |
| `0xe356f3e4` | `G!` |
| `INPUT_RADIAL_MENU_SLOT_NAV_NEXT` | `WheelUp` |
| `INPUT_RADIAL_MENU_SLOT_NAV_PREV` | `WheelDown` |
| `INPUT_PREV_WEAPON` | `WheelDown` |
| `INPUT_SELECT_PREV_WEAPON` | `WheelDown` |
| `INPUT_VEH_SELECT_NEXT_WEAPON` | `WheelUp` |
| `INPUT_VEH_FLY_SELECT_NEXT_WEAPON` | `WheelUp` |
| `INPUT_DOCUMENT_SCROLL_UP_ONLY` | `WheelUp` |
| `INPUT_GAME_MENU_UP` | `WheelUp unless INPUT_MOVE_LR` |
| `INPUT_GAME_MENU_UP` | `WheelUp if INPUT_MOVE_LR + RICO_MENU_SCROLL` |
| `INPUT_GAME_MENU_UP` | `ArrowUp` |
| `INPUT_FRONTEND_UP` | `WheelUp unless INPUT_MOVE_LR` |
| `INPUT_FRONTEND_UP` | `ArrowUp` |
| `INPUT_CURSOR_SCROLL_UP` | `WheelUp` |
| `INPUT_GAME_MENU_SCROLL_BACKWARD` | `WheelUp unless INPUT_MOVE_LR` |
| `INPUT_NEXT_WEAPON` | `WheelUp` |
| `INPUT_SELECT_NEXT_WEAPON` | `WheelUp` |
| `INPUT_VEH_SELECT_PREV_WEAPON` | `WheelDown` |
| `INPUT_VEH_FLY_SELECT_PREV_WEAPON` | `WheelDown` |
| `INPUT_DOCUMENT_SCROLL_DOWN_ONLY` | `WheelDown` |
| `INPUT_GAME_MENU_DOWN` | `ArrowDown` |
| `INPUT_FRONTEND_DOWN` | `WheelDown unless INPUT_MOVE_LR, ArrowDown` |
| `INPUT_CURSOR_SCROLL_DOWN` | `WheelDown` |
| `INPUT_GAME_MENU_SCROLL_FORWARD` | `WheelDown unless INPUT_MOVE_LR` |
| `0xcb73efb9` | `1 if RICO_WEAPON_WHEEL_OPEN` |
| `0x9352939d` | `1 if RICO_WEAPON_WHEEL_OPEN` |
| `0x57260f88` | `2 if RICO_WEAPON_WHEEL_OPEN` |
| `INPUT_REVEAL_HUD` | `Z` |
| `INPUT_SELECT_RADAR_MODE` | `Z` |
| `0x098c0832` | `Q!` |
| `0x088cf0eb` | `Q!` |
| `0x7358e790` | `E!` |
| `0x51aa7a35` | `M` |
| `0x6340fada` | `Backspace` |
| `0x094a0d55` | `C` |
| `0x16639d00` | `C` |
| `INPUT_QUICK_USE_ITEM` | `I` |
| `INPUT_QUICK_USE_ITEM_ALT` | `I` |
| `INPUT_SWITCH_CHARACTER` | `MiddleClick` |
| `INPUT_OPEN_PHOTO_MODE` | `Home` |
| `INPUT_PHOTO_MODE` | `Home` |
| `INPUT_TALK` | `Home` |
| `INPUT_VEH_GRAPPLING_HOOK` | `Home` |
| `INPUT_VEH_FLY_VERTICAL_FLIGHT_MODE` | `Home` |
| `0x20190ab4` | `Home` |
| `0x51b5b887` | `Home` |
| `0x23b3bdba` | `Home` |
| `0x41e80497` | `Home` |
| `0x5d1bfa76` | `Home` |
| `INPUT_FRONTEND_ACCEPT` | `Enter` |
| `INPUT_GAME_MENU_ACCEPT` | `Enter` |
| `INPUT_MAP_MENU_ACCEPT` | `Enter` |
| `INPUT_MAP_MENU_ACCEPT` | `LeftClick` |
| `INPUT_FRONTEND_RDOWN` | `Enter` |
| `INPUT_SCRIPT_RDOWN` | `E` |
| `INPUT_SKIP_CUTSCENE` | `Enter` |
| `INPUT_SKIP_SEQUENCE` | `Enter` |
| `INPUT_SCRIPT_LB` | `Q` |
| Vault keypad / Enter digit (`INPUT_MINIGAME_ACTION`) | `R` |
| `0xed3bb0ff` | `Esc, Backspace` |
| `0x514cdf47` | `Esc, Backspace` |
| `0x085e9ac1` | `Enter` |
| `0xe5840c9c` | `C` |
| `INPUT_CONTEXT_B` | `Backspace` |
| `INPUT_RELEASE` | `Backspace` |
| `INPUT_MELEE_GRAPPLE_RELEASE` | `T` |
| `INPUT_GAME_MENU_TAB_LEFT` | `Q` |
| `INPUT_GAME_MENU_TAB_RIGHT` | `E` |
| `INPUT_GAME_MENU_TAB_LEFT_ALT` | `Q` |
| `INPUT_GAME_MENU_TAB_RIGHT_ALT` | `E` |
| `INPUT_FRONTEND_LB` | `Q` |
| `INPUT_FRONTEND_RB` | `E` |
| `INPUT_PROMPT_PAGE_NEXT` | `E` |
| `INPUT_FRONTEND_SOCIAL_CLUB_SECONDARY` | `E` |
| `INPUT_FRONTEND_X` | `F` |
| `INPUT_MAP_MENU_OPTION` | `F` |
| `INPUT_FRONTEND_Y` | `Space` |
| `INPUT_MAP_MENU_EXTRA_OPTION` | `Space` |
| `INPUT_MAP_POI` | `MiddleClick` |
| `INPUT_GAME_MENU_TAB_LEFT_SECONDARY` | `WheelDown if INPUT_MOVE_LR, Z` |
| `INPUT_GAME_MENU_TAB_RIGHT_SECONDARY` | `WheelUp if INPUT_MOVE_LR, X` |
| `INPUT_GAME_MENU_EXTRA_OPTION` | `Space` |
| `INPUT_GAME_MENU_OPTION` | `F` |
| `INPUT_VEH_ATTACK` | `LeftClick unless RICO_PASSENGER` |
| `INPUT_VEH_CAR_ATTACK` | `LeftClick` |
| `INPUT_VEH_BOAT_ATTACK` | `LeftClick` |
| `INPUT_VEH_PASSENGER_ATTACK` | `LeftClick` |
| `INPUT_VEH_PLANE_ATTACK` | `LeftClick, Space` |
| `INPUT_VEH_FLY_ATTACK` | `LeftClick, Space` |
| `INPUT_PARACHUTE_ATTACK` | `LeftClick` |
| `INPUT_CONTEXT_RT` | `LeftClick` |
| `INPUT_MINIGAME_RIGHT_ACTION` | `LeftClick` |
| `INPUT_MINIGAME_FISHING_HOOK` | `LeftClick` |
| `INPUT_CURSOR_ACCEPT` | `LeftClick` |
| `INPUT_SCRIPT_RT` | `LeftClick` |
| `0x16f0c00f` | `R if RICO_RADIO_WHEEL_OPEN` |
| `0x17da4117` | `LeftClick` |
| `0xbd4d8186` | `Backspace` |
| `0x2eab0795` | `E` |
| `0x663c539b` | `G` |
| `0x0d1cac3e` | `LeftClick` |
| `0x07ce1e61` | `LeftClick` |
| `INPUT_VEH_PLANE_YAW_LEFT` | `Z@` |
| `INPUT_VEH_FLY_YAW_LEFT` | `Z@` |
| `INPUT_VEH_PLANE_YAW_RIGHT` | `C@` |
| `INPUT_VEH_FLY_YAW_RIGHT` | `C@` |
| `INPUT_VEH_PLANE_PITCH_UP_ONLY` | `Shift, Numpad5` |
| `INPUT_VEH_FLY_PITCH_UP_ONLY` | `Shift, Numpad5` |
| `INPUT_VEH_PLANE_PITCH_DOWN_ONLY` | `Ctrl, Numpad8` |
| `INPUT_VEH_FLY_PITCH_DOWN_ONLY` | `Ctrl, Numpad8` |
| `INPUT_PARACHUTE_BRAKE_LEFT` | `Q` |
| `INPUT_PARACHUTE_BRAKE_RIGHT` | `E` |
| `INPUT_PARACHUTE_DETACH` | `F` |
| `INPUT_VEH_FLY_ROLL_LEFT_ONLY` | `Numpad4` |
| `INPUT_VEH_FLY_ROLL_RIGHT_ONLY` | `Numpad6` |
| `INPUT_VEH_HEADLIGHT_NEXT` | `H` |
| `INPUT_DETONATE` | `G` |
| `INPUT_CURSOR_CANCEL` | `RightClick` |
| `INPUT_ITEM_HAND_SWAP` | `WheelUp, WheelDown` |
| `INPUT_VEH_PLANE_ROLL_LEFT_ONLY` | `Numpad4` |
| `INPUT_VEH_PLANE_ROLL_RIGHT_ONLY` | `Numpad6` |
| `INPUT_VEH_PUSHBIKE_BELL` | `E` |
| `INPUT_CONTEXT` | `E` |
| `INPUT_VEH_OPEN_VEHICLE_MENU` | `Q` |
| `INPUT_VEH_TOGGLE_HOOK_ATTACH` | `T` |
| `INPUT_PHONE_CAMERA` | `MiddleClick` |
| `INPUT_PHONE_NOTIFICATION_REJECT` | `RightClick` |
| `INPUT_GAME_MENU_LEFT` | `WheelUp` |
| `INPUT_GAME_MENU_LEFT` | `ArrowLeft` |
| `INPUT_GAME_MENU_RIGHT` | `WheelDown` |
| `INPUT_GAME_MENU_RIGHT` | `ArrowRight` |
| `INPUT_FRONTEND_NAV_DOWN` | `ArrowDown` |
| `INPUT_FRONTEND_MAP_NAV_DOWN` | `ArrowDown` |
| `INPUT_HUD_QUICK_SELECT_AUDIO_DOWN` | `ArrowDown` |
| `INPUT_INTERACT_OPTION2` | `ArrowDown` |
| `INPUT_SCRIPT_PAD_DOWN` | `ArrowDown` |
| `INPUT_SHOW_SWITCH_CHARACTER` | `Alt` |
| `INPUT_SCRIPT_RB` | `MiddleClick` |
| `INPUT_PARACHUTE_SMOKE` | `X` |
| `INPUT_ACCURATE_AIM` | `MiddleClick` |
| `INPUT_WEAPON_SPECIAL` | `H` |
| `INPUT_TAG_TARGET` | `LeftClick` |
| `INPUT_MELEE_ATTACK_COMBO` | `R` |
| `INPUT_MELEE_ATTACK_HOLD_ON` | `R` |
| `INPUT_MELEE_GRAPPLE_ATTACK_HOLD_ON` | `R` |
| `INPUT_MELEE_GRAPPLE_HOLD_ON` | `T` |
| `INPUT_MELEE_GRAPPLE_AUTO_GRAB` | `T` |
| `INPUT_VEH_ARTICULATED_ARM_ATTACHMENT` | `LeftClick` |
| `INPUT_INTERACT_LOCKON` | `RightClick` |
| `INPUT_ON_FOOT_RADIO_ON_OFF` | `E` |
| `INPUT_HUD_QUICK_SELECT_AUDIO_VOLUME_DECREASE` | `Minus` |
| `INPUT_HUD_QUICK_SELECT_AUDIO_VOLUME_INCREASE` | `Equals` |
| `INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_PREV` | `Tab if RICO_RADIO_WHEEL_OPEN` |
| `INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_NEXT` | `E` |
| `INPUT_FRONTEND_LEFT` | `ArrowLeft` |
| `INPUT_FRONTEND_RIGHT` | `ArrowRight` |
| `JF_PANEL` | `F2` |
| `JF_STEER` | `Mouse4` |
| `JF_GRIP` | `RightClick` |
| `JF_PUSH` | `LeftClick` |
| `JF_MAP_UP` | `ArrowUp` |
| `JF_MAP_DOWN` | `ArrowDown` |
