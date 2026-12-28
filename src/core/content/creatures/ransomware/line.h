// The Ransomware family: the CryptoShell egg hatches one of three Process pets, each heading a
// chain whose Script BRANCHES on the care budget.
// CANINE: Paypup, Barkmail, then Wire Heir or Extorgi.
// URSINE: Pingcub, Malbear, then Bruinforce or Berserkernel.
// FELINE: Conkittenate, Kalico, then Pwnther or Breecheetah.
// A branch's pair shares a palette and not a silhouette, so which one a player got reads at a
// glance and both are still the same animal. Slot 3 follows the branch: Defend on the good one,
// Attack on the bad.
#pragma once

#include "core/content/defs.h"
#include "tunables.h"

namespace mal {

inline constexpr CreatureDef kRansomwareCreatures[] = {
    {"cryptoshell", "CryptoShell", Stage::BootSector, "SPR_PET_CRYPTOSHELL", "paypup",
     nullptr, nullptr, 100, 100, "ransomware",
     "A digital egg so tough, even its mother has to brute-force the password to hatch it.",
     "Cryptographic shells / brute-force",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Attack, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Static},
    {"paypup", "Paypup", Stage::Process, "SPR_PET_PAYPUP", "barkmail",
     nullptr, nullptr, 100, 100, "ransomware",
     "Loves chasing code, fetching cookies, and dropping malicious payloads.",
     "Software payloads / tracking cookies",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Walk,
     // The row spells out idleFrame()'s breathe and blink, with a tail wag in one slot.
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/12, /*holdBeats=*/1},
                {"attack", /*row=*/1, /*frames=*/2, /*holdBeats=*/1},
                {"hurt", /*row=*/2, /*frames=*/2, /*holdBeats=*/1},
                {"walk", /*row=*/3, /*frames=*/4, /*holdBeats=*/1}}},
    {"barkmail", "Barkmail", Stage::Script, "SPR_PET_BARKMAIL", nullptr,
     /*good=*/"wire_heir", /*bad=*/"extorgi", 100, 100, "ransomware",
     "The pup grown into its armour, plated in overlapping links it calls correspondence. Every one of them is a letter, and every letter says the same thing louder.",
     "Blackmail / the ransom note that follows encryption",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Walk},
    // Wire Heir's 96x64 Daemon cell is named in gen_assets.py's CELLS.
    {"wire_heir", "Wire Heir", Stage::Daemon, "SPR_PET_WIRE_HEIR",
     nullptr, nullptr, nullptr, kBranchGoodPowerPct, kBranchGoodFragPct, "ransomware",
     "Roaming the Napstorrent Moors and decrypting hard drives in need, it bears a suspicious resemblance to Prince Sauspionage, the exiled heir to the throne of the Lockshund kingdom.",
     "Wire transfers - a ransom paid down, a debt taken up",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Defend},
     // Ground, not Walk: the sheet breathes on its own frames, and the shelf bob would land on a
     // different beat.
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Ground,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/2},
                {"walk", /*row=*/1, /*frames=*/6, /*holdBeats=*/1},
                {"attack", /*row=*/2, /*frames=*/3, /*holdBeats=*/1},
                {"hurt", /*row=*/3, /*frames=*/3, /*holdBeats=*/1}}},
    {"extorgi", "Extorgi", Stage::Daemon, "SPR_PET_EXTORGI",
     nullptr, nullptr, nullptr, kBranchBadPowerPct, kBranchBadFragPct, "ransomware",
     "Aspiring undemocratically self-elected regent of Castle Rapidscare. Other candidates have been warned to back down once if they want to keep their files. This corgi expects to keep the racket going many terms running.",
     "Extortion / double-extortion ransomware",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Walk},
    // One row of 8 columns, which the two clips share: the resting loop is the first 3.
    {"malbear", "Malbear", Stage::Script, "SPR_PET_MALBEAR", nullptr,
     /*good=*/"bruinforce", /*bad=*/"berserkernel", 100, 100, "ransomware",
     "A moody, oversized adolescent that sits directly on your user interface and refuses to move.",
     "UI hijacking / standard malware scripts",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Walk,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/3, /*holdBeats=*/4},
                {"attack", /*row=*/0, /*frames=*/8, /*holdBeats=*/2}}},
    // One holds the line, and the other has stopped caring whether it survives.
    {"bruinforce", "Bruinforce", Stage::Daemon, "SPR_PET_BRUINFORCE",
     nullptr, nullptr, nullptr, kBranchGoodPowerPct, kBranchGoodFragPct, "ransomware",
     "A colossal, corrupted grizzly of a process that leans on your save files until they let it in, then sits in the doorway so no other process can.",
     "Brute force cracking",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Defend, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Walk},
    {"berserkernel", "Berserkernel", Stage::Daemon, "SPR_PET_BERSERKERNEL",
     nullptr, nullptr, nullptr, kBranchBadPowerPct, kBranchBadFragPct, "ransomware",
     "A grizzly that chewed down through every layer to bare metal, and it's in no mood to come back up.",
     "Memory-corruption",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Walk},

    {"pingcub", "Pingcub", Stage::Process, "SPR_PET_PINGCUB", "malbear",
     nullptr, nullptr, 100, 100, "ransomware",
     "A round little cub that pings every address on the network to see who answers, and remembers every single one that does.",
     "ICMP echo / ping sweeps for host discovery",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Walk},

    {"conkittenate", "Conkittenate", Stage::Process, "SPR_PET_CONKITTENATE", "kalico",
     nullptr, nullptr, 100, 100, "ransomware",
     "A sly kitten that concatenates your files into one encrypted hairball and demands tuna to undo it.",
     "String concatenation / ransomware payloads",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Defend, MoveKind::Attack},
     // Ground, not Walk: it breathes on its own frames.
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Ground,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/2}}},
    {"kalico", "Kalico", Stage::Script, "SPR_PET_KALICO", nullptr,
     /*good=*/"pwnther", /*bad=*/"breecheetah", 100, 100, "ransomware",
     "A patchy calico that longs for dank hacks. The cat has got all of the tools but not yet the knack.",
     "Ransomware payload staging",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Defend, MoveKind::Attack},
     // Ground, not Walk: its rows are drawn motion.
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Ground,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/2},
                {"walk", /*row=*/1, /*frames=*/8, /*holdBeats=*/2},
                {"attack", /*row=*/2, /*frames=*/8, /*holdBeats=*/1},
                {"hurt", /*row=*/3, /*frames=*/8, /*holdBeats=*/1}}},
    // The 96x64 Daemon cell: the stage's payoff is read as scale (CREATURE_VISUAL_RULES §7).
    {"pwnther", "Pwnther", Stage::Daemon, "SPR_PET_PWNTHER",
     nullptr, nullptr, nullptr, kBranchGoodPowerPct, kBranchGoodFragPct, "ransomware",
     "Small signature. Big cat. Massive data loss.",
     "System pwnage / privilege takeover",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Defend, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Walk},
    // A bare green sprinter where Pwnther is bulk under grey plate (CREATURE_VISUAL_RULES §4).
    {"breecheetah", "Breecheetah", Stage::Daemon, "SPR_PET_BREECHEETAH",
     nullptr, nullptr, nullptr, kBranchBadPowerPct, kBranchBadFragPct, "ransomware",
     "The fastest cat on the wire - breaches the perimeter then bails before alerts even fire.",
     "Data breach / exfiltration",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Ground,
     // Ground, not Walk: the walk row is drawn motion.
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/4, /*holdBeats=*/2},
                {"walk", /*row=*/1, /*frames=*/8, /*holdBeats=*/1}}},
};
inline constexpr int kRansomwareCreatureCount =
    sizeof(kRansomwareCreatures) / sizeof(kRansomwareCreatures[0]);

}  // namespace mal
