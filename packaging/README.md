# PES5 packages (AppImage and .deb)

The packages contain the Linux x86-64 game executable and its private
libraries. They do **not** contain the game disc image: the player supplies
their own Xbox release of Pro Evolution Soccer 5 (title ID `0x4B4E0030`).

## Build

Build the game first so `out/build/pes5` exists, then run:

```bash
./build.sh
./packaging/build-packages.sh
```

The packages are written to `dist/`:

- `dist/PES5-<version>-x86_64.AppImage` (portable, single file)
- `dist/pes5_<version>_amd64.deb` (Debian/Ubuntu)

Set `VERSION=1.2.3` to change the version. Packaging needs `appimagetool`
(`appimagetool-bin` on Arch), `dpkg-deb`, `ldd`, and network access the first
time `appimagetool` downloads its runtime. The AppImage and `.deb` are built
from `out/build/pes5`; the machine that builds them determines the minimum
glibc/libstdc++ version (the current CachyOS build needs glibc 2.43 and
libstdc++ 13 or newer).

## Running

The launcher looks for a PES5 `.iso` in this order:

1. `--iso PATH` (or a direct `path.iso` argument); the path is remembered.
2. `PES5_ISO=/path/to/game.iso` (not remembered).
3. The previously chosen image (`~/.config/pes5/iso`).
4. An image beside the AppImage (`assets/`, `ISO/`, `iso/`), the current
   folder (and its `assets/`, `ISO/`, `iso/`), `~/.local/share/pes5/assets/`.
5. `~/Downloads`, `~/Documents`, `~/Desktop`, `~/ISO`, `~/Games` (up to two
   folders deep), or removable media under `/run/media/$USER` and
   `/media/$USER` (up to three folders deep).
6. A file picker (zenity or kdialog), or a terminal prompt if no graphics
   dialog is available.

If several images are found, names containing PES, Pro Evolution, Winning
Eleven or WE5/WE9 are preferred; if the choice is still ambiguous and a
desktop dialog is available, the picker opens.

```bash
./PES5-1.0.0-x86_64.AppImage                      # finds the ISO
./PES5-1.0.0-x86_64.AppImage --iso /path/game.iso # choose and remember
sudo apt install ./pes5_1.0.0_amd64.deb           # Debian/Ubuntu
pes5 --iso /path/game.iso                         # after installing the deb
```

`--help` lists the launcher options; other arguments are passed to the game
(`--instance N` still works). The `.deb` also registers the desktop entry and
the `application/x-cd-image` association, so an ISO can be opened with PES5
from the file manager.

## Save and settings location

The AppImage mount and `/usr/lib/pes5` are read-only, so on first launch the
launcher copies the game executable into a writable user folder and runs it
from there:

- `~/.local/share/pes5/pes5` (or `$XDG_DATA_HOME/pes5/pes5`)
- `~/.local/share/pes5/assets/game.iso` (link to the chosen ISO)
- `~/.local/share/pes5/settings.toml`
- `~/.local/share/pes5/hdd/` (game saves)
- `~/.local/share/pes5/logs/`
- `~/.config/pes5/iso` (last chosen image)

Deleting `~/.local/share/pes5` resets packaged-game settings and saves; keep a
copy of `hdd/` to back up saves. A directly built `out/build/pes5` is
unaffected and still keeps its files beside the executable.

## Uninstall

- AppImage: delete the file and, if wanted, `~/.local/share/pes5` and
  `~/.config/pes5`.
- Deb: `sudo apt remove pes5` (or `sudo dpkg -r pes5`). User files in
  `~/.local/share/pes5` and `~/.config/pes5` are left in place.

## What is not in the packages

No ISO, XBE, recompiled game source (`generated/`), logs, saves, or test
files are copied into the packages. `dist/` must not be committed to git.
