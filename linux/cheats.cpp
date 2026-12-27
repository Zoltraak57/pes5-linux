// The Android build's cheats.cpp carries the Java panel's JNI exports; on Linux there is no cheat list to play and no
// JNI, so only the game's hook is kept.
#include "core/input.h"

namespace game {

void Cheats(input::Pad&) {}

}  // namespace game
