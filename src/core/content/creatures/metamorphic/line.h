// The Metamorphic family: the line that has not decided what it is. Its slots roll out of a pool
// far wider than a kit, and it is paid for having no plan by acting more often. The mechanic is in
// ../../LINE_MOVE_IDENTITIES.md.
// Slots alternate Attack and Defend because a wild row of each draws from a different pool: a kit
// that could hold only one would play half the line. The Daemon branch then splits slot 3 as every
// branch does.
// How these sheets are drawn, and what a redraw spoils, is in assets/ASSET_MANIFEST.md §C. The rule
// every attack row here follows: each column is a COMPLETE strike. A clip runs on the global beat
// and is not restarted by a swing (AnimClip::frameAt), so a wind-up would show last as often as
// first.
#pragma once

#include "core/content/defs.h"
#include "tunables.h"

namespace mal {

inline constexpr CreatureDef kMetamorphicCreatures[] = {
    // One sheet is both the resting loop (frames 0-2, sealed) and the hatch (3-7,
    // Game::hatchRevealFrame). It sags and splays: a bell has no shell to crack.
    {"polystaria", "Polystaria", Stage::BootSector, "SPR_PET_EGG_META_HATCH", "cuttlefork",
     nullptr, nullptr, 100, 100, "metamorphic",
     "A translucent veil folded around a creature that has not settled on a shape. Maybe what it holds is potential.",
     "Metamorphic malware / mutation engines",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim},

    {"cuttlefork", "Cuttlefork", Stage::Process, "SPR_PET_CUTTLEFORK", "morphopus",
     nullptr, nullptr, 100, 100, "metamorphic",
     "A palm-sized cuttlefish running a new colour down its skin every few seconds, forking off a copy of itself for each pattern it likes and losing track of which one it started as.",
     "Code permutation / process forking",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim,
     // Four sculpts and not poses over one: this line does not hold a shape. Hover, the travelling
     // torpedo, the flamboyant threat, the blanched flinch.
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/4, /*holdBeats=*/2},
                {"walk", /*row=*/1, /*frames=*/1},
                {"attack", /*row=*/2, /*frames=*/2, /*holdBeats=*/2},
                {"hurt", /*row=*/3, /*frames=*/1}}},

    {"morphopus", "Morphopus", Stage::Script, "SPR_PET_MORPHOPUS", nullptr,
     /*good=*/"syncaelia", /*bad=*/"tentaclone", 100, 100, "metamorphic",
     "Eight arms, countless forms. Hand it one instruction and it hands back another.",
     "Mimicry / instruction substitution",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/2, /*holdBeats=*/2},
                {"attack", /*row=*/1, /*frames=*/3, /*holdBeats=*/2},
                {"walk", /*row=*/2, /*frames=*/2, /*holdBeats=*/2},
                {"hurt", /*row=*/3, /*frames=*/1}}},

    {"syncaelia", "Syncaelia", Stage::Daemon, "SPR_PET_SYNCAELIA",
     nullptr, nullptr, nullptr, kBranchGoodPowerPct, kBranchGoodFragPct, "metamorphic",
     "Holds a very convincing surface-level conversation for a creature that's never bothered to learn what words actually mean. Don't let yourself get pulled in too deep. Those arms can hold a conversationalist too.",
     "Behavioural mimicry / signature synchronisation",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Walk,
     // The face is held still across the idle: the eye box never moves and only its lit area
     // breathes, since a convincing surface is this creature's whole claim.
     // The attack is a torque, so no column is a calm one. Columns 4-7 of that row are EMPTY on
     // purpose: do not raise `frames` into them. The walk is the arm skirt gathering and spreading,
     // on the beat the habitat moves it.
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/2},
                {"attack", /*row=*/1, /*frames=*/4, /*holdBeats=*/1},
                {"walk", /*row=*/2, /*frames=*/4, /*holdBeats=*/1}}},

    {"tentaclone", "Tentaclone", Stage::Daemon, "SPR_PET_TENTACLONE",
     nullptr, nullptr, nullptr, kBranchBadPowerPct, kBranchBadFragPct, "metamorphic",
     "Eight arms folded into a convincing copy of a person, right down to the login. Only the handshake gives it away.",
     "Malware cloning / entry-point obscuring",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Walk,
     // Every row is seated by the FEET, so a clip swap does not jump it sideways.
     // The walk is drawn against the habitat's bob, which lifts it on even beats
     // (IdleWander::bobs): even columns are the pass and odd ones the contact, one row shorter, so
     // the planted foot stays down. That needs holdBeats=1 and an EVEN number of columns.
     // The flinch narrows the eyes and keeps their accent: they are the smallest bright thing on
     // the sheet, and what makes it readable.
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/5, /*holdBeats=*/1},
                {"walk", /*row=*/1, /*frames=*/4, /*holdBeats=*/1},
                {"attack", /*row=*/2, /*frames=*/4, /*holdBeats=*/1},
                {"hurt", /*row=*/3, /*frames=*/1}}},
};
inline constexpr int kMetamorphicCreatureCount =
    sizeof(kMetamorphicCreatures) / sizeof(kMetamorphicCreatures[0]);

}  // namespace mal
