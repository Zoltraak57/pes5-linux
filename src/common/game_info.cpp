#include "app/app.h"

#include <SDL3/SDL_events.h>
#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cstdio>

#include "common/controls.h"
#include "common/options.h"
#include "common/settings_panel.h"
#include "host.h"

namespace game {
void InstallCaptureSignal();
void PadHook(int port, input::Pad& p);

void Init() { InstallCaptureSignal(); }
// the frame rate in the top left corner above LT; the on-screen controls are the activity's overlay, told here when a
// controller comes or goes
void Ui(double fps) {
    touch::Frame();
    settings_panel::Draw(fps);
    if (!game::Opt().fps_counter) return;
    ImGuiIO& io = ImGui::GetIO();
    float size = std::max(io.DisplaySize.y * 0.03f, 12.0f);
    char text[16];
    std::snprintf(text, sizeof(text), "%.0f FPS", fps);
    ImVec2 at(size * 0.5f, size * 0.25f);
    ImVec2 extent = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0, text);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(ImVec2(at.x - size * 0.25f, at.y), ImVec2(at.x + extent.x + size * 0.25f, at.y + extent.y),
                      IM_COL32(0, 0, 0, 120), size * 0.2f);
    // green near the cap (60 when unlimited), amber under it
    uint32_t cap = game::FrameCap(app::Get().fps_cap) ? game::FrameCap(app::Get().fps_cap) : 60;
    bool full = fps >= cap * 0.93;
    dl->AddText(ImGui::GetFont(), size, at, full ? IM_COL32(120, 230, 120, 230) : IM_COL32(240, 200, 90, 230), text);
}
}  // namespace game

// F1 or Back+Start toggles the settings panel; the renderer draws it over the frame while it is open
bool Event(const void* sdl_event) {
    return sdl_event && settings_panel::Event(*static_cast<const SDL_Event*>(sdl_event));
}

namespace {
// the controls' layout and bindings live in the settings file's tables: options hold flags and single values only
void ClampOptions() {
    app::Settings& s = app::Get();
    game::Options& o = game::Opt();
    s.render_percent = std::clamp(s.render_percent, 20u, 200u);
    if (s.aniso != 0 && s.aniso != 2 && s.aniso != 4 && s.aniso != 8 && s.aniso != 16) s.aniso = 0;
    if (o.msaa != 2 && o.msaa != 4) o.msaa = 0;
    o.frame_rate = std::min(o.frame_rate, 1u);
    o.shadow_quality = std::min(o.shadow_quality, uint32_t(game::kShadowHigh));
    o.aspect = std::min(o.aspect, 3u);
    o.camera_height = std::clamp(o.camera_height, 50u, 200u);
    o.camera_distance = std::clamp(o.camera_distance, 70u, 150u);
    o.controls_opacity = std::clamp(o.controls_opacity, 20u, 100u);
    o.camera_sensitivity = std::clamp(o.camera_sensitivity, 50u, 300u);
}
void LoadControls(const void* table) {
    ClampOptions();
    touch::LoadLayout(table);
    controls::LoadSettings(table, controls::Get());
}
void SaveControls(void* table) {
    touch::SaveLayout(table);
    controls::SaveSettings(table, controls::Get());
}
}  // namespace

// what the runtime asks of the game; strings must be set, hooks may stay null
const app::GameInfo app::kGame = {
    .title = L"Pro Evolution Soccer 5",     // window and splash
    .short_title = L"PES5",                 // message boxes
    .name = L"PES5",                        // window classes, crash dumps, handover event
    .log = "pes5",                          // log file prefix
    .settings = "settings.toml",            // settings file beside the exe
    .splash = L"splash",                    // optional splash.png or splash.bmp beside the exe
    .missing = L"Put the game in the assets folder: its disc image (.iso), or default.xbe with its files beside it.",
    .images = {{"default.xbe", "PES5"}},    // each recompiled xbe and its exe, for title launches
    .options = {{"msaa", nullptr, &game::Opt().msaa},  // game settings kept in the settings file
                {"smaa", &game::Opt().smaa, nullptr},
                {"fps_counter", &game::Opt().fps_counter, nullptr},
                {"frame_skip", &game::Opt().frame_skip, nullptr},
                {"shadow_quality", nullptr, &game::Opt().shadow_quality},
                {"aspect", nullptr, &game::Opt().aspect},
                {"controls_opacity", nullptr, &game::Opt().controls_opacity},
                {"camera_sensitivity", nullptr, &game::Opt().camera_sensitivity},
                {"camera_mode", nullptr, &game::Opt().camera_mode},
                {"frame_rate", nullptr, &game::Opt().frame_rate},
                {"camera_height", nullptr, &game::Opt().camera_height},
                {"camera_distance", nullptr, &game::Opt().camera_distance},
                {"hdr_output", &game::Opt().hdr_output, nullptr}},
    .load = LoadControls,                   // reads more from the settings file's toml::table
    .save = SaveControls,                   // writes more into it
    .init = game::Init,                     // after the settings load, before the window and boot
    .loaded = nullptr,                      // image in memory, before its entry point runs
    .window = nullptr,                      // the game window is up
    .message = nullptr,                     // window messages first; true takes one
    .ui = game::Ui,                         // ImGui drawing each frame
    .pad = game::PadHook,                   // changes a polled pad
    .rumble = nullptr,                      // changes a rumble before it is set
    .event = Event,                         // the settings panel's F1 and binding capture
};
