// emote.h: the pet's gestures. A small 1-bit mark the pet makes over or beside itself
// (an "!" after a meal, squiggles of excitement, a rising heart), seated against the box
// its drawing occupies, so one gesture fits every creature on every screen that shows one.
//
// A gesture is a pure function of how many heartbeats ago it began. Whoever plays one keeps
// only that count, so a screen can hold a gesture at any beat and draw exactly that beat.
#pragma once

#include <cstdint>

namespace mal {

class Framebuffer;
struct PlacedSprite;

// Each names what plays it, and a happy pet plays Tune, Love, Sparkle and Excited of its own accord
// (idle_mood.h). A hand on the pet gets the one that says how it is (Game::petIt). Only the meal's plays where it happens, in the feeding modal;
// the rest wait on the habitat (HomeHabitat::cue) and play once it is on screen.
enum class Emote : uint8_t {
    None,
    Exclaim,    // "!" popping up over its head: a meal
    Question,   // "?" tilting over its head: a network or a creature it never met
    Excited,    // squiggles wiggling at both sides of its head: a level gained
    Love,       // a heart floating up: Bond gained
    Sweat,      // a drop sliding down its brow: a fight fragmented it
    Sleepy,     // Zs climbing away: the fight that spent its last Bandwidth
    Cross,      // a throbbing vein mark at its temple: a care mistake
    Sparkle,    // twinkles flaring around it: an achievement
    Tune,       // a note bobbing off to the side: a fight or an arcade game won
};

// Every gesture but None, in Emote order: what a picker steps through.
constexpr int kEmoteCount = 9;
inline Emote emoteAt(int i) { return static_cast<Emote>(i + 1); }

// Where a pet's drawing sits on screen, in active px: the span its pixels cover, the top
// of its head and the row its feet stand on. `ceiling` is the highest row a mark may
// use; a mark with no room above the head goes beside it instead.
struct PetBox {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int ceiling = 0;
};
PetBox petBox(const PlacedSprite& pet);

const char* emoteName(Emote e);
// How many heartbeats it plays for. Drawn at a beat past this, it draws nothing.
int emoteBeats(Emote e);
void drawEmote(Framebuffer& fb, Emote e, int beat, const PetBox& box);

}  // namespace mal
