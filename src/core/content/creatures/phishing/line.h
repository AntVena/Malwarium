// The Phishing family: two chains off one egg, both bait. The victim comes to it, so nothing here
// reaches: every row is planted.
// FROG: Phrogspawn, Tadpoll, Croaken, Goliauth, linear all the way.
// ANGLERFISH: Phishlet, ClickBait, then Spamwhale or Baitracuda. Phishlet joins the egg's hatch
// pool once its achievement is earned (gatedBy), and may divert to Keyloggerhead
// (creatures/trojan/line.h).
//
// HOW THE TWO ARE DRAWN APART. The anglers SHOW you something, on a lure that is a widget: a
// notification, a popup, a dialog. The frogs TELL you something, from a throat that carries the
// credential each is named for: Tad-POLL, Croa-KEN, Goli-AUTH. On the frogs THE TAIL LEAVING IS THE
// STAGE READ.
// Nothing here may look like a cephalopod, or it fails CREATURE_VISUAL_RULES §5 beside the
// Metamorphic octopus. A frog's eyes break the TOP of its outline.
#pragma once

#include "core/content/content_achievements.h"
#include "core/content/defs.h"
#include "tunables.h"

namespace mal {

inline constexpr CreatureDef kPhishingCreatures[] = {
    // The sheet is the resting loop and the hatch one-shot both, so frames 0-2 must all read as
    // sealed: idleFrame() blinks to frame 2 at rest. The cracking starts at 3.
    {"phrogspawn", "Phrogspawn", Stage::BootSector, "SPR_PET_EGG_PHISH_HATCH", "tadpoll",
     nullptr, nullptr, 100, 100, "phishing",
     "A raft of identical eggs, and only one is really yours - the rest are decoys waiting for a careless click.",
     "Frogspawn / phishing decoys",
     {MoveKind::Attack, MoveKind::Attack, MoveKind::Attack, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Static},
    {"tadpoll", "Tadpoll", Stage::Process, "SPR_PET_TADPOLL", "croaken",
     nullptr, nullptr, 100, 100, "phishing",
     "A wide-eyed tadpole with a clipboard, wriggling from fish to fish with three quick questions: first pet, first street, mother's maiden name. Every entry wins a gift card that never arrives.",
     "Phishing surveys / credential polls",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/1},
                {"walk", /*row=*/1, /*frames=*/6, /*holdBeats=*/1},
                {"attack", /*row=*/2, /*frames=*/3, /*holdBeats=*/1},
                {"hurt", /*row=*/3, /*frames=*/3, /*holdBeats=*/1}}},
    {"croaken", "Croaken", Stage::Script, "SPR_PET_CROAKEN", "goliauth",
     nullptr, nullptr, 100, 100, "phishing",
     "Half-grown and pleased about it. The legs have come in, the tail has not quite gone, and the throat has already learned to flash a six-digit code at the nearest mark. The number is real. The reason it wants yours is not.",
     "Token theft / one-time passcode phishing",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Ground,
     // Ground, not Walk: the hop row is drawn motion, so the shelf bob would land a
     // second rise on top of it.
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/1},
                {"walk", /*row=*/1, /*frames=*/8, /*holdBeats=*/1},
                {"hurt", /*row=*/2, /*frames=*/3, /*holdBeats=*/1},
                {"attack", /*row=*/3, /*frames=*/3, /*holdBeats=*/1}}},
    // The 96x64 Daemon cell, named in gen_assets.py's CELLS.
    {"goliauth", "Goliauth", Stage::Daemon, "SPR_PET_GOLIAUTH", nullptr,
     nullptr, nullptr, 100, 100, "phishing",
     "A croak deep enough to pass for the helpdesk, calling back every hour on the hour. All it needs is one tired yes.",
     "Vishing / phone phishing (phreaking)",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Ground,
     // Ground, not Walk: the hop row is drawn motion, so the shelf bob would land a
     // second rise on top of it.
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/1},
                {"walk", /*row=*/1, /*frames=*/8, /*holdBeats=*/1},
                {"hurt", /*row=*/2, /*frames=*/3, /*holdBeats=*/1},
                {"attack", /*row=*/3, /*frames=*/3, /*holdBeats=*/1}}},

    // --- Anglerfish chain ---
    {"phishlet", "Phishlet", Stage::Process, "SPR_PET_PHISHLET", "clickbait",
     nullptr, nullptr, 100, 100, "phishing",
     "A tiny anglerfish that dangles a glowing 'you've won!' lure in the dark and waits for one careless nibble.",
     "Phishing lures / bait",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/"keyloggerhead", /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/1},
                {"walk", /*row=*/1, /*frames=*/6, /*holdBeats=*/1},
                {"attack", /*row=*/2, /*frames=*/3, /*holdBeats=*/1},
                {"hurt", /*row=*/3, /*frames=*/3, /*holdBeats=*/1}},
     /*gatedBy=*/ach::kDeepWebDepth64},
    {"clickbait", "ClickBait", Stage::Script, "SPR_PET_CLICKBAIT", nullptr,
     /*good=*/"spamwhale", /*bad=*/"baitracuda", 100, 100, "phishing",
     "A flashing deep-water sign promising ten secrets doctors hate - every click is a hook that just tempts its victim deeper and deeper.",
     "Clickbait / drive-by phishing",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/1},
                {"walk", /*row=*/1, /*frames=*/6, /*holdBeats=*/1},
                {"attack", /*row=*/2, /*frames=*/3, /*holdBeats=*/1},
                {"hurt", /*row=*/3, /*frames=*/3, /*holdBeats=*/1}}},
    {"spamwhale", "Spamwhale", Stage::Daemon, "SPR_PET_SPAMWHALE",
     nullptr, nullptr, nullptr, kBranchGoodPowerPct, kBranchGoodFragPct, "phishing",
     "A vast filter-feeder that swallows whole floods of spam to sustain itself and protect its network.",
     "Containment / defensive filtering",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Defend},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/1},
                {"walk", /*row=*/1, /*frames=*/6, /*holdBeats=*/1},
                {"attack", /*row=*/2, /*frames=*/3, /*holdBeats=*/1},
                {"hurt", /*row=*/3, /*frames=*/3, /*holdBeats=*/1}}},
    {"baitracuda", "Baitracuda", Stage::Daemon, "SPR_PET_BAITRACUDA",
     nullptr, nullptr, nullptr, kBranchBadPowerPct, kBranchBadFragPct, "phishing",
     "This one's long, it's strong, it's got its email bait kit on!",
     "You can't filter what you can't catch!",
     {MoveKind::Attack, MoveKind::Defend, MoveKind::Defend, MoveKind::Attack},
     /*evolvesToTrojanId=*/nullptr, /*evolvesToTrojanBadId=*/nullptr, Locomotion::Swim,
     /*clips=*/{{"idle", /*row=*/0, /*frames=*/8, /*holdBeats=*/1},
                {"walk", /*row=*/1, /*frames=*/6, /*holdBeats=*/1},
                {"attack", /*row=*/2, /*frames=*/3, /*holdBeats=*/1},
                {"hurt", /*row=*/3, /*frames=*/3, /*holdBeats=*/1}}},
};
inline constexpr int kPhishingCreatureCount =
    sizeof(kPhishingCreatures) / sizeof(kPhishingCreatures[0]);

}  // namespace mal
