// The Linux host functions the renderer and the shared game sources ask for: app:: already holds the window, the
// executable's folder and the game files (sdk/runtime/app/main_linux.cpp), these are the thin adapters.
#include "host.h"

#include <SDL3/SDL.h>

#include "app/app.h"
#include "core/log.h"

namespace host {

SDL_Window* Window() { return static_cast<SDL_Window*>(app::Window()); }

// the desktop window is never taken from us: the render thread does not have to wait
bool Foreground() { return true; }

// one window, one surface for the whole run
uint32_t SurfaceEpoch() { return 0; }

std::filesystem::path FilesDir() { return app::ExeDir(); }

// assets sits beside the executable or a few folders above the build output; FindGame already found it there
std::filesystem::path GameDir() { return app::ExeDir() / "assets"; }

void Toast(const char* text) { LOGW("toast: %s", text ? text : ""); }

void ControlsSync(bool) {}

}  // namespace host
