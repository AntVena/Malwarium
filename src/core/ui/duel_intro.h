// duel_intro.h: the versus card a linked duel opens on, before the first blow: the two pets,
// whose they are and who they fight for, and whether a flag is at stake.
//
// PURE: the Combat screen (game/fight_screen.cpp) builds the view and owns the clock.
#pragma once

namespace mal {

class Framebuffer;
struct SpriteData;

struct DuelIntroSide {
    const SpriteData* sprite = nullptr;
    const char* tag = "";
    const char* petName = "";
    const char* crewName = "";   // empty draws no crew line
    bool crewRed = false;
};

struct DuelIntroView {
    DuelIntroSide local;
    DuelIntroSide rival;
    int level = 0;               // the one they both fight at (levelPvpFighters)
    bool flag = false;           // a handshake flag is at stake
    bool caught = false;         // ...and the local operator is the one holding it
    int step = 0;                // anim ticks (kCombatAnimMs) since the card opened
    int beat = 0;
};
void drawDuelIntro(Framebuffer& fb, const DuelIntroView& v);

}  // namespace mal
