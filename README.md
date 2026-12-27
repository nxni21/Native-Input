# Native Input

Native Input adds keyboard and mouse controls to GTA VI on stock PengVIn. Rebind actions in-game with **F2**, use the mouse to tap and swipe on the phone, and point at locations on the map. The add-on uses PengVIn’s built-in RICO input system. It requires neither TrueKeys nor a custom launcher.

**1.3.3-linux.22** · Linux x86-64 · PengVIn 0.3.3 (`868b0c82`) · Mod ABI 1.6

[Download jf-touch.zip](https://github.com/nxni21/Native-Input/releases/latest/download/jf-touch.zip) · [Release notes](releases/1.3.3-linux.22.md)

## Install or update

1. Close the game. Download **jf-touch.zip** from the release assets. The GitHub source archives require a build.
2. In PengVIn’s **Mods** tab, install the ZIP and enable the mod. For manual installation, extract the `jf-touch` folder into your configured mods directory. You should see `<mods>/jf-touch/mod.toml` alongside `libjf.so`. Keep the folder name when updating.
3. Enable **Keyboard and Mouse** in PengVIn. For a fresh profile, copy the included `keys.txt` to `~/.config/PengVIn/native-input/jf-touch.txt` and select it as the RICO key bindings file. Keep your existing profile if you are upgrading.
4. Restart PengVIn and press **F2** in-game. **Ctrl+F2** opens the panel if you have changed its shortcut.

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

## Customize controls

![Native Input keyboard and mouse bindings](F2-preview.png)

Search for an action or select a key on the diagram to see what uses it. Click a binding to replace it, **+** to add an alternate, or **×** to clear the row. Right-click removes one binding. Open **Settings → All actions** to see specialized controls.

- **Phone** — Middle-click to open, left-click to tap, drag to swipe, scroll with the wheel and right-click to go back. F3 toggles tracking.
- **Vehicles** — Hold Mouse 4 and move horizontally to steer. Hold X for the radio menu. Scroll between categories and use Tab and E to browse vehicle options.
- **Hotwiring** — Use the four movement keys for the left ring and the mouse for the right ring.
- **Gym** — Hold the right mouse button and move up or down. PengVIn retains its typing prompts.

## Build and test

Install Rust stable, GCC, pkg-config, Cairo development headers and the PengVIn SDK headers. From the repository root run `bash source/port/build.sh`. Append the path to your game executable to verify the supported function signatures. The build produces `jf-touch/libjf.so`.

For a fresh installation from a built checkout, `python3 install.py --check` previews the installer plan. The optional installer configures RICO and backs up settings. Read its prompts carefully if TrueKeys is installed.

## Credits and license

Linux adaptation of [jfmmm’s JF PC Native Controls](https://git.gtahub.st/jfmmm/jf-pc-native-controls), version 1.3.3 at `d0c7879795ae853cf8e7224a59cb2d51a32fca97`. Distributed under [GPL-3.0-or-later](LICENSE).
