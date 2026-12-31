// content_tournament.cpp: ROCK THE DOCK's name, briefing and entrant handles. See
// content_tournament.h for the arena, the bracket's shape and every magnitude the roll
// reads.

#include "core/content/content_tournament.h"

#include <algorithm>
#include <cstring>

#include "core/is_index.h"

namespace mal {

const char* const kTourneyName = "ROCK THE DOCK";

// The briefing, read once and then skipped, so it leads with what is novel: the opponents are real
// pets. Second person, present tense.
//
// Four SHORT sections: the page flows whole rows (prose_page.h), so one past half the panel leaves
// the rest of the screen empty. Two quote the bracket's numbers in words, which can't be a {token},
// so the asserts stop a retune from shipping a briefing that lies.
static_assert(kTourneySlots == 8, "THE DOCK says \"Eight operators\"; reword it to match");
static_assert(kWeightClassCount == 3, "YOUR CLASS names three; reword it to match");
static_assert(kWeightClasses[1].minLevel == 15 && kWeightClasses[2].minLevel == 35,
              "YOUR CLASS says \"below level 15\" and \"level 35\"; reword it to match");

const TourneyBriefDef kTourneyBrief[] = {
    {"THE DOCK",
     "The Bayou's cracked-key harbour runs a season. Eight operators, one bracket, "
     "single elimination."},
    {"THE FIELD",
     "Your rivals are not malbeasts. Each is real petware somebody raised, with a kit "
     "you have not seen before."},
    {"YOUR CLASS",
     "LIGHT is below level 15, HEAVY starts at level 35, MIDDLE is between. Anyone in "
     "your class can turn up."},
    {"SCOUT THEM",
     "Hold B on the bracket to read an entrant's moves, mods and stat spread before "
     "you have to face it."},
    {"BOTH SIDES CHEAT",
     "You bring an Exploit. So do they - fired without a picker, at a moment they "
     "have already picked."},
    {"THE TELL",
     "Firing one costs a turn. Some open with it; some wait until they are cornered. "
     "Learn which."},
    {"NO WAY OUT",
     "A bout has no retreat: win, or you are out of the draw. Between bouts you may "
     "leave and come back."},
    {"THE PURSE",
     "Reach the final and your pet learns a dock move. Take the title for Bits, XP and "
     "a dock mod. Both are built for fighting pets, and sold nowhere."},
};
const int kTourneyBriefCount =
    static_cast<int>(sizeof(kTourneyBrief) / sizeof(kTourneyBrief[0]));

const char* const kTourneyModPool[] = {"dongle_reader", "copy_protection", "signal_jammer",
                                       "modchip"};
const int kTourneyModCount =
    static_cast<int>(sizeof(kTourneyModPool) / sizeof(kTourneyModPool[0]));
const char* const kTourneyMovePool[] = {"replay_attack", "takedown_notice"};
const int kTourneyMoveCount =
    static_cast<int>(sizeof(kTourneyMovePool) / sizeof(kTourneyMovePool[0]));

bool arenaOnlyMod(const char* id) {
    return std::any_of(kTourneyModPool, kTourneyModPool + kTourneyModCount,
                       [id](const char* prize) { return std::strcmp(prize, id) == 0; });
}

// Warez and demoscene nicknames, which make an entrant read as a person. None names a real handle:
// each is a joke about the scene's own plumbing.
const char* const kTourneyHandles[] = {
    "KEYGEN_KID",   "NFO_PRIEST",   "RAR_BARON",    "SPLIT_VOLUME",
    "CRC_MISMATCH", "NUKED_TWICE",  "DUPE_HUNTER",  "RATIO_WIDOW",
    "SFV_SHERIFF",  "TOPSITE_TED",  "SEEDBOX_SAL",  "LEECHFINGER",
    "PARITY_PETE",  "PRE_TIMER",    "SCENE_TAX",    "HASH_COLLIE",
    "PADDED_ZIP",   "BURN_PROOF",   "FXP_FERAL",    "GREETZ_GRETA",
    "ISO_9660",     "SILENT_SWAP",  "TRACKER_TAM",  "ZERO_SEEDER",
};
const int kTourneyHandleCount =
    static_cast<int>(sizeof(kTourneyHandles) / sizeof(kTourneyHandles[0]));

const char* tourneyHandleName(int index) {
    return isIndex(index, kTourneyHandleCount) ? kTourneyHandles[index] : "";
}

}  // namespace mal
