// radio_status.h: which consumer owns the Wi-Fi radio. Several toggles can be on at once and only
// one of them can hold it, so the arbiter (platform/esp32/radio_arbiter.h) pushes the owner in
// (Game::setRadioOwner). Without it each CFG screen would report its own toggle as live. A host has
// no arbiter and reads None.
#pragma once

#include <cstdint>

namespace mal {

// In the arbiter's own priority order, lowest first. `Update` is the home-network
// association: the arbiter's top owner, and named for the job that raises it,
// because a running check or install is the only thing that ever does. There is no
// standing toggle behind it to name it after.
enum class RadioOwner : uint8_t { None, Scan, Capture, Link, Ap, Update };

// The player-facing name. Words, not colour: the System Info line reads the same
// in grayscale.
inline const char* radioOwnerName(RadioOwner o) {
    switch (o) {
        case RadioOwner::Scan: return "AUDIT SCAN";
        case RadioOwner::Capture: return "AUDIT CAPTURE";
        case RadioOwner::Link: return "LINK";
        case RadioOwner::Ap: return "PEDIA AP";
        case RadioOwner::Update: return "UPDATE";
        case RadioOwner::None: break;
    }
    return "IDLE";
}

} // namespace mal
