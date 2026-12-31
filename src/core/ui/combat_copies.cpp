// combat_copies.cpp: a worm's swarm on the fight's stage (combat_frame.h): its defenders on the
// shelf before it, its attackers all over the rival. The glyphs, their frame pairs and how one is seated are in
// core/ui/worm_replicas.h, shared with the idle habitat; only the fight's reading of them is
// here.
#include <algorithm>

#include "core/render/framebuffer.h"
#include "core/model/worm_replicas.h"
#include "core/ui/combat_frame.h"
#include "core/ui/worm_replicas.h"
#include "generated/assets.h"

namespace mal {

namespace {

// How long a destroyed copy's dissolve plays, in anim-ticks: the impact punch's own window,
// so the pop and the recoil that caused it read as one beat.
constexpr int kReplicaDeathPeriod = kImpactPeriod;

// A defender's pitch, cut from its PARENT'S OWN WIDTH so a full rank stands on the ground its parent
// does. They overlap, as a crowd does, but never so far that one hides the next.
constexpr int kDefenderPitchMin = 9;
int defenderPitch(int bandW) {
    return std::max(bandW / (kWormReplicaSlots + 1), kDefenderPitchMin);
}

// Where an attacker clings to the body it is on: how far across it, and how far up. Scattered and
// overlapping, since a tidy row would not read as an infestation. Fixed, so one lost moves none of
// the rest.
struct Cling { int acrossPct, up; };
constexpr Cling kClings[] = {{30, 0}, {72, 5}, {50, 14}, {14, 11}, {86, 19}};
static_assert(sizeof(kClings) / sizeof(kClings[0]) == kWormReplicaSlots);

}  // namespace

// One side's swarm, and the dissolve of the copies this turn destroyed. Over both fighters.
//
// Defenders stand BETWEEN the parent and the enemy, slot 0 at the parent's drawn edge and later ones
// behind it. Attackers are on the enemy. Each kind counts its own slots, so gaining or losing a copy
// changes the last one and slides nothing. The side that just acted plays the chomp pair.
void drawReplicaRow(Framebuffer& fb, const CombatFrame& f, const StageCues& cues,
                    StageSeat seat) {
    const bool local = seat == StageSeat::Local;
    const Combatant& c = f.at(seat);
    // WormKill names its side in Combat's player_/enemy_ terms, so it is rebound to the
    // local/rival roles the same way everything else on this screen is.
    const WormKill& kill = f.combat.lastWormKill();
    const bool dying = kill.happened() && (kill.onPlayer != f.flip) == local &&
                       f.v.hitBeat >= 0 && f.v.hitBeat < kReplicaDeathPeriod;
    const int live = cues.at(seat).act == FighterAct::Swing ? kReplicaAttackFrame
                                                            : kReplicaIdleFrame;
    const SeatBand home = bandOf(f.stage, seat);
    const SeatBand host = bandOf(f.stage, local ? StageSeat::Rival : StageSeat::Local);
    // The dead take the slots BEHIND the live of their kind, since the array packs the moment one
    // dies.
    const auto drawKind = [&](ReplicaRole role, int dead, const SpriteData& s, auto&& seated) {
        const int alive = wormReplicaCount(c, role);
        const int n = std::min(alive + (dying ? dead : 0), kWormReplicaSlots);
        for (int i = 0; i < n; ++i) {
            const int frame = (i < alive ? live : kReplicaDeathFrame) + (f.v.animBeat & 1);
            const auto [cx, up] = seated(i);
            drawReplica(fb, {s, frame, cx, kCombatSpriteShelf - up, 1, 1});
        }
    };
    struct Spot { int cx, up; };
    drawKind(ReplicaRole::Defender, kill.defenders, ASSET_SPR_WORM_REPLICA_DEFEND, [&](int i) {
        const int pitch = defenderPitch(home.w);
        const int back = pitch * i + pitch / 2;
        return Spot{local ? home.x + home.w - back : home.x + back, 0};
    });
    drawKind(ReplicaRole::Attacker, kill.attackers, ASSET_SPR_WORM_REPLICA_ATTACK, [&](int i) {
        const int across = host.w * kClings[i].acrossPct / 100;
        // From the near edge, whichever side the host stands on.
        return Spot{local ? host.x + across : host.x + host.w - across, kClings[i].up};
    });
}

}  // namespace mal
