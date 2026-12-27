# PES5 for Linux

Pro Evolution Soccer 5 (the original Xbox release, title ID `0x4B4E0030`)
statically recompiled and running natively on Linux x86-64. The game's x86 code
is translated ahead of time to native x86-64 C++, and the Xbox kernel,
Direct3D 8, DirectSound and XDK layer are implemented by the SDK in `sdk/`. The
renderer uses Vulkan through SDL3, with no emulator.

This repository does not contain the game. You must supply your own copy of
the Xbox disc image (`.iso`) and `default.xbe` from that image. Game files,
`generated/`, `out/` and packages in `dist/` are ignored by git and must not be
uploaded.

## Requirements

On CachyOS/Arch:

```bash
sudo pacman -S --needed base-devel clang lld cmake ninja git sdl3 glslang tomlplusplus \
  vulkan-headers vulkan-icd-loader vulkan-validation-layers shaderc \
  libx11 libxext libxrandr libxcursor libxi libxss libxkbcommon wayland \
  wayland-protocols libpipewire libpulse alsa-lib
```

A working Vulkan driver (Mesa or the vendor driver) is required at run time.
For the file picker used by the packages, install `zenity` or `kdialog`.
Building the packages also needs `appimagetool-bin` (provides `appimagetool`)
and `dpkg` (provides `dpkg-deb`).

## Game files

Put your own files in `assets/` in the repository root:

```bash
mkdir -p assets
cp /path/to/default.xbe assets/default.xbe
ln -s "/path/to/Pro Evolution Soccer 5.iso" "assets/Pro Evolution Soccer 5.iso"
```

`default.xbe` is needed for the first build because the recompiler generates
`generated/game/` from it. The disc image is needed to run the game; it can be
copied instead of symlinked. Only the Xbox release matching
`config/game.toml` (title ID `0x4B4E0030`) is supported; another release is
reported and will not match the recompiled code.

## Build

```bash
./build.sh
```

The first run recompiles `default.xbe` into `generated/game/` and can take 15 to
60 minutes. Later runs reuse that output and only rebuild the Linux executable
with Ninja. The executable is written to `out/build/pes5`.

Run it from the repository:

```bash
./out/build/pes5
```

The source build looks for `assets/` beside the executable or in its parent
folders (up to six levels), so running from `out/build/` finds the repository's
`assets/`. Settings, saves, logs and the shader cache are written beside the
executable, in `out/build/`.

## Packages

The AppImage and `.deb` packages contain only the executable, its private
libraries, the desktop entry and documentation. They do not contain the game
ISO or any game files.

```bash
./packaging/build-packages.sh
```

This writes:

- `dist/PES5-<version>-x86_64.AppImage` - portable single file
- `dist/pes5_<version>_amd64.deb` - Debian/Ubuntu package

Both formats use the same launcher (`packaging/launcher.sh`). It looks for the
PES5 ISO in this order:

1. `--iso PATH` (or a direct `path.iso` argument); the choice is remembered.
2. `PES5_ISO=/path/to/game.iso` (not remembered).
3. The previously used image, stored in `~/.config/pes5/iso`.
4. Beside an AppImage (`assets/`, `ISO/`, `iso/`), in the current folder and
   its `assets/`, `ISO/`, `iso/` subfolders.
5. `~/.local/share/pes5/assets/`.
6. `~/Downloads`, `~/Documents`, `~/Desktop`, `~/ISO`, `~/Games`, and
   removable media under `/run/media/$USER` and `/media/$USER`.
7. A file picker (`zenity` or `kdialog`), or a terminal prompt.

When several images are found, names containing PES, Pro Evolution, Winning
Eleven or WE5/WE9 are preferred; if the choice remains ambiguous, the picker
opens. `--help` lists the launcher options.

```bash
./dist/PES5-1.0.0-x86_64.AppImage
./dist/PES5-1.0.0-x86_64.AppImage --iso "/path/to/game.iso"
sudo apt install ./dist/pes5_1.0.0_amd64.deb
pes5 --iso "/path/to/game.iso"
```

The AppImage mount and `/usr/lib/pes5` are read-only, so the launcher copies
the executable into a writable user folder and runs it from there:

- `~/.local/share/pes5/pes5`
- `~/.local/share/pes5/assets/game.iso` (link to the selected image)
- `~/.local/share/pes5/settings.toml`
- `~/.local/share/pes5/hdd/` (game saves)
- `~/.local/share/pes5/logs/`
- `~/.config/pes5/iso` (selected image)

`$XDG_DATA_HOME/pes5` and `$XDG_CONFIG_HOME/pes5` are used when those variables
are set. The `.deb` installs `pes5` to `/usr/bin/pes5`, the game to
`/usr/lib/pes5/pes5`, and a desktop entry with an `application/x-cd-image`
association. See [`packaging/README.md`](packaging/README.md) for packaging
details and uninstall notes.

The packages are built against the host toolchain. The current CachyOS build
requires glibc 2.43 and libstdc++ 13 or newer at run time.

## Controls

F1 or **Back + Start** on a controller opens and closes the Settings panel.
While the panel is open the game receives no input.

Default keyboard layout:

| Action | Keys |
|---|---|
| Move (D-pad) | Arrow keys |
| Start / Back | Enter / Esc |
| A / B / X / Y | Space / K / U / I |
| Black / White | O / L |
| LT / RT | Q / E |
| Left stick | A / D (left/right), S / W (down/up) |
| Right stick | Numpad 4 / 6 (left/right), Numpad 2 / 8 (down/up) |
| L3 / R3 | Left Shift / Right Shift |

Controllers use SDL3's standard gamepad mapping (Xbox layout): D-pad, Start,
Back, L3, R3, A, B, X, Y, Black (RB), White (LB), LT, RT and both sticks. All
keyboard and controller bindings can be changed in the Settings panel.

## Settings panel

The panel is drawn with Dear ImGui over the running game. Changes apply
immediately and are saved to `settings.toml` as they are made. **Defaults**
restores all values; **Back** closes the panel.

- **Graphics**: render resolution (20-200%, default 100%), anti-aliasing (Off,
  SMAA, MSAA 2x, MSAA 4x), anisotropic filtering (game default, 2x, 4x, 8x,
  16x), HDR when supported by the display.
- **Performance**: frame rate (Auto or 30 FPS), V-Sync, frame skip, shadow
  quality (Off, Low, Medium, High).
- **Display**: aspect ratio (Original, 16:9, Stretch, Fill), camera height
  (50-200%, default 100%), camera distance (70-150%, default 100%), FPS
  counter.
- **Controls**: left and right stick dead zones (0-40%, default 0%), right
  stick sensitivity (50-300%, default 100%), and keyboard/controller
  rebinding. Assigning an input that is already used swaps the two actions.

## Tests

The automated controls tests need no game files, display or controller:

```bash
ctest --test-dir out/build --output-on-failure
```

## License

GPL-3.0-or-later. See [LICENSE](LICENSE). The SDK in `sdk/` is part of this
project; this repository contains no game code or assets.
