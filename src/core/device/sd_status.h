// sd_status.h: whether a microSD card is in, pushed by the platform tier (sd_esp32.h) to
// Game::setSdStatus. A host leaves it absent.
#pragma once

#include <cstdint>

namespace mal {

struct SdStatus {
    bool present = false;   // card mounted AND its filesystem is usable (round-trip)
    uint32_t sizeMB = 0;    // capacity in MB, 0 when absent/unknown
};

// Whether something is writing to the card, so it cannot be formatted under it. Busy is
// an update job holding the card.
enum class SdCardUse : uint8_t { Free, Busy };

// Where a CFG → DEVICE → FORMAT SD job stands. Idle is the confirm question;
// Working is latched from the operator's yes until the device tier reports back
// through Game::finishSdFormat, which lands Done or Failed for the screen to say.
enum class SdFormatState : uint8_t { Idle, Working, Done, Failed };

} // namespace mal
