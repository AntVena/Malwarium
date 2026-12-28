// The Trojan family has no egg. A pet with an `evolvesToTrojanId` has a kTrojanDivertPct chance of
// landing here instead of on its own successor (Game::fireEvolution), and the first divert unlocks
// the family.
// Every row stands in for a row of some OTHER line and wears that line, because a disguise is only
// one beside what the player was expecting (CREATURE_VISUAL_RULES §4). So the two arms look nothing
// alike on purpose:
// Phishlet diverts to Keyloggerhead, Phishing blue, which grows into Leatherbackdoor.
// Rootgrub diverts to Coaxeel or USBasilisk, drawn in the Worm line's one ink by
// tools/gen_worm_art.py.
// The slot kinds lean Defend for the family's trap moves.
#pragma once

#include "core/content/defs.h"
#include "tunables.h"

namespace mal {

inline constexpr CreatureDef kTrojanCreatures[] = {
    {"keyloggerhead", "Keyloggerhead", Stage::Script, "SPR_PET_KEYLOGGERHEAD",
     "leatherbackdoor", nullptr, nullptr, 100, 100, "trojan",
     "A slow, stubborn turtle in a keyboard shell - it passes for one of your fish, but it's logging every key you press.",
     "Keyloggers / Trojan disguise",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/4},
                {"attack", /*row=*/1, /*frames=*/4}}},
    {"leatherbackdoor", "Leatherbackdoor", Stage::Daemon, "SPR_PET_LEATHERBACKDOOR",
     nullptr, nullptr, nullptr, 100, 100, "trojan",
     "Doesn't look like it's going anywhere fast, but this is one shell you're going to want to monitor.",
     "Backdoors / remote access trojans (RATs)",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/1},
                {"walk", /*row=*/1, /*frames=*/6, /*holdBeats=*/1},
                {"attack", /*row=*/2, /*frames=*/3, /*holdBeats=*/1},
                {"hurt", /*row=*/3, /*frames=*/3, /*holdBeats=*/1}}},

    // --- The Worm arm: what Rootgrub diverts into ---
    // A BRANCH on the same care budget that would have picked Shenloop or Threadbore, so a divert
    // costs the line and not the raise.
    // Both CRAWL, the only Daemons that do. Leaving the floor is the Worm line's payoff for its
    // last hop, and these spent that hop on a disguise.
    {"coaxeel", "Coaxeel", Stage::Daemon, "SPR_PET_COAXEEL",
     nullptr, nullptr, nullptr, kBranchGoodPowerPct, kBranchGoodFragPct, "trojan",
     "Coiled in the rack like one more run of coax, except this one has three ends.",
     "Hardware implants / network taps spliced into the run",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Ground,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/4, /*holdBeats=*/2},
                {"attack", /*row=*/1, /*frames=*/4},
                {"droop", /*row=*/2, /*frames=*/2, /*holdBeats=*/3},
                {"weak", /*row=*/3, /*frames=*/2, /*holdBeats=*/3},
                {"walk", /*row=*/4, /*frames=*/4, /*holdBeats=*/2}}},
    {"usbasilisk", "USBasilisk", Stage::Daemon, "SPR_PET_USBASILISK",
     nullptr, nullptr, nullptr, kBranchBadPowerPct, kBranchBadFragPct, "trojan",
     "The basilisk rears up, raises a crown it has no business having, and holds perfectly still - because the front of it is a plug, and a plug only has to be picked up once.",
     "BadUSB / a peripheral that enumerates as something it is not",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Attack, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Ground,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/4, /*holdBeats=*/2},
                {"attack", /*row=*/1, /*frames=*/4},
                {"droop", /*row=*/2, /*frames=*/2, /*holdBeats=*/3},
                {"weak", /*row=*/3, /*frames=*/2, /*holdBeats=*/3},
                {"walk", /*row=*/4, /*frames=*/4, /*holdBeats=*/2}}},
};
inline constexpr int kTrojanCreatureCount =
    sizeof(kTrojanCreatures) / sizeof(kTrojanCreatures[0]);

}  // namespace mal
