// presets.h: the words that shape the device and the pet a scene is drawn on, and compose
// with any scene. tools/dump_frame.cpp's header lists them.
#pragma once
#include "session.h"

namespace mal::dump {

// Everything a tick has to see: vitals, unlocks, the rack, the theme. Before the beats.
void dressDevice(Session& session);

// What the beats would spend or move: armed buffs, a filled kit, a full bag. After them.
void dressPet(Session& session);

} // namespace mal::dump
