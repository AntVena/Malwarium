// The Worm family: the line that fights with a BOARD and not a swing. Its rows are weak on their
// own by design: the damage and the cover are the copies it puts on the screen (content_moves.cpp's
// "worm" track, content_passives.h's Shared Resources).
// Its egg is EARNED: line-select offers it once the archive holds two of one species.
// Everything up to the Script row CRAWLS, and both Daemons leave the floor. That is the line's
// payoff. Drawn by tools/gen_worm_art.py, to assets/CREATURE_VISUAL_RULES.md.
#pragma once

#include "core/content/defs.h"
#include "tunables.h"

namespace mal {

inline constexpr CreatureDef kWormCreatures[] = {
    // The sheet is the resting loop and the hatch one-shot both, so frames 0-2 must all read as
    // sealed: idleFrame() blinks to frame 2 at rest.
    {"vermicell", "Vermicell", Stage::BootSector, "SPR_PET_EGG_WORM_HATCH", "nodeatode",
     nullptr, nullptr, 100, 100, "worm",
     "A soft translucent capsule with one worm coiled inside it, endlessly chasing a single loose byte around the shell wall.",
     "Worm eggs / a payload waiting on a host",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Attack, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Static,
     // Only to breathe at half the shared idleFrame() cadence.
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/2, /*holdBeats=*/2}}},
    // The slots alternate from the first one. A worm of nothing but attacks spawns only attacking
    // copies, and those multiply by the floor with no defender behind them.
    {"nodeatode", "Nodeatode", Stage::Process, "SPR_PET_NODEATODE", "rootgrub",
     nullptr, nullptr, 100, 100, "worm",
     "A thread-thin nematode that chews from one node to the next. Small, slow, and by morning there is never just the one.",
     "Worms / self-replicating network propagation",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Ground,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/4, /*holdBeats=*/2},
                {"attack", /*row=*/1, /*frames=*/4},
                {"droop", /*row=*/2, /*frames=*/2, /*holdBeats=*/3},
                {"weak", /*row=*/3, /*frames=*/2, /*holdBeats=*/3},
                {"walk", /*row=*/4, /*frames=*/4, /*holdBeats=*/2}}},
    // The care branch resolves here, a stage later than the line's shape might suggest: one Script
    // row, two Daemons.
    // It is also the only row that diverts to Trojan at Script->Daemon, so the divert costs the hop
    // off the floor the whole line climbs toward. Both targets are Daemons and a care BRANCH
    // (creatures/trojan/line.h): the raise picks which, the divert only whose line.
    {"rootgrub", "Rootgrub", Stage::Script, "SPR_PET_ROOTGRUB", nullptr,
     /*good=*/"shenloop", /*bad=*/"threadbore", 100, 100, "worm",
     "A thumb-thick grub that has stopped chewing between nodes and started chewing through them. Its mouth is the widest part of it now, and it has not settled whether to go on growing out or start growing up.",
     "Resource-exhausting payloads / a worm that trades reach for appetite",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Defend},
     /*evolvesToTrojanId=*/"coaxeel", /*evolvesToTrojanBadId=*/"usbasilisk",
     Locomotion::Ground,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/4, /*holdBeats=*/2},
                {"attack", /*row=*/1, /*frames=*/4},
                {"droop", /*row=*/2, /*frames=*/2, /*holdBeats=*/3},
                {"weak", /*row=*/3, /*frames=*/2, /*holdBeats=*/3},
                {"walk", /*row=*/4, /*frames=*/4, /*holdBeats=*/2}}},
    // Grew UP: a serpent that stays connected to its host. Swim and not Fly, which would hold an
    // altitude.
    {"shenloop", "Shenloop", Stage::Daemon, "SPR_PET_SHENLOOP",
     nullptr, nullptr, nullptr, kBranchGoodPowerPct, kBranchGoodFragPct, "worm",
     "An appetite grown upward - a long clawless serpent that holds one connection open across the whole network and waits at the far end of it for as long as that takes.",
     "Beacon loops / an implant that holds its channel open and calls home",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/4, /*holdBeats=*/2},
                {"attack", /*row=*/1, /*frames=*/4},
                {"droop", /*row=*/2, /*frames=*/2, /*holdBeats=*/3},
                {"weak", /*row=*/3, /*frames=*/2, /*holdBeats=*/3},
                {"walk", /*row=*/4, /*frames=*/4, /*holdBeats=*/1}}},
    // Grew OUT: more mouth, and wings too small for it. Fly, so the two Daemons are told apart by
    // their resting motion alone.
    {"threadbore", "Threadbore", Stage::Daemon, "SPR_PET_THREADBORE",
     nullptr, nullptr, nullptr, kBranchBadPowerPct, kBranchBadFragPct, "worm",
     "Wings too small, jaw too big, appetite bigger. Wherever it lands, the host stops answering before it stops eating.",
     "Thread-pool exhaustion / a payload that consumes the host it lands on",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Fly,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/4, /*holdBeats=*/2},
                {"attack", /*row=*/1, /*frames=*/4},
                {"droop", /*row=*/2, /*frames=*/2, /*holdBeats=*/3},
                {"weak", /*row=*/3, /*frames=*/2, /*holdBeats=*/3},
                {"walk", /*row=*/4, /*frames=*/4, /*holdBeats=*/1}}},
};
inline constexpr int kWormCreatureCount =
    sizeof(kWormCreatures) / sizeof(kWormCreatures[0]);

}  // namespace mal
