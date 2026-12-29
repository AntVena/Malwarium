// combat_copies.cpp: a worm's replication board on the fight's stage (combat_frame.h), drawn
// on the same shelf as its parent so the two read as one force rather than as a pet with UI
// stuck to it. The glyphs, their frame pairs and how one is seated are in
// core/ui/worm_replicas.h, shared with the idle habitat; only the fight's reading of them is
// here.
#include <algorithm>

#include "core/render/framebuffer.h"
#include "core/ui/combat_frame.h"
#include "core/ui/worm_replicas.h"
#include "generated/assets.h"

namespace mal {

namespace {

// How long a destroyed copy's dissolve plays, in anim-ticks: the impact punch's own window,
// so the pop and the recoil that caused it read as one beat.
constexpr int kReplicaDeathPeriod = kImpactPeriod;

// The slot pitch is cut from the PARENT'S OWN WIDTH, so a full board stands on the ground its
// parent does: at a fixed kReplicaSlotW three copies step 90px back from a worm drawn 56 wide.
// Floored, so a small parent's copies can still be counted.
int replicaSpan(int bandW) {
    return std::max(bandW / (kWormReplicaSlots + 1), kReplicaSlotW / 2);
}

}  // namespace

// One side's worm replicas, and the dissolve of a copy this turn destroyed. Over both fighters, so
// they read in front of the worm that made them.
//
// They stand BETWEEN the parent and the enemy, which is what a copy is for. Slot 0 is the front
// rank, at the parent's drawn edge, and later ones fall in behind, so gaining or losing one changes
// the BACK and slides nothing. The side that just acted plays the chomp pair.
void drawReplicaRow(Framebuffer& fb, const CombatFrame& f, const StageCues& cues,
                    StageSeat seat) {
    const bool local = seat == StageSeat::Local;
    const Combatant& c = f.at(seat);
    // WormKill names its side in Combat's player_/enemy_ terms, so it is rebound to the
    // local/rival roles the same way everything else on this screen is.
    const WormKill& kill = f.combat.lastWormKill();
    const bool killOnLocal = kill.onPlayer != f.flip;
    const bool dying = kill.happened && killOnLocal == local && f.v.hitBeat >= 0 &&
                       f.v.hitBeat < kReplicaDeathPeriod;
    const int n = c.wormReplicaCount + (dying ? 1 : 0);
    if (n <= 0) return;
    const bool swings = cues.at(seat).act == FighterAct::Swing;
    const int base = swings ? kReplicaAttackFrame : kReplicaIdleFrame;
    const SeatBand band = bandOf(f.stage, seat);
    const int span = replicaSpan(band.w);
    const int frontX = local ? band.x + band.w : band.x;
    const int stride = local ? -span : span;
    for (int i = 0; i < n; ++i) {
        const int cx = frontX + stride * i + stride / 2;
        // The dissolve takes the slot BEHIND the live board rather than the slot its
        // copy actually held, which is unknowable, since the array packs the moment one
        // dies. It reads as the board having lost its last rank, which is the true part.
        const bool ghost = dying && i == n - 1;
        const bool defender = ghost ? kill.defender : c.wormReplicas[i].defender;
        const SpriteData& s = defender ? ASSET_SPR_WORM_REPLICA_DEFEND
                                       : ASSET_SPR_WORM_REPLICA_ATTACK;
        const int frame = (ghost ? kReplicaDeathFrame : base) + (f.v.animBeat & 1);
        drawReplica(fb, {s, frame, cx, kCombatSpriteShelf, 1, 1});
    }
}

}  // namespace mal
