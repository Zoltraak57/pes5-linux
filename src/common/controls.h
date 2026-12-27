// Keyboard and controller bindings, stick dead zones and right stick sensitivity. The mappings are permutations:
// assigning a key or button another action already uses swaps the two, so every action keeps one unique binding.
#pragma once

#include <array>
#include <cstdint>

#include "core/input.h"

namespace controls {

// the console pad's digital buttons (bits 0-7) and analog buttons (0-7), as the runtime reads them
enum PadInput : uint8_t {
    kPadUp = 0,
    kPadDown,
    kPadLeft,
    kPadRight,
    kPadStart,
    kPadBack,
    kPadL3,
    kPadR3,
    kPadA,
    kPadB,
    kPadX,
    kPadY,
    kPadBlack,
    kPadWhite,
    kPadLT,
    kPadRT,
    kPadInputCount
};

// keyboard actions: the 16 pad buttons, then the 8 directions of the two sticks
enum KeyAction : uint8_t {
    kKeyUp = 0,
    kKeyDown,
    kKeyLeft,
    kKeyRight,
    kKeyStart,
    kKeyBack,
    kKeyL3,
    kKeyR3,
    kKeyA,
    kKeyB,
    kKeyX,
    kKeyY,
    kKeyBlack,
    kKeyWhite,
    kKeyLT,
    kKeyRT,
    kKeyStickLXNeg,
    kKeyStickLXPos,
    kKeyStickLYNeg,
    kKeyStickLYPos,
    kKeyStickRXNeg,
    kKeyStickRXPos,
    kKeyStickRYNeg,
    kKeyStickRYPos,
    kKeyActionCount
};

struct Controls {
    std::array<int, kPadInputCount> pad{};  // action -> physical controller input
    std::array<int, kKeyActionCount> key{};  // action -> SDL_Scancode
    int deadzone_left = 0;     // 0 to 40 percent
    int deadzone_right = 0;    // 0 to 40 percent
    int right_sensitivity = 100;  // 50 to 300 percent
    Controls();
};

const char* PadName(int input);
const char* KeyActionName(int action);
int DefaultPad(int action);
int DefaultKey(int action);
void Reset(Controls& c);
void Clamp(Controls& c);

// Assigning a used binding swaps the two actions' bindings.
void AssignPad(Controls& c, int action, int physical);
void AssignKey(Controls& c, int action, int scancode);

void ApplyDeadzone(int16_t& x, int16_t& y, int percent);
void ApplyRightSensitivity(input::Pad& p, int percent);
// raw controller report to the game's report: bindings applied, then the two sticks' dead zones
input::Pad TransformPad(const input::Pad& raw, const Controls& c);

// settings.toml's [controls] table (void* avoids toml++ in this header)
void LoadSettings(const void* table, Controls& c);
void SaveSettings(void* table, const Controls& c);

Controls& Get();

}  // namespace controls
