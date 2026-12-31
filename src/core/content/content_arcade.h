// content_arcade.h: the GAMES cabinets. Each points at a minigame that lives elsewhere (an egg's
// hatch, a MAINT run), started with no stakes, or is a cabinet's alone (PORT KNOCK). There is no arcade copy of a game to drift.
// ADDING ONE is a row in content_arcade.cpp and a case in Game::startArcadeRun. Rows are addressed
// by index and saved by `id`, so they may move.
// An ENDLESS cabinet is a property of the RUN: the game is started with no goal, and what it owes
// is a WIN LINE (kArcadeIsolationWinBytes, kArcadeChromaWinPasses, kArcadeKnockWinLength,
// kFraggerWinScore), the score
// paid in full and counted a win, and never where the board stops.
#pragma once

#include <cstdint>

namespace mal {

// Which minigame a cabinet starts (Game::startArcadeRun).
enum class ArcadeGameKind : uint8_t {
    Stacker,     // the slide-and-lock board (core/model/stacker.h)
    Fragger,     // the falling-lanes shooter (core/model/fragger.h)
    Clutch,      // the Phishing line's Spot the Phish (game_eggpick.cpp)
    Isolation,   // the Worm line's quarantine buffer (core/model/isolation.h)
    Decryption,    // the Ransomware line's code board (core/model/disk_decryption.h)
    Cryptogram,  // the VAULT's quote board (core/model/cryptogram.h)
    Chroma,      // the Metamorphic line's CHROMATOPHORE (core/model/chromatophore.h)
    PortKnock,   // the sequence board, a cabinet's alone (core/model/port_knock.h)
};

// When a cabinet is in the list at all (OperatorTallies::cabinetOffered). ABSENT and not greyed: a
// list never advertises what the player has no route to.
enum class ArcadeUnlock : uint8_t {
    Always,
    // kQuoteArcadeUnlockWins of them: it replays SOLVED quotes.
    QuotesSolved,
};

// Incremental is paid a share of the bonus by its score; WinLose takes all of it or none.
enum class ArcadeScoring : uint8_t { Incremental, WinLose };

// A played MAINT run has this dial too. Medium is the game exactly as its own context plays it.
enum class ArcadeDifficulty : uint8_t { Easy, Medium, Hard };
inline constexpr int kArcadeDifficulties = 3;

template <typename T>
constexpr T atDifficulty(ArcadeDifficulty d, T easy, T medium, T hard) {
    switch (d) {
        case ArcadeDifficulty::Easy: return easy;
        case ArcadeDifficulty::Hard: return hard;
        case ArcadeDifficulty::Medium: break;
    }
    return medium;
}

// A played MAINT run's payout. It DOUBLES per step, so the harder board is worth playing for.
inline constexpr int arcadeRewardMult(ArcadeDifficulty d) {
    return 1 << static_cast<int>(d);
}

// Any engine that reports a PlayOutcome (core/app/game/board_host.h) can stand on either side,
// because the process decides what it buys. Game::beginPlayedGame lists them.
inline constexpr ArcadeGameKind kDefragPlayedGame = ArcadeGameKind::Fragger;
inline constexpr ArcadeGameKind kAvPlayedGame = ArcadeGameKind::Stacker;

const char* arcadeDifficultyName(ArcadeDifficulty d);

// One section of the RULES page A+C opens mid-play (game_brief_screen.h). Keep it SHORT: a section
// past half the panel leaves no room for a second.
struct GameBriefDef {
    const char* heading;
    const char* text;
};

struct ArcadeGameDef {
    const char* id;            // save + achievement key, e.g. "stacker"
    const char* displayName;   // the name on the cabinet
    const char* blurb;         // one line: what the game asks of the player
    const char* iconName;      // ICON_* row glyph, resolved through the registry
    const char* difficultyBlurb;  // what the dial moves HERE, in this game's terms
    ArcadeGameKind kind;
    ArcadeScoring scoring;
    ArcadeUnlock unlock = ArcadeUnlock::Always;   // what has to be true to see the row
    const GameBriefDef* brief = nullptr;   // this engine's RULES page, in reading order
    int briefCount = 0;
    // One UNIT of a played MAINT run ("HIT"): what cleans, and what pays Bits if anything does.
    // Only an engine that can back MAINT needs the first.
    const char* unitName = nullptr;
    const char* bitsUnitName = nullptr;
};

// So the save's tallies are a plain array. content_arcade.cpp asserts the count against it.
inline constexpr int kArcadeMaxCabinets = 8;

const ArcadeGameDef* arcadeGames();
int arcadeGameCount();
// Or -1.
int arcadeGameIndexById(const char* id);
// Or nullptr. By ENGINE, because a RULES page also opens from MAINT and a hatch, with no cabinet in
// play.
const ArcadeGameDef* arcadeGameByKind(ArcadeGameKind kind);

}  // namespace mal
