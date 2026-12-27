// Keyboard and controller bindings, stick dead zones and right stick sensitivity.
#include "common/controls.h"

#include <algorithm>
#include <cmath>

#include <SDL3/SDL_scancode.h>
#include <toml++/toml.hpp>

namespace controls {

namespace {

constexpr const char* kPadNames[kPadInputCount] = {
    "up", "down", "left", "right", "start", "back", "l3", "r3",
    "a", "b", "x", "y", "black", "white", "lt", "rt",
};
constexpr const char* kKeyNames[kKeyActionCount] = {
    "up", "down", "left", "right", "start", "back", "l3", "r3",
    "a", "b", "x", "y", "black", "white", "lt", "rt",
    "lx_neg", "lx_pos", "ly_neg", "ly_pos", "rx_neg", "rx_pos", "ry_neg", "ry_pos",
};
constexpr int kDefaultKey[kKeyActionCount] = {
    SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
    SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT,
    SDL_SCANCODE_SPACE, SDL_SCANCODE_K, SDL_SCANCODE_U, SDL_SCANCODE_I,
    SDL_SCANCODE_O, SDL_SCANCODE_L, SDL_SCANCODE_Q, SDL_SCANCODE_E,
    SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_S, SDL_SCANCODE_W,
    SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_8,
};

int ClampInt(int v, int lo, int hi) { return std::clamp(v, lo, hi); }

// a stored integer, ignoring wrong types and missing keys
bool StoredInt(const toml::table& t, const char* key, int64_t& out) {
    if (auto v = t[key].value<int64_t>()) {
        out = *v;
        return true;
    }
    return false;
}

}  // namespace

Controls::Controls() { Reset(*this); }

const char* PadName(int input) {
    return input >= 0 && input < kPadInputCount ? kPadNames[input] : "?";
}

const char* KeyActionName(int action) {
    return action >= 0 && action < kKeyActionCount ? kKeyNames[action] : "?";
}

int DefaultPad(int action) {
    return action >= 0 && action < kPadInputCount ? action : 0;
}

int DefaultKey(int action) {
    return action >= 0 && action < kKeyActionCount ? kDefaultKey[action] : 0;
}

void Reset(Controls& c) {
    for (int i = 0; i < kPadInputCount; i++) c.pad[size_t(i)] = DefaultPad(i);
    for (int i = 0; i < kKeyActionCount; i++) c.key[size_t(i)] = DefaultKey(i);
    c.deadzone_left = 0;
    c.deadzone_right = 0;
    c.right_sensitivity = 100;
}

void Clamp(Controls& c) {
    c.deadzone_left = ClampInt(c.deadzone_left, 0, 40);
    c.deadzone_right = ClampInt(c.deadzone_right, 0, 40);
    c.right_sensitivity = ClampInt(c.right_sensitivity, 50, 300);

    // Every action keeps one binding unique to it, even in a hand-edited file: invalid entries and duplicates give
    // way to the default, then to any free input.
    std::array<bool, kPadInputCount> usedPad{};
    for (int i = 0; i < kPadInputCount; i++) {
        int& v = c.pad[size_t(i)];
        if (v >= 0 && v < kPadInputCount && !usedPad[size_t(v)]) {
            usedPad[size_t(v)] = true;
        } else {
            v = -1;
        }
    }
    for (int i = 0; i < kPadInputCount; i++) {
        int& v = c.pad[size_t(i)];
        if (v >= 0) continue;
        const int fallback = DefaultPad(i);
        if (!usedPad[size_t(fallback)]) {
            v = fallback;
        } else {
            for (int p = 0; p < kPadInputCount; p++) {
                if (!usedPad[size_t(p)]) {
                    v = p;
                    break;
                }
            }
        }
        usedPad[size_t(v)] = true;
    }

    std::array<bool, SDL_SCANCODE_COUNT> usedKey{};
    for (int i = 0; i < kKeyActionCount; i++) {
        int& v = c.key[size_t(i)];
        if (v > 0 && v < SDL_SCANCODE_COUNT && !usedKey[size_t(v)]) {
            usedKey[size_t(v)] = true;
        } else {
            v = -1;
        }
    }
    for (int i = 0; i < kKeyActionCount; i++) {
        int& v = c.key[size_t(i)];
        if (v >= 0) continue;
        const int fallback = DefaultKey(i);
        if (fallback > 0 && fallback < SDL_SCANCODE_COUNT && !usedKey[size_t(fallback)]) {
            v = fallback;
        } else {
            for (int k = 1; k < SDL_SCANCODE_COUNT; k++) {
                if (!usedKey[size_t(k)]) {
                    v = k;
                    break;
                }
            }
        }
        usedKey[size_t(v)] = true;
    }
}

void AssignPad(Controls& c, int action, int physical) {
    if (action < 0 || action >= kPadInputCount || physical < 0 || physical >= kPadInputCount) return;
    for (int i = 0; i < kPadInputCount; i++) {
        if (i != action && c.pad[size_t(i)] == physical) {
            std::swap(c.pad[size_t(i)], c.pad[size_t(action)]);
            return;
        }
    }
    c.pad[size_t(action)] = physical;
}

void AssignKey(Controls& c, int action, int scancode) {
    if (action < 0 || action >= kKeyActionCount || scancode <= 0 || scancode >= SDL_SCANCODE_COUNT) return;
    for (int i = 0; i < kKeyActionCount; i++) {
        if (i != action && c.key[size_t(i)] == scancode) {
            std::swap(c.key[size_t(i)], c.key[size_t(action)]);
            return;
        }
    }
    c.key[size_t(action)] = scancode;
}

void ApplyDeadzone(int16_t& x, int16_t& y, int percent) {
    const int dz = ClampInt(percent, 0, 40);
    if (dz == 0) return;
    const double dead = dz / 100.0;
    // normalized to 0..1, both axes together so a diagonal keeps its direction
    double nx = double(x) / 32767.0;
    double ny = double(y) / 32767.0;
    const double mag = std::sqrt(nx * nx + ny * ny);
    if (mag <= dead) {
        x = 0;
        y = 0;
        return;
    }
    const double scale = (mag - dead) / (mag * (1.0 - dead));
    const double rx = std::clamp(nx * scale, -1.0, 1.0);
    const double ry = std::clamp(ny * scale, -1.0, 1.0);
    x = int16_t(std::clamp<long long>(std::llround(rx * 32767.0), -32768, 32767));
    y = int16_t(std::clamp<long long>(std::llround(ry * 32767.0), -32768, 32767));
}

void ApplyRightSensitivity(input::Pad& p, int percent) {
    const int pct = ClampInt(percent, 50, 300);
    if (pct == 100) return;
    const double scale = pct / 100.0;
    p.rx = int16_t(std::clamp<long long>(std::llround(double(p.rx) * scale), -32768, 32767));
    p.ry = int16_t(std::clamp<long long>(std::llround(double(p.ry) * scale), -32768, 32767));
}

input::Pad TransformPad(const input::Pad& raw, const Controls& c) {
    input::Pad out = raw;
    out.buttons = 0;
    for (auto& a : out.analog) a = 0;
    for (int action = 0; action < kPadInputCount; action++) {
        const int physical = c.pad[size_t(action)];
        if (physical < 0 || physical >= kPadInputCount) continue;
        // actions 0-7 are the digital buttons, 8-15 the analog ones; a binding may cross from one kind to the other
        const bool digitalAction = action < 8;
        if (physical < 8) {
            if (!(raw.buttons & (1u << physical))) continue;
            if (digitalAction) out.buttons |= uint16_t(1u << action);
            else out.analog[action - 8] = 0xFF;
        } else {
            const uint8_t value = raw.analog[physical - 8];
            if (digitalAction) {
                // a trigger pressed halfway, or a face/shoulder button, counts as the digital button held
                if (value >= 128) out.buttons |= uint16_t(1u << action);
            } else {
                out.analog[action - 8] = value;
            }
        }
    }
    ApplyDeadzone(out.lx, out.ly, c.deadzone_left);
    ApplyDeadzone(out.rx, out.ry, c.deadzone_right);
    return out;
}

void LoadSettings(const void* table, Controls& c) {
    Controls out;
    if (!table) {
        c = out;
        return;
    }
    const toml::table& root = *static_cast<const toml::table*>(table);
    const toml::table* ctrl = root["controls"].as_table();
    if (!ctrl) {
        c = out;
        return;
    }
    int64_t v = 0;
    if (StoredInt(*ctrl, "deadzone_left", v)) out.deadzone_left = int(std::clamp<int64_t>(v, 0, 40));
    if (StoredInt(*ctrl, "deadzone_right", v)) out.deadzone_right = int(std::clamp<int64_t>(v, 0, 40));
    if (StoredInt(*ctrl, "right_stick_sensitivity", v))
        out.right_sensitivity = int(std::clamp<int64_t>(v, 50, 300));
    if (const toml::table* kb = (*ctrl)["keyboard"].as_table()) {
        for (int i = 0; i < kKeyActionCount; i++) {
            if (StoredInt(*kb, KeyActionName(i), v) && v > 0 && v < SDL_SCANCODE_COUNT)
                out.key[size_t(i)] = int(v);
        }
    }
    if (const toml::table* pad = (*ctrl)["pad"].as_table()) {
        for (int i = 0; i < kPadInputCount; i++) {
            if (StoredInt(*pad, PadName(i), v) && v >= 0 && v < kPadInputCount)
                out.pad[size_t(i)] = int(v);
        }
    }
    Clamp(out);
    c = out;
}

void SaveSettings(void* table, const Controls& c) {
    if (!table) return;
    toml::table& root = *static_cast<toml::table*>(table);
    toml::table ctrl;
    ctrl.insert_or_assign("deadzone_left", int64_t(std::clamp(c.deadzone_left, 0, 40)));
    ctrl.insert_or_assign("deadzone_right", int64_t(std::clamp(c.deadzone_right, 0, 40)));
    ctrl.insert_or_assign("right_stick_sensitivity", int64_t(std::clamp(c.right_sensitivity, 50, 300)));
    toml::table kb;
    for (int i = 0; i < kKeyActionCount; i++) kb.insert_or_assign(KeyActionName(i), int64_t(c.key[size_t(i)]));
    ctrl.insert_or_assign("keyboard", std::move(kb));
    toml::table pad;
    for (int i = 0; i < kPadInputCount; i++) pad.insert_or_assign(PadName(i), int64_t(c.pad[size_t(i)]));
    ctrl.insert_or_assign("pad", std::move(pad));
    root.insert_or_assign("controls", std::move(ctrl));
}

Controls& Get() {
    static Controls controls;
    return controls;
}

}  // namespace controls
