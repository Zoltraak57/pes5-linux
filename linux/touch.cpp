// There are no on-screen controls on the desktop, so the shared game sources' calls land here and do nothing.
// The controller and keyboard remain the only input.
#include "host.h"

namespace touch {

void Init() {}
void Set(uint32_t, uint32_t, float, float, float, float) {}
void Swipe(float, float) {}
void LoadLayout(const void*) {}
void SaveLayout(void*) {}
int Units() { return 0; }
void GetUnit(int, float& x, float& y, float& scale) {
    x = 0.5f;
    y = 0.5f;
    scale = 1.0f;
}
void SetUnit(int, float, float, float, bool) {}
void ResetUnits() {}
void Apply(input::Pad&) {}
void Frame() {}

}  // namespace touch
