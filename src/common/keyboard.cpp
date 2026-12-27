// The keyboard as the controller in port 1, on top of a real pad there if one is plugged in
#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "common/controls.h"
#include "common/settings_panel.h"
#include "core/input.h"

namespace game {

namespace {

enum Button : uint16_t {
    kUp = 1 << 0,
    kDown = 1 << 1,
    kLeft = 1 << 2,
    kRight = 1 << 3,
    kStart = 1 << 4,
    kBack = 1 << 5,
    kLeftThumb = 1 << 6,
    kRightThumb = 1 << 7,
};
enum Analog { kA, kB, kX, kY, kBlack, kWhite, kLeftTrigger, kRightTrigger };

// a pair of keys as one stick axis, the pad's own deflection kept when no key is down
int16_t Axis(const bool* keys, int neg, int pos, int16_t pad) {
    int v = (keys[pos] ? 32767 : 0) - (keys[neg] ? 32767 : 0);
    return v ? int16_t(v) : pad;
}

// XBE_PAD_SCRIPT: a file of "seconds buttons [seconds held]" lines, buttons joined by + (UP DOWN LEFT RIGHT START
// BACK A B X Y), held a tenth of a second by default and timed from the first poll; to reach a scene unattended
struct Press {
    double at, len;
    uint16_t buttons;
    uint8_t analogs;  // bit per Analog
};

std::vector<Press> LoadScript() {
    std::vector<Press> v;
    const char* path = std::getenv("XBE_PAD_SCRIPT");
    FILE* f = path ? std::fopen(path, "r") : nullptr;
    if (!f) return v;
    char line[160];
    while (std::fgets(line, sizeof(line), f)) {
        char names[96];
        Press p{0, 0.1, 0, 0};
        if (line[0] == '#' || std::sscanf(line, "%lf %95s %lf", &p.at, names, &p.len) < 2) continue;
        for (char* n = std::strtok(names, "+"); n; n = std::strtok(nullptr, "+")) {
            constexpr struct {
                const char* name;
                uint16_t button;
                int analog;
            } kNames[] = {{"UP", kUp, -1},       {"DOWN", kDown, -1}, {"LEFT", kLeft, -1}, {"RIGHT", kRight, -1},
                          {"START", kStart, -1}, {"BACK", kBack, -1}, {"A", 0, kA},        {"B", 0, kB},
                          {"X", 0, kX},          {"Y", 0, kY}};
            for (auto& k : kNames)
                if (!std::strcmp(n, k.name)) {
                    p.buttons |= k.button;
                    if (k.analog >= 0) p.analogs |= uint8_t(1 << k.analog);
                }
        }
        v.push_back(p);
    }
    std::fclose(f);
    return v;
}

void Script(input::Pad& p) {
    static const std::vector<Press> presses = LoadScript();
    if (presses.empty()) return;
    static const auto start = std::chrono::steady_clock::now();
    double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    p.connected = true;
    for (const Press& s : presses) {
        if (now < s.at || now >= s.at + s.len) continue;
        p.buttons |= s.buttons;
        for (int a = 0; a < 8; a++)
            if (s.analogs >> a & 1) p.analog[a] = 0xFF;
    }
}

// the keyboard over a pad: keys held add to it, the sticks keep the pad's deflection while no key is down
void Keyboard(input::Pad& p, const controls::Controls& c) {
    const bool* keys = SDL_GetKeyboardState(nullptr);
    if (!keys) return;
    p.connected = true;
    for (int action = 0; action < 16; action++) {
        const int key = c.key[size_t(action)];
        if (key <= 0 || key >= SDL_SCANCODE_COUNT || !keys[key]) continue;
        if (action < 8) p.buttons |= uint16_t(1u << action);
        else p.analog[action - 8] = 0xFF;
    }
    p.lx = Axis(keys, c.key[controls::kKeyStickLXNeg], c.key[controls::kKeyStickLXPos], p.lx);
    p.ly = Axis(keys, c.key[controls::kKeyStickLYNeg], c.key[controls::kKeyStickLYPos], p.ly);  // y up
    p.rx = Axis(keys, c.key[controls::kKeyStickRXNeg], c.key[controls::kKeyStickRXPos], p.rx);
    p.ry = Axis(keys, c.key[controls::kKeyStickRYNeg], c.key[controls::kKeyStickRYPos], p.ry);
}

}  // namespace

void Cheats(input::Pad& p);  // linux/cheats.cpp

// GameInfo::pad: the controller with its bindings and stick settings, the keyboard on port 1, then a cheat the panel
// is pressing. While the settings panel is open the game receives no input at all.
void PadHook(int port, input::Pad& p) {
    if (settings_panel::Open()) {
        // keep port 0 present as the keyboard makes it, so the title does not treat the panel as an unplugged pad
        if (port == 0) p.connected = true;
        p.buttons = 0;
        for (auto& a : p.analog) a = 0;
        p.lx = p.ly = p.rx = p.ry = 0;
        return;
    }
    const controls::Controls& c = controls::Get();
    p = controls::TransformPad(p, c);
    if (port == 0) Keyboard(p, c);
    controls::ApplyRightSensitivity(p, c.right_sensitivity);
    if (port != 0) return;
    Script(p);
    Cheats(p);
}

}  // namespace game
