// content_arcade.cpp: the arcade cabinet table. One row per playable minigame; see
// content_arcade.h for the field schema and what adding a cabinet costs.

#include "core/content/content_arcade.h"

#include <cstring>

namespace mal {

namespace {

// Each engine's RULES page (GameBriefDef), which A+C opens mid-play. The mechanic only, and never
// what a run PAYS: a cabinet, a MAINT run and a hatch each pay differently, and all three read this
// copy.
const GameBriefDef kStackerBrief[] = {
    {"THE INTRUDERS", "Intruders drop down the well over their columns. Raise walls under "
                      "them: B locks the sliding run, and every block falls until it "
                      "lands on a block or the floor. You get ten locks in all."},
    {"THE HAND", "Blocks that land on a wall stay in your hand. Any that fall past it "
                 "to the floor leave it - fewer blocks in every lock after. A run that "
                 "lands wholly on the floor keeps them all."},
    {"THE GROUND", "An intruder that hits a wall stops there and takes that block. One "
                   "that hits the floor is a BREACH. Every lock that touches the ground "
                   "calls more. Stop them all to hold the line."},
};

const GameBriefDef kFraggerBrief[] = {
    {"HOLD THE LANES", "Blocks fall down the lanes toward your scan head - one more lane "
                       "for every step up in difficulty. A moves it left, C moves it "
                       "right, B fires straight up its lane."},
    {"FRAGMENTS, FILES", "Shoot every crossed-out fragment. A solid file is a good "
                         "block your shot stops on - be under it when it lands to "
                         "catch it, then deal with whatever was behind it."},
    {"ONE LANDS, IT'S OVER", "A fragment that reaches the disk ends the run. Every one "
                             "you shoot speeds the fall up a little - there is no top, "
                             "only how long you hold it."},
};

const GameBriefDef kClutchBrief[] = {
    {"FIND THE TELL", "One egg in the raft is real - the rest are dead still. Motion "
                      "is the only thing that gives it away."},
    {"HALVE THE RAFT", "A aims at the first half, C at the second. B halves the raft "
                       "onto whichever half you aimed at."},
    {"KEEP NARROWING", "Every round cuts what's left in half. Finish with the live egg "
                       "still inside and it pays out; lose it and only the bonus is "
                       "gone - never the egg."},
};

const GameBriefDef kIsolationBrief[] = {
    {"KEEP MOVING", "The worm never stops. A turns it left, C turns it right - the "
                    "outer two buttons - and there is no straight-ahead."},
    {"EAT THE BYTE", "Swallowing the lit byte grows you and drops another somewhere "
                     "in the buffer. Following your own tail is legal."},
    {"THE WALL, THE BODY", "Run into either and the protocol crashes, banking "
                           "whatever you already ate. Swallow every byte the run "
                           "asks for and it finishes CLEAN."},
};

const GameBriefDef kDecryptionBrief[] = {
    {"THE KEY", "Three slots, five colours, a hidden key. A cycles the focused "
               "slot's colour; B locks it in - locking the third slot plays the row."},
    {"THE ANSWER", "Every played row is scored two numbers: how many slots are the "
                   "right colour in the right place, and how many are the right "
                   "colour in the wrong slot. Never which."},
    {"FIVE GUESSES", "C steps back a slot and reopens it if you change your mind. "
                     "Crack the key inside five rows or the disk stays locked."},
};

const GameBriefDef kCryptogramBrief[] = {
    {"OPEN A LETTER", "A/C walk the pool; B takes the focused letter. A/C then walk "
                      "the closed cells to aim it, and B places it."},
    {"ALL OR NOTHING", "Right, and every instance of that letter opens across the "
                       "whole quote at once. Wrong, and the run ends there - no "
                       "second guess inside a board."},
    {"CHANGE YOUR MIND", "A+C hands a held letter back to the pool before you place "
                         "it - the same chord that opens this page, so it only ever "
                         "drops a letter, never both at once."},
};

const GameBriefDef kChromaBrief[] = {
    {"WEAR THE WATER", "Three colours, three buttons - A, B and C each wear one. The "
                       "water under you takes one of them, and it is never the one you "
                       "have on."},
    {"CHANGING TAKES TIME", "A press starts the repaint; it is a moment before you are "
                            "actually wearing it. Caught halfway counts as caught."},
    {"THE SWEEP", "Something crosses the water on a clock that gets shorter every "
                  "pass. Match it and the pass is yours; miss it and the run ends with "
                  "what you already earned."},
};

const GameBriefDef kPortKnockBrief[] = {
    {"LISTEN", "Three ports, three buttons - A, B and C each knock on one. The daemon "
               "knocks a sequence first; every port has a light and a note of its own."},
    {"KNOCK IT BACK", "Repeat it in the same order. There is no clock on your answer, and "
                      "a press while the daemon is still knocking does nothing."},
    {"ONE MORE", "Every sequence you repeat makes the next a knock longer. The first "
                 "wrong knock shuts the ports and ends the run."},
};

const ArcadeGameDef kArcadeGames[] = {
    // A played MAINT board, off its pet. Nothing about the board changes here: it is
    // the same board MAINT plays, so practice here carries over.
    {"stacker", "FIREWALL",
     "WALL OFF BOTH INTRUDERS BEFORE THEY LAND.",
     "ICON_MAINT_AV", "PACE, AND HOW MANY THE GROUND CALLS.",
     ArcadeGameKind::Stacker, ArcadeScoring::Incremental, ArcadeUnlock::Always,
     kStackerBrief, static_cast<int>(sizeof(kStackerBrief) / sizeof(kStackerBrief[0])),
     "BLOCK"},

    // A played MAINT run, off its disk: the same fall and the same quickening, priced by
    // the till. Its dial is the one that adds LANES rather than pace.
    {"fragger", "FRAGGER",
     "SHOOT THE FRAGMENTS. CATCH THE FILES.",
     "ICON_MAINT_DEFRAG", "HOW MANY LANES TO HOLD.",
     ArcadeGameKind::Fragger, ArcadeScoring::Incremental, ArcadeUnlock::Always,
     kFraggerBrief, static_cast<int>(sizeof(kFraggerBrief) / sizeof(kFraggerBrief[0])),
     "HIT", "CATCH"},

    // The Phishing hatch, with no egg riding on it. Its dial is the only one that
    // isn't speed: more halvings is a narrower survivor, so the tell has to be found
    // earlier rather than watched for longer.
    {"clutch", "SPOT THE PHISH",
     "ONE EGG MOVES. HALVE THE RAFT ONTO IT.",
     "ICON_LINE_PHISHING", "HOW MANY TIMES THE RAFT HALVES.",
     ArcadeGameKind::Clutch, ArcadeScoring::WinLose, ArcadeUnlock::Always,
     kClutchBrief, static_cast<int>(sizeof(kClutchBrief) / sizeof(kClutchBrief[0]))},

    // The Worm hatch, with the clock replaced by a flat target, so a clean run is a
    // clean run whatever the pet is or isn't incubating.
    {"isolation", "ISOLATION PROTOCOL",
     "EAT THE BUFFER WITHOUT EATING YOURSELF.",
     "ICON_LINE_WORM", "HOW FAST THE WORM MOVES.",
     ArcadeGameKind::Isolation, ArcadeScoring::Incremental, ArcadeUnlock::Always,
     kIsolationBrief,
     static_cast<int>(sizeof(kIsolationBrief) / sizeof(kIsolationBrief[0]))},

    // The Ransomware hatch. Its dial moves the RULES and not the pace: EASY shows which cells a row
    // got right, and HARD lets the key repeat a colour, so a colour ruled out no longer narrows the
    // rest.
    {"decryption", "DISK DECRYPTION",
     "FIVE COLOURS, THREE SLOTS, FIVE GUESSES.",
     "ICON_LINE_RANSOMWARE", "WHAT THE BOARD WILL TELL YOU.",
     ArcadeGameKind::Decryption, ArcadeScoring::Incremental, ArcadeUnlock::Always,
     kDecryptionBrief,
     static_cast<int>(sizeof(kDecryptionBrief) / sizeof(kDecryptionBrief[0]))},

    // The VAULT's quote board, with no ticket spent and no prize but Bits, over quotes already
    // solved. So it is the one gated row: there is nothing to replay until kQuoteArcadeUnlockWins
    // have been cracked.
    {"cryptogram", "DECRYPTOGRAM",
     "OPEN THE QUOTE. ONE WRONG LETTER ENDS IT.",
     "ICON_ITEM_DECRYPTOGRAM", "HOW MANY LETTERS ARE OPEN.",
     ArcadeGameKind::Cryptogram, ArcadeScoring::Incremental,
     ArcadeUnlock::QuotesSolved,
     kCryptogramBrief,
     static_cast<int>(sizeof(kCryptogramBrief) / sizeof(kCryptogramBrief[0]))},

    // The Metamorphic hatch, and the one cabinet whose SUBJECT can change: a pet that wears
    // borrowed colours rehearses on the board itself, and any other watches the egg do it
    // (Game::chromaSubject). HARD adds a rule the hatch never plays with: the water can change once
    // you have committed.
    {"chroma", "CHROMATOPHORE",
     "WEAR THE WATER BEFORE THE SWEEP.",
     "ICON_ARCADE_CHROMA", "HOW LONG YOU GET, AND IF THE WATER MOVES.",
     ArcadeGameKind::Chroma, ArcadeScoring::Incremental, ArcadeUnlock::Always,
     kChromaBrief, static_cast<int>(sizeof(kChromaBrief) / sizeof(kChromaBrief[0]))},

    // The one cabinet no egg or process plays, and the one that asks for memory with no clock on
    // the answer. HARD is a new sequence every round, so nothing learned carries over.
    {"port_knock", "PORT KNOCK",
     "HEAR THE KNOCK. KNOCK IT BACK.",
     "ICON_ARCADE_KNOCK", "HOW FAST IT KNOCKS, AND IF IT KEEPS THE TUNE.",
     ArcadeGameKind::PortKnock, ArcadeScoring::Incremental, ArcadeUnlock::Always,
     kPortKnockBrief,
     static_cast<int>(sizeof(kPortKnockBrief) / sizeof(kPortKnockBrief[0]))},
};

static_assert(sizeof(kArcadeGames) / sizeof(kArcadeGames[0]) <= kArcadeMaxCabinets,
              "raise kArcadeMaxCabinets: the save's per-cabinet tallies are that wide");

}  // namespace

const ArcadeGameDef* arcadeGames() { return kArcadeGames; }

int arcadeGameCount() {
    return static_cast<int>(sizeof(kArcadeGames) / sizeof(kArcadeGames[0]));
}

int arcadeGameIndexById(const char* id) {
    for (int i = 0; i < arcadeGameCount(); ++i)
        if (std::strcmp(kArcadeGames[i].id, id) == 0) return i;
    return -1;
}

const ArcadeGameDef* arcadeGameByKind(ArcadeGameKind kind) {
    for (int i = 0; i < arcadeGameCount(); ++i)
        if (kArcadeGames[i].kind == kind) return &kArcadeGames[i];
    return nullptr;
}

const char* arcadeDifficultyName(ArcadeDifficulty d) {
    switch (d) {
        case ArcadeDifficulty::Easy:   return "EASY";
        case ArcadeDifficulty::Medium: return "MEDIUM";
        case ArcadeDifficulty::Hard:   return "HARD";
    }
    return "MEDIUM";
}

}  // namespace mal
