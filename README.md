# PES5 - Xbox Recomp

An unofficial native Linux (x86-64) port of the original Xbox version of **Pro Evolution Soccer 5**, with higher internal resolution, configurable camera and aspect ratio, and an in-game settings panel.

This port was created using the [XboxXBE-Recomp](https://github.com/TGP482/XboxXBE-Recomp) SDK. Its Android base is the [PES5-Android](https://github.com/datfooldive/PES5-Android) port.

> [!IMPORTANT]
> This port targets Linux x86-64 only and needs a Vulkan-capable GPU. AppImage and `.deb` builds made on CachyOS require glibc 2.43 and libstdc++ 13 or newer at run time.

> [!NOTE]
> This project does not include any game assets. You must provide the files from your own legally acquired Xbox release of the game (title ID `0x4B4E0030`).

## Screenshots

| Title screen | Team select |
| --- | --- |
| ![Title screen](docs/screenshots/title.png) | ![Team select](docs/screenshots/select-team.png) |
| **Match** | **In-game settings panel** |
| ![Match gameplay](docs/screenshots/match.png) | ![Settings panel](docs/screenshots/settings.png) |

## Installation

### AppImage
1. Make the AppImage executable and run it.
2. Point it at your disc image with `--iso /path/to/game.iso`, or put the `.iso` beside the AppImage, in `~/Downloads`, or in `~/Documents` and let the launcher find it.
3. The first launch remembers the chosen image and starts the game. Press <kbd>F1</kbd> or **Back + Start** on a controller to open the settings.

### Debian / Ubuntu
1. Install the package with `sudo apt install ./pes5_1.0.0_amd64.deb` (or `sudo dpkg -i`).
2. Run `pes5 --iso /path/to/game.iso`, or copy the ISO to `~/Downloads` and run `pes5`.
3. Press <kbd>F1</kbd> or **Back + Start** to open the settings.

### From source
1. Put your `default.xbe` and disc image in `assets/`:

   ```bash
   mkdir -p assets
   cp /path/to/default.xbe assets/default.xbe
   ln -s "/path/to/Pro Evolution Soccer 5.iso" "assets/Pro Evolution Soccer 5.iso"
   ```
2. Run `./build.sh`. The first build recompiles `default.xbe` into native code and can take 15 to 60 minutes.
3. Run `./out/build/pes5` from the repository.

## Features

- **Native Linux build** - The original Xbox x86 code is statically recompiled to x86-64 and runs natively with a Vulkan renderer through SDL3. No emulator is involved.
- **Render resolution** - Internal resolution scaling from 20% to 200%.
- **Anti-aliasing** - SMAA and MSAA 2x or 4x.
- **Anisotropic filtering** - Game default, 2x, 4x, 8x and 16x.
- **HDR** - Output HDR when the display supports it.
- **Performance options** - Frame rate (Auto or 30 FPS), V-Sync, frame skip and shadow quality.
- **Display options** - Aspect ratio (Original, 16:9, Stretch, Fill), match camera height and distance, and an FPS counter.
- **In-game settings panel** - Dear ImGui panel with Graphics, Performance, Display and Controls tabs, plus a Defaults button.
- **Controls** - Rebindable keyboard and controller, stick dead zones and right stick sensitivity. Assigning a used input swaps the two actions.
- **Saves** - In-game saving works normally; saves and settings stay in the game's data folder.
- **Packages** - Builds an AppImage and `.deb` without bundling the ISO. The launcher finds the player's own disc image or asks for it.

## Controls

Default keyboard layout:

| Action | Keys |
| --- | --- |
| Move (D-pad) | Arrow keys |
| Start / Back | Enter / Esc |
| A / B / X / Y | Space / K / U / I |
| Black / White | O / L |
| LT / RT | Q / E |
| Left stick | A / D (left/right), S / W (down/up) |
| Right stick | Numpad 4 / 6 (left/right), Numpad 2 / 8 (down/up) |
| L3 / R3 | Left Shift / Right Shift |

Controllers use SDL3's standard gamepad mapping (Xbox layout). F1 or **Back + Start** opens and closes the settings panel; while it is open the game receives no input. All bindings can be changed in the Controls tab.

## Requirements

- **Linux**: x86-64, with a Vulkan driver (Mesa or the vendor driver)
- **For building and running from source** (CachyOS/Arch):

  ```bash
  sudo pacman -S --needed base-devel clang lld cmake ninja git sdl3 glslang tomlplusplus \
    vulkan-headers vulkan-icd-loader vulkan-validation-layers shaderc \
    libx11 libxext libxrandr libxcursor libxi libxss libxkbcommon wayland \
    wayland-protocols libpipewire libpulse alsa-lib
  ```

- **For packaging**: `appimagetool-bin` (provides `appimagetool`) and `dpkg` (provides `dpkg-deb`)
- **For the file picker**: `zenity` or `kdialog`

## Building

Place `default.xbe` in `assets/` (and the disc image there too), then:

```bash
./build.sh
```

The first run recompiles the XBE into `generated/game/`, which can take 15 to 60 minutes. Later runs reuse that output and rebuild only the executable with Ninja. The executable is written to `out/build/pes5`.

Run the tests:

```bash
ctest --test-dir out/build --output-on-failure
```

Build the packages:

```bash
./packaging/build-packages.sh
```

This writes `dist/PES5-1.0.0-x86_64.AppImage` and `dist/pes5_1.0.0_amd64.deb`. The packages contain the executable, private libraries, desktop entry and documentation, but never the game ISO, `default.xbe` or `generated/`. The launcher checks `--iso`, `PES5_ISO`, the previous choice, beside the AppImage, `~/Downloads`, `~/Documents`, `~/Desktop` and removable media, then opens a file picker. See [`packaging/README.md`](packaging/README.md) for details.

For source builds, `settings.toml`, `hdd/`, `logs/` and `shadercache/` are written beside the executable (`out/build/`). Packaged builds run from `~/.local/share/pes5/` (or `$XDG_DATA_HOME/pes5/`) so the read-only AppImage mount and `/usr/lib/pes5` never block saves; the chosen ISO path is stored in `~/.config/pes5/iso`.

## Layout

| path | |
| --- | --- |
| `src/` | Game host code: Vulkan renderer, camera, input hooks, settings panel, controls and shared options |
| `linux/` | Linux host adapters: window services, desktop touch no-ops and the no-op cheat hook |
| `sdk/` | XboxXBE-Recomp runtime and XDK implementation, with the Linux runtime |
| `config/game.toml` | Recompiler input for `default.xbe` (title ID `0x4B4E0030`) |
| `packaging/` | AppImage and `.deb` build script, launcher, desktop entry, icon and packaging notes |
| `tools/host/` | The recompiler as a PC tool, built by `build.sh` |
| `tests/` | Automated controls and settings round-trip tests |

## Credits

- [TGP482](https://github.com/TGP482) for [XboxXBE-Recomp](https://github.com/TGP482/XboxXBE-Recomp), the recompiler and runtime SDK this port is built on.
- [datfooldive](https://github.com/datfooldive) for [PES5-Android](https://github.com/datfooldive/PES5-Android), the Android base of this port, and its related Android host and Vulkan renderer work in [Black-Android](https://github.com/datfooldive/Black-Android), [DW5-Android](https://github.com/datfooldive/DW5-Android) and [The-Warriors-Android](https://github.com/datfooldive/The-Warriors-Android).
- [SDL](https://github.com/libsdl-org/SDL), [glslang](https://github.com/KhronosGroup/glslang), [toml++](https://github.com/marzer/tomlplusplus), [Dear ImGui](https://github.com/ocornut/imgui) and [VulkanMemoryAllocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator).

## Legal

Pro Evolution Soccer 5 is © 2005 Konami. This is a fan project and is not affiliated with or endorsed by Konami or the game's rights holders. All trademarks belong to their respective owners.
