#pragma once
#include <cstdint>
#include <filesystem>

#include <SDL3/SDL_events.h>

#include "core/input.h"

struct SDL_Window;

// the Linux host: the few services the renderer and shared game sources need from the host
namespace host {

SDL_Window* Window();               // the game window
bool Foreground();                  // always true on the desktop: the window is not put in the background for us
uint32_t SurfaceEpoch();            // constant on the desktop: the window outlives the surface
std::filesystem::path FilesDir();   // beside the executable: logs, settings, hdd, shader cache
std::filesystem::path GameDir();    // where assets/ was found
void Toast(const char* text);       // notifications go to the log
void ControlsSync(bool pad);        // no on-screen controls: nothing to sync

}  // namespace host

// the on-screen touch controls are no-ops on the desktop, so the shared game sources compile unchanged
namespace touch {

void Init();
void Set(uint32_t buttons, uint32_t analog, float lx, float ly, float rx, float ry);
void Swipe(float dx, float dy);
void LoadLayout(const void* table);
void SaveLayout(void* table);
int Units();
void GetUnit(int unit, float& x, float& y, float& scale);
void SetUnit(int unit, float x, float y, float scale, bool commit);
void ResetUnits();
void Apply(input::Pad& pad);
void Frame();

}  // namespace touch
