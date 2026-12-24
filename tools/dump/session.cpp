#include "session.h"

#include <cstdlib>
#include <cstring>

#include "core/content/story.h"
#include "core/model/hacker_rank.h"

namespace mal::dump {

Words::Words(int argc, char** argv) {
    for (int i = 3; i < argc; ++i) words_.push_back(argv[i]);
}

bool Words::has(const char* word) const {
    for (const char* w : words_)
        if (std::strcmp(w, word) == 0) return true;
    return false;
}

const char* Words::after(const char* prefix) const {
    for (const char* w : words_)
        if (const char* rest = wordAfter(w, prefix)) return rest;
    return nullptr;
}

int Words::number(const char* prefix, int def) const {
    const char* rest = after(prefix);
    return rest ? std::atoi(rest) : def;
}

const char* wordAfter(const char* word, const char* prefix) {
    const size_t n = std::strlen(prefix);
    return std::strncmp(word, prefix, n) == 0 ? word + n : nullptr;
}

void Session::press(Button b) { game.onButton({b, true, false}); }
void Session::release(Button b) { game.onButton({b, false, false}); }
void Session::chord() { game.onButton({Button::A, true, true}); }

void Session::tap(Button b, int times) {
    for (int i = 0; i < times; ++i) {
        press(b);
        release(b);
    }
}

void Session::run(int steps, uint32_t stepMs) {
    for (int i = 0; i < steps; ++i) game.tick(clock += stepMs);
}

void Session::runFight(int maxBeats) {
    for (int i = 0; i < maxBeats && game.combat().outcome() == Combat::Outcome::Ongoing; ++i)
        run(1);
}

void Session::enterSlot(SubmenuId id) {
    tap(Button::A);           // summons the carousel
    while (carouselSlots()[game.cursor()].id != id) tap(Button::A);
    press(Button::B);
}

void Session::enterExplCat(ExplCat cat) {
    enterSlot(SubmenuId::Expl);
    const int want = explCatRow(cat);
    for (int i = 0; i < kExplCatRows && game.explScreen().row() != want; ++i) tap(Button::A);
    press(Button::B);
}

void Session::enterHackerSlot(HackerSlotId id) {
    tap(Button::A);           // summons the Hacker cursor
    while (hackerCarouselSlots()[game.cursor()].id != id) tap(Button::A);
    press(Button::B);
}

void useItem(Game& g, const char* id) {
    if (const ItemDef* d = g.content().item(id)) g.useItem(*d, ItemUseFrom::Bag);
}

void openCache(Game& g, const char* id) {
    if (const ItemDef* d = g.content().item(id)) g.openSealedCache(*d);
}

void setNetworksSeen(Game& g, int n) {
    g.liveOperator().networksSeen = n;
    g.liveOperator().hackerRank = hackerRankForNetworksSeen(n);
}

void markEveryStoryRead(Game& g) {
    for (int i = 0, n = storyEntryCount(); i < n; ++i) g.markStoryRead(storyEntryAt(i).chapter);
}

void clearSubAreas(Game& g, int area) {
    for (int s = 0; s < kExplSubAreas; ++s) g.liveOperator().world.subCleared[area][s] = true;
}

void clearAreas(Game& g, int areas) {
    for (int a = 0; a < areas; ++a) {
        g.liveOperator().world.sectorCleared[a] = true;
        clearSubAreas(g, a);
    }
}

} // namespace mal::dump
