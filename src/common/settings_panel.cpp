// The Linux settings panel: Dear ImGui over the running game, opened by F1 or Back+Start.
#include "common/settings_panel.h"

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cstdio>
#include <mutex>
#include <string>

#include <SDL3/SDL.h>
#include <imgui.h>

#include "app/app.h"
#include "common/controls.h"
#include "common/options.h"
#include "core/input.h"

namespace settings_panel {

namespace {

std::atomic<bool> g_open{false};
std::mutex g_mutex;  // panel values and capture state, shared by the window and render threads

enum class CaptureKind { None, Key, Pad };
struct Capture {
    CaptureKind kind = CaptureKind::None;
    int action = -1;
};
Capture g_capture;  // guarded by g_mutex
bool g_combo_latched = false;  // render thread only

const char* kLogicalNames[controls::kKeyActionCount] = {
    "Up", "Down", "Left", "Right", "Start", "Back", "L3", "R3",
    "A", "B", "X", "Y", "Black", "White", "LT", "RT",
    "Left stick left", "Left stick right", "Left stick down", "Left stick up",
    "Right stick left", "Right stick right", "Right stick down", "Right stick up",
};
const char* kPadNames[controls::kPadInputCount] = {
    "D-Pad Up", "D-Pad Down", "D-Pad Left", "D-Pad Right", "Start", "Back", "L3", "R3",
    "A", "B", "X", "Y", "RB (Black)", "LB (White)", "LT", "RT",
};
const char* kAntiAlias[] = {"Off", "SMAA", "MSAA 2x", "MSAA 4x"};
const char* kAniso[] = {"Game default", "2x", "4x", "8x", "16x"};
const int kAnisoValues[] = {0, 2, 4, 8, 16};
const char* kFrameRate[] = {"Auto", "30 FPS"};
const char* kShadow[] = {"Off", "Low", "Medium", "High"};
const char* kAspect[] = {"Original", "16:9", "Stretch", "Fill"};

void SaveNow() { app::Save(); }

void SetOpenLocked(bool open) {
    g_capture = {};
    g_open = open;
}

int PhysicalFromButton(uint8_t button) {
    switch (button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return controls::kPadUp;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return controls::kPadDown;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return controls::kPadLeft;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return controls::kPadRight;
        case SDL_GAMEPAD_BUTTON_START: return controls::kPadStart;
        case SDL_GAMEPAD_BUTTON_BACK: return controls::kPadBack;
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: return controls::kPadL3;
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return controls::kPadR3;
        case SDL_GAMEPAD_BUTTON_SOUTH: return controls::kPadA;
        case SDL_GAMEPAD_BUTTON_EAST: return controls::kPadB;
        case SDL_GAMEPAD_BUTTON_WEST: return controls::kPadX;
        case SDL_GAMEPAD_BUTTON_NORTH: return controls::kPadY;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return controls::kPadBlack;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return controls::kPadWhite;
        default: return -1;
    }
}

std::string KeyDisplay(int scancode) {
    const char* name = SDL_GetScancodeName(SDL_Scancode(scancode));
    return name && *name ? name : "Unbound";
}

template <typename T>
bool SliderRow(const char* label, T& value, int lo, int hi, const char* fmt) {
    int v = int(value);
    const bool changed = ImGui::SliderInt(label, &v, lo, hi, fmt);
    if (changed) value = T(v);
    // a drag is written when it is let go; a step from the keyboard right away
    if (ImGui::IsItemDeactivatedAfterEdit() || (changed && !ImGui::IsMouseDown(ImGuiMouseButton_Left))) SaveNow();
    return changed;
}

bool CheckRow(const char* label, bool& value) {
    const bool changed = ImGui::Checkbox(label, &value);
    if (changed) SaveNow();
    return changed;
}

bool ComboValue(const char* label, int& value, const char* const* items, int count) {
    int i = std::clamp(value, 0, count - 1);
    if (!ImGui::Combo(label, &i, items, count)) return false;
    value = i;
    return true;
}

void RestoreDefaults() {
    app::Settings& s = app::Get();
    game::Options& o = game::Opt();
    s.render_percent = 100;
    s.aniso = 0;
    s.vsync = true;
    o.msaa = 0;
    o.smaa = false;
    o.frame_skip = false;
    o.shadow_quality = game::kShadowHigh;
    o.frame_rate = 0;
    o.aspect = 0;
    o.camera_height = 100;
    o.camera_distance = 100;
    o.fps_counter = true;
    o.hdr_output = false;
    o.controls_opacity = 100;
    o.camera_sensitivity = 300;
    o.camera_mode = 0;
    controls::Reset(controls::Get());
}

void GraphicsTab() {
    app::Settings& s = app::Get();
    game::Options& o = game::Opt();
    SliderRow("Render resolution", s.render_percent, 20, 200, "%d%%");
    const app::Mode out = app::Output();
    ImGui::SameLine();
    ImGui::TextDisabled("%dx%d", int(out.width * s.render_percent / 100), int(out.height * s.render_percent / 100));

    int aa = o.msaa >= 4 ? 3 : o.msaa >= 2 ? 2 : o.smaa ? 1 : 0;
    if (ComboValue("Anti-aliasing", aa, kAntiAlias, 4)) {
        o.smaa = aa == 1;
        o.msaa = aa == 2 ? 2 : aa == 3 ? 4 : 0;
        SaveNow();
    }

    int an = 0;
    for (int i = 1; i < 5; i++)
        if (kAnisoValues[i] == int(s.aniso)) an = i;
    if (ComboValue("Anisotropic filtering", an, kAniso, 5)) {
        s.aniso = uint32_t(kAnisoValues[an]);
        SaveNow();
    }

    const bool hdr_supported = game::g_hdr_display.load();
    bool hdr = hdr_supported && o.hdr_output;
    ImGui::BeginDisabled(!hdr_supported);
    if (ImGui::Checkbox("HDR", &hdr)) {
        o.hdr_output = hdr;
        SaveNow();
    }
    ImGui::EndDisabled();
    if (!hdr_supported) {
        ImGui::SameLine();
        ImGui::TextDisabled("(display does not support HDR)");
    }
}

void PerformanceTab() {
    app::Settings& s = app::Get();
    game::Options& o = game::Opt();
    int rate = int(o.frame_rate);
    if (ComboValue("Frame rate", rate, kFrameRate, 2)) {
        o.frame_rate = uint32_t(rate);
        SaveNow();
    }
    CheckRow("V-Sync", s.vsync);
    CheckRow("Frame skip", o.frame_skip);
    int shadow = int(o.shadow_quality);
    if (ComboValue("Shadow quality", shadow, kShadow, 4)) {
        o.shadow_quality = uint32_t(shadow);
        SaveNow();
    }
}

void DisplayTab() {
    game::Options& o = game::Opt();
    int aspect = int(o.aspect);
    if (ComboValue("Aspect ratio", aspect, kAspect, 4)) {
        o.aspect = uint32_t(aspect);
        SaveNow();
    }
    SliderRow("Camera height", o.camera_height, 50, 200, "%d%%");
    SliderRow("Camera distance", o.camera_distance, 70, 150, "%d%%");
    CheckRow("FPS counter", o.fps_counter);
}

void KeyboardBindings() {
    controls::Controls& c = controls::Get();
    if (!ImGui::CollapsingHeader("Keyboard bindings", ImGuiTreeNodeFlags_DefaultOpen)) return;
    if (ImGui::BeginTable("##keyboard", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Key", ImGuiTableColumnFlags_WidthFixed,
                                180.0f * std::clamp(ImGui::GetIO().DisplaySize.y / 720.0f, 1.0f, 2.5f));
        ImGui::TableHeadersRow();
        for (int i = 0; i < controls::kKeyActionCount; i++) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(kLogicalNames[i]);
            ImGui::TableNextColumn();
            ImGui::PushID(i);
            if (g_capture.kind == CaptureKind::Key && g_capture.action == i) {
                ImGui::TextUnformatted("Press a key...");
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) g_capture = {};
            } else {
                const std::string name = KeyDisplay(c.key[size_t(i)]) + "##set";
                if (ImGui::Button(name.c_str(), ImVec2(-FLT_MIN, 0))) g_capture = {CaptureKind::Key, i};
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
}

void ControllerBindings() {
    controls::Controls& c = controls::Get();
    if (!ImGui::CollapsingHeader("Controller bindings", ImGuiTreeNodeFlags_DefaultOpen)) return;
    if (ImGui::BeginTable("##controller", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Button", ImGuiTableColumnFlags_WidthFixed,
                                180.0f * std::clamp(ImGui::GetIO().DisplaySize.y / 720.0f, 1.0f, 2.5f));
        ImGui::TableHeadersRow();
        for (int i = 0; i < controls::kPadInputCount; i++) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(kLogicalNames[i]);
            ImGui::TableNextColumn();
            ImGui::PushID(100 + i);
            if (g_capture.kind == CaptureKind::Pad && g_capture.action == i) {
                ImGui::TextUnformatted("Press a button...");
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) g_capture = {};
            } else {
                const int physical = std::clamp(c.pad[size_t(i)], 0, int(controls::kPadInputCount) - 1);
                const std::string name = std::string(kPadNames[physical]) + "##set";
                if (ImGui::Button(name.c_str(), ImVec2(-FLT_MIN, 0))) g_capture = {CaptureKind::Pad, i};
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
}

void ControlsTab() {
    controls::Controls& c = controls::Get();
    ImGui::TextUnformatted("Sticks");
    SliderRow("Left stick dead zone", c.deadzone_left, 0, 40, "%d%%");
    SliderRow("Right stick dead zone", c.deadzone_right, 0, 40, "%d%%");
    SliderRow("Right stick sensitivity", c.right_sensitivity, 50, 300, "%d%%");
    ImGui::Separator();
    KeyboardBindings();
    ControllerBindings();
}

void DrawPanel() {
    ImGuiIO& io = ImGui::GetIO();
    const float scale = std::clamp(io.DisplaySize.y / 720.0f, 1.0f, 2.5f);
    const float w = std::min(660.0f * scale, io.DisplaySize.x * 0.62f);
    const float h = std::min(540.0f * scale, io.DisplaySize.y * 0.85f);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_Always);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_NoSavedSettings;
    if (!ImGui::Begin("Settings", nullptr, flags)) {
        ImGui::End();
        return;
    }
    ImGui::SetWindowFontScale(scale);

    const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
    const float tab = ImGui::GetFrameHeightWithSpacing();
    const float body = std::max(60.0f, ImGui::GetContentRegionAvail().y - footer - tab);
    bool close = false;
    if (ImGui::BeginTabBar("##settings_tabs")) {
        if (ImGui::BeginTabItem("Graphics")) {
            ImGui::BeginChild("##graphics", ImVec2(0, body), false);
            GraphicsTab();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Performance")) {
            ImGui::BeginChild("##performance", ImVec2(0, body), false);
            PerformanceTab();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Display")) {
            ImGui::BeginChild("##display", ImVec2(0, body), false);
            DisplayTab();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Controls")) {
            ImGui::BeginChild("##controls", ImVec2(0, body), false);
            ControlsTab();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::Separator();
    ImGui::TextDisabled("Changes are saved as you make them");
    const float bw = 90.0f * scale;
    const float right = bw * 2.0f + ImGui::GetStyle().ItemSpacing.x;
    ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - right);
    if (ImGui::Button("Back", ImVec2(bw, 0))) close = true;
    ImGui::SameLine();
    if (ImGui::Button("Defaults", ImVec2(bw, 0))) {
        RestoreDefaults();
        SaveNow();
    }
    ImGui::End();
    if (close) SetOpenLocked(false);
}

// Back+Start on any controller opens and closes the panel, read from the raw pads so it works even in menus
void PollComboLocked() {
    if (g_capture.kind != CaptureKind::None) return;
    bool back = false, start = false;
    for (int port = 0; port < 4; port++) {
        input::Pad p = input::Read(port);
        if (!p.connected) continue;
        back |= (p.buttons & (1u << 5)) != 0;
        start |= (p.buttons & (1u << 4)) != 0;
    }
    if (back && start) {
        if (!g_combo_latched) {
            g_combo_latched = true;
            SetOpenLocked(!g_open.load());
        }
    } else {
        g_combo_latched = false;
    }
}

}  // namespace

bool Open() { return g_open.load(); }

void Draw(double) {
    std::lock_guard lock(g_mutex);
    PollComboLocked();
    if (!g_open.load()) return;
    DrawPanel();
}

bool Event(const SDL_Event& e) {
    std::lock_guard lock(g_mutex);
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_F1 && !e.key.repeat) {
        SetOpenLocked(!g_open.load());
        return true;
    }
    if (!g_open.load() || g_capture.kind == CaptureKind::None) return false;
    if (g_capture.kind == CaptureKind::Key && e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        controls::AssignKey(controls::Get(), g_capture.action, int(e.key.scancode));
        g_capture = {};
        SaveNow();
        return true;
    }
    if (g_capture.kind == CaptureKind::Pad) {
        if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.down) {
            const int physical = PhysicalFromButton(e.gbutton.button);
            if (physical >= 0) {
                controls::AssignPad(controls::Get(), g_capture.action, physical);
                g_capture = {};
                SaveNow();
                return true;
            }
        } else if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e.gaxis.value > 16000) {
            int physical = -1;
            if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) physical = controls::kPadLT;
            else if (e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) physical = controls::kPadRT;
            if (physical >= 0) {
                controls::AssignPad(controls::Get(), g_capture.action, physical);
                g_capture = {};
                SaveNow();
                return true;
            }
        }
    }
    return false;
}

}  // namespace settings_panel
