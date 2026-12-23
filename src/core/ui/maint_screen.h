// maint_screen.h (MAINT submenu): a 2-row list (Defrag / AV) whose actions either
// launch a non-interruptible process with a success/failure outcome, or hand off to the
// process's PLAYED method (whichever minigame content_arcade.h wires to it).
#pragma once

#include "core/content/content_arcade.h"
#include "core/model/maint_rules.h"
#include "core/model/pet_model.h"

namespace mal {

class Framebuffer;

// L2: two rows previewing current Fragmentation / debuff+ghost status.
void drawMaintList(Framebuffer& fb, const PetModel& m, int cursor, int beat);

// The PLAYED method's row as the action screen names it: the game wired to this
// process (content_arcade.h's kDefragPlayedGame / kAvPlayedGame), what one unit of it
// is, and where the shared difficulty dial stands.
struct PlayedRow {
    const char* name = "";
    const char* unit = "";
    const char* bitsUnit = nullptr;   // the game's Bits unit, if it has one
    ArcadeDifficulty difficulty = ArcadeDifficulty::Medium;
};

// L3 action screen: effect summary, the payment METHODS as a pick, and Run/Scan (or the
// gated line).
struct MaintActionView {
    MaintKind kind = MaintKind::Defrag;
    MaintMethod method = MaintMethod::Quick;      // the focused one
    MaintAnswer answer = MaintAnswer::CanRun;     // whether B would run it
    int cost = 0;                    // a Defrag's stage-scaled Bits (AV is free)...
    int walletBits = 0;              // ...shown against this
    int toolCount = 0;               // Defrag Tools held
    int defragCount = 0;             // this pet's running tally
    // The chance a QUICK run fails right now (Game::maintFailPct), drawn beside it with
    // what a failure costs.
    int failPct = 0;
    PlayedRow played;
};
void drawMaintAction(Framebuffer& fb, const PetModel& m, const MaintActionView& v);

// Running process: the disk map for that process animating over a progress bar (C
// ignored until it resolves). `t` 0..1.
void drawMaintProcess(Framebuffer& fb, MaintKind kind, float t);

// What a finished run did to the disk. Failed and Cleaned are the only two a ROLLED or
// BOUGHT run can reach; Partial belongs to the played one, whose board can come up short
// without that being a failure: no penalty, no care mistake, just a smaller clean.
enum class MaintOutcome : uint8_t { Failed, Cleaned, Partial };

// Outcome toast after the process resolves. `fragRemoved` is what actually came off:
// the fixed kDefragReduction/kAvReduction for a rolled or bought run, the run's own
// worth for a played one, which is why the toast prints a number instead of implying
// one. Ignored on Failed, which paid kMaintFailPenalty instead. `bitsEarned` is what a
// played defrag paid on top, drawn only when there is some.
void drawMaintOutcome(Framebuffer& fb, MaintKind kind, MaintOutcome outcome,
                      int fragRemoved, int bitsEarned = 0);

} // namespace mal
