// radio_band.h: what the Hacker face's radio lists (LINK, PEERS, HOME NET) say about the
// radio they fill from: the context line under the title, and the two lines an empty list
// shows. An empty list means one thing when something else holds the radio and another when
// nobody is around, so both name the holder.
//
// Each screen passes what can hold the radio against ITS consumer (RadioArbiter's
// priority): the AP outranks all three, and an armed capture outranks only the scan that
// fills HOME NET, because LINK preempts it.
#pragma once

#include <cstdint>

namespace mal {

class Framebuffer;

enum class RadioBlock : uint8_t { None, Ap, Capture };

// The context line and the rule under it. `running` is the word for the radio doing this
// screen's own job.
void drawRadioBand(Framebuffer& fb, RadioBlock block, const char* running);

struct RadioEmptyCopy {
    const char* blocked;     // the first line while something else has the radio
    const char* nobody;      // ...and while it is ours and has heard nothing
    const char* detail = "LISTENING...";   // the second line under `nobody`
};
void drawRadioEmpty(Framebuffer& fb, int y, RadioBlock block, const RadioEmptyCopy& copy);

}  // namespace mal
