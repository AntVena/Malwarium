// duel_card.h: the card a linked duel opens and closes on: the two pets, whose they are and
// who they fight for. Before the first blow it says what is at stake; after the last, who
// won, with the loser gone and any flag beside whoever keeps it.
//
// PURE: the Combat screen (game/fight_screen.cpp) draws the opening and the LINK screen
// (game/link_screen.cpp) the verdict, each on its own clock.
#pragma once

#include <cstdint>

#include "core/content/content_crews.h"

namespace mal {

class Framebuffer;
struct SpriteData;

struct DuelCardSide {
    const SpriteData* sprite = nullptr;
    const char* tag = "";
    const char* petName = "";
    const char* crewName = "";   // empty draws no crew line
    CrewTeam team = CrewTeam::Blue;
};

struct DuelIntroView {
    DuelCardSide local;
    DuelCardSide rival;
    int level = 0;               // the one they both fight at (levelPvpFighters)
    bool flag = false;           // a handshake flag is at stake
    bool caught = false;         // ...and the local operator is the one holding it
    int step = 0;                // anim ticks (kCombatAnimMs) since the card opened
    int beat = 0;
};
void drawDuelIntro(Framebuffer& fb, const DuelIntroView& v);

// The verdict in words, which the card shows and the sound follows.
enum class DuelVerdict : uint8_t { Won, Lost, Draw, FlagTaken, FlagMissed, FlagDefended, FlagLost };

struct DuelVerdictView {
    DuelCardSide local;
    DuelCardSide rival;
    DuelVerdict verdict = DuelVerdict::Won;
    int step = 0;                // anim ticks (kCombatAnimMs) since the verdict opened
    int beat = 0;
};
void drawDuelVerdict(Framebuffer& fb, const DuelVerdictView& v);

}  // namespace mal
