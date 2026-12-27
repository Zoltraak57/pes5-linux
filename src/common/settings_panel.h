// The Linux settings panel: Dear ImGui over the running game, opened by F1 or Back+Start. The game gets no input
// while it is open; every value is applied as it changes and written to settings.toml when it is committed.
#pragma once

#include <SDL3/SDL_events.h>

namespace settings_panel {

bool Open();
void Draw(double fps);              // inside the ImGui frame, render thread
bool Event(const SDL_Event& event); // window thread; true when consumed

}  // namespace settings_panel
