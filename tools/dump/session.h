// session.h: what a dump scene works with: the words it was asked for, the Game it drives,
// and the presses and beats it drives it by. tools/dump_frame.cpp's header lists the words.
#pragma once
#include <cstdint>
#include <vector>

#include "tunables.h"
#include "core/app/game.h"
#include "core/ui/carousel.h"
#include "core/ui/expl_screen.h"
#include "core/ui/storefront_screen.h"
#include "core/ui/walk_screens.h"

namespace mal::dump {

// The words after the beat count and the output path, in the order they were given.
class Words {
public:
    Words(int argc, char** argv);

    bool has(const char* word) const;
    // What follows `prefix` ("pet:paypup" -> "paypup"), or null when no word carries it.
    const char* after(const char* prefix) const;
    // The same as a number ("row:3" -> 3), or `def`.
    int number(const char* prefix, int def = 0) const;

    std::vector<const char*>::const_iterator begin() const { return words_.begin(); }
    std::vector<const char*>::const_iterator end() const { return words_.end(); }

private:
    std::vector<const char*> words_;
};

// What `word` carries after `prefix`, or null when it does not start with it.
const char* wordAfter(const char* word, const char* prefix);

struct Session {
    Game& game;
    const Words& words;
    int beats;                // how far the caller asked to land
    uint32_t clock = 0;       // the last instant the Game was ticked at; it only advances

    bool on(const char* word) const { return words.has(word); }
    int num(const char* prefix, int def = 0) const { return words.number(prefix, def); }

    // A COMPLETE press, down and up. Lists read B and C as a tap/hold pair, so there a
    // press edge alone only ARMS the gesture and settles nothing.
    void tap(Button b, int times = 1);
    // The press edge alone, for a gesture that is about to be held.
    void press(Button b);
    void release(Button b);
    void chord();             // A+C

    // `steps` more ticks, `stepMs` apart.
    void run(int steps, uint32_t stepMs = kHeartbeatMs);
    // Ticks until the fight is decided, or `maxBeats` pass.
    void runFight(int maxBeats);

    // From the idle habitat, the menu slot `id` opened.
    void enterSlot(SubmenuId id);
    // EXPL opens on its activity picker (ui_state.h's ExplCat); this opens one of its rows.
    void enterExplCat(ExplCat cat);
    // From the Hacker face at rest, its slot `id` opened.
    void enterHackerSlot(HackerSlotId id);
};

// The steps an ITEMS or VAULT row takes, by item id: a scene names the item it stocked.
// An unknown id does nothing, as picking a row that is not there would.
void useItem(Game& g, const char* id);
void openCache(Game& g, const char* id);

// A Hacker Rank partway up the ladder without a radio. The rank is stored beside the
// count, and a sighting the walk resolves raises both, with the celebration most scenes
// do not want.
void setNetworksSeen(Game& g, int n);

// Every STORY chapter marked read, so a walk scene is never stopped by one.
void markEveryStoryRead(Game& g);

// The five sub-areas of one area cleared, and the first `areas` areas beaten whole.
void clearSubAreas(Game& g, int area);
void clearAreas(Game& g, int areas);

} // namespace mal::dump
