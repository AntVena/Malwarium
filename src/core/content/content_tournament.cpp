// content_tournament.cpp: ROCK THE DOCK's name, briefing and entrant handles. See
// content_tournament.h for the arena, the bracket's shape and every magnitude the roll
// reads.

#include "core/content/content_tournament.h"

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
static_assert(kTourneyMaxLevel == 60, "THE FIELD says \"any level up to 60\"; reword it to match");

const TourneyBriefDef kTourneyBrief[] = {
    {"THE DOCK",
     "The Bayou's cracked-key harbour runs a season. Eight operators, one bracket, "
     "single elimination."},
    {"THE FIELD",
     "Your rivals are not malbeasts. Each is real petware off the hatchable roster, "
     "any level up to 60."},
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
     "A won bout pays nothing. Take the whole bracket and it lands at once - Bits, "
     "experience, and one mod."},
};
const int kTourneyBriefCount =
    static_cast<int>(sizeof(kTourneyBrief) / sizeof(kTourneyBrief[0]));

// Warez/demoscene nicknames: the register another operator would actually pick for
// themselves, which is what makes an entrant read as a person rather than as a rolled
// stat block. None names a real handle; each is a joke about the scene's own plumbing
// (a nuked release, a bad CRC, a ratio nobody can hold).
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
