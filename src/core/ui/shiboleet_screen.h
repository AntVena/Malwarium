// shiboleet_screen.h: the guardian encounter: a HAIL, a RIDDLE (in the middle band), a VERDICT.
// Something has to arrive before it asks, and make something of the answer after.
// What is SPOKEN arrives already enciphered (ShiboleetMeeting) and what is SEEN is plain, so a
// player with no Cant still sees it waiting, or blocking the way. Nothing here knows the cipher.
// All three carry the Cant strip along the foot: the nonsense is FINITE, and each boxed letter is a
// sigil that now reads plainly above.
#pragma once

#include <cstdint>

#include "core/content/areas/area_defs.h"   // GuardianOutcome
#include "core/content/content_riddles.h"   // kRiddleReplies: the row count is content's
#include "core/render/swarm.h"              // SwarmView: the guardian's body is a flock

namespace mal {

class Framebuffer;

// THE GUARDIAN'S CELL. Public because the engine resets the flock into a box this size
// (Game::startShiboleet). Creature-sized: a swarm over the whole panel reads as static, and density
// is what makes it a body.
constexpr int kGuardianCellW = 132;
constexpr int kGuardianCellH = 58;

// Under kSwarmMarksMax. Fills the cell and still has a middle; more would be a blob.
constexpr int kGuardianSwarmMarks = 26;

// On all three screens.
struct GuardianView {
    const char* name = "";           // the header
    // What it is seen doing: plain, and dim.
    const char* demeanour = "";
    // Bit i: 'A'+i reads plain.
    uint32_t sigils = 0;
    // Its body, on the hail and the verdict.
    const SwarmView* swarm = nullptr;
};

// What it SAYS and then asks, both enciphered.
struct RiddleView {
    const char* greeting = "";
    const char* riddle = "";
    // kRiddleReplies of them, enciphered, as shown.
    const char* const* replies = nullptr;
    int cursor = 0;
    // 0..1 of the answer clock. Silence is an answer, so it has to SHOW it is running out.
    float holdFrac = 0.0f;
};
void drawShiboleet(Framebuffer& fb, const GuardianView& g, const RiddleView& r);

// One beat to look at what stopped the walk. `shakes` is the unspent purse, and the foot says that
// a captured handshake buys a sigil, which nothing else on the device explains.
void drawShiboleetHail(Framebuffer& fb, const GuardianView& g, const char* greeting,
                       int shakes);

// The body stays, flying under the mood the answer put it in.
struct VerdictView {
    // Picks the banner, a distinct WORD per outcome.
    GuardianOutcome outcome = GuardianOutcome::Pleased;
    // The colour warns and B is named for the fight: nobody is told "B CONTINUE" and handed a boss.
    bool fights = false;
    const char* speech = "";         // what it SAYS, enciphered like every screen here
    // The plain stat line ("+6 HAPPY  -4 FRAG") and the consequence in words. Either may be empty.
    const char* ledger = "";
    const char* flavor = "";
};
void drawShiboleetVerdict(Framebuffer& fb, const GuardianView& g, const VerdictView& v);

}  // namespace mal
