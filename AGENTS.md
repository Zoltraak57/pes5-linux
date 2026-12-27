Design: PES5 for Linux x86-64

Date: 24 December 2026. Status: awaiting approval.

## Intent

Run the Android port of Pro Evolution Soccer 5 (the original Xbox version, statically recompiled) natively on Linux x86-64, with an in-game Settings panel, and test it on CachyOS. The result is Linux only.

## Starting point

From reading the code. No build has been attempted yet.

- `sdk/` already provides a Linux host: window, event loop, keyboard, controllers, audio and finding the game (files or ISO).
- There is no desktop build. `CMakeLists.txt` and `build.sh` only produce the Android APK.
- PES5's Linux renderer is not included. The Android Vulkan renderer (`native/vulkan.cpp`) talks to Android through a few functions (`native/host.h`), so it should carry over with limited changes.
- The Settings panel is written in Java (`SettingsDialog.java`) and cannot be reused. The options behind it and the camera code (`src/game/camera.cpp`) can.
- Keyboard and controller mappings are fixed in code. There is no rebinding or deadzone setting.
- `build.sh` needs `assets/default.xbe` before it can recompile.
- Game files are not in the zip.

## Goals and non-goals

Goals:

- A successful build on CachyOS and a playable game.
- A Settings panel with Graphics, Performance, Display and Controls tabs.
- Rebindable keyboard and controller, stick deadzone and right stick sensitivity.
- A tree without the Android code, with a README.

Non-goals for this stage:

- PKGBUILD, AppImage, CI and publishing on GitHub.
- XDG data folders. Settings and saves stay beside the executable.
- On-screen touch controls and the Cheats tab (its list is empty).
- Windows, and architectures other than x86-64.

Never:

- Upload or share game files, `generated/` or built binaries.

## Local setup (test machine, CachyOS)

Replace the paths in angle brackets.

```bash
sudo pacman -S --needed base-devel clang lld cmake ninja git vulkan-headers vulkan-icd-loader \
  vulkan-validation-layers shaderc libx11 libxext libxrandr libxcursor libxi libxss \
  libxkbcommon wayland wayland-protocols libpipewire libpulse alsa-lib

cd <project folder>
mkdir -p assets
ln -s "<path to your PES5 ISO>" assets/
# extract default.xbe from the same ISO into assets/ (for example with extract-xiso)
sha1sum assets/default.xbe
```

## Constraints

- Disc: Xbox release with title ID `0x4B4E0030`, matching `config/game.toml`.
- `sdk/` is not modified.
- The game counts on 60 frames a second. The 30 FPS option only draws fewer frames.
- Camera height and distance at 100% are the game's own. Menus and cut scenes are unchanged.
- According to `build.sh`, the first recompilation takes 15 to 60 minutes.

## Approaches

| Approach | Gains | Costs |
|---|---|---|
| Move the Android renderer and change it directly (chosen) | One copy of the code, existing graphics features come along | Some Android assumptions must be found and fixed |
| Write a new desktop renderer | Designed for desktop GPUs | Very large effort, new graphics bugs |
| Run the APK in Waydroid | No porting | Not a native Linux port |

## Design by stage

### 1. Build and boot

Add a Linux `CMakeLists.txt` and `build.sh` on top of the SDK, move the renderer to `src/d3d/`, and add the host functions it needs in `linux/`.

Done when all of these pass:

- The game boots to the main menu.
- Two full matches finish without a crash.
- Video, music and effects behave normally.
- Keyboard and controller work.
- Saves survive closing and reopening the game.
- Resizing, fullscreen and moving to another monitor do not stretch the picture.

### 2. Controls

- Rebinding for keyboard and controller. Assigning a used button swaps the two.
- Deadzone for each stick, 0 to 40%, default 0.
- Right stick sensitivity, 50 to 300%, default 100%.
- Bindings are saved in `settings.toml`. Broken or out-of-range values are ignored or clamped.

Done when automated tests for remapping and deadzone pass (they need no game files) and the bindings persist after a restart.

### 3. Settings panel

Drawn with Dear ImGui over the running game. F1 or Back+Start opens and closes it. The game receives no input while it is open.

- Graphics: render resolution (20 to 200%, default 100%), anti-aliasing (SMAA, MSAA 2x/4x), anisotropic filtering, HDR where the display supports it.
- Performance: frame rate (auto or 30), V-Sync, frame skip, shadow quality.
- Display: aspect ratio, camera height (50 to 200%), camera distance (70 to 150%), FPS counter.
- Controls: rebinding, deadzones, sensitivity.
- A Defaults button restores all values.

Done when every setting applies at once and persists after a restart.

### 4. Cleanup and documentation

Delete the Android app, Gradle files and `native/`, then write the README: packages, where to put the game, how to build, controls.

Done when a clean build succeeds, the tests pass and one match can be played.

## Risks

- The renderer has never been tried on desktop. Stage 1 is the least certain.
- A recent Clang or SDL3 on CachyOS may raise new errors.
- Game-specific bugs may need reverse engineering, with hard-to-predict effort.

## Left to the implementer

CMake details, the panel's layout and styling, and how the tests are arranged.
