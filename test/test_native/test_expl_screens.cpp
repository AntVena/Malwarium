// test_expl_screens.cpp: native gates for what EXPL's picker and list (core/ui/expl_picker.h,
// core/ui/expl_screen.h) and the screens a walk puts up (core/ui/walk_screens.h) say, looked
// for in the drawn frame.
#include "test_gates.h"

#include <algorithm>
#include <iterator>

#include "core/content/content_tournament.h"
#include "core/ui/expl_layout.h"
#include "core/ui/gauges.h"

namespace {

const ContentRegistry& content() {
    static const ContentRegistry reg = ContentRegistry::embedded();
    return reg;
}

bool reads(const Framebuffer& fb, const std::string& s, Pal c) {
    return finds(fb, s.c_str(), palColor(c));
}

// The same for a line longer than its row, by the part that shows before it scrolls.
bool opens(const Framebuffer& fb, const std::string& s, Pal c) {
    return reads(fb, s.substr(0, 20), c);
}

// One drawing of the EXPL list with its own progress to draw it from.
struct Ladder {
    bool areas[kExplSectors] = {};
    bool subs[kExplSectors * kExplSubAreas] = {};
    bool bosses[kExplSectors * kExplSubAreas] = {};
    ExplListView v;

    Ladder() {
        v.progress.areaCleared = areas;
        v.progress.subCleared = subs;
        v.progress.subBossUnlocked = bosses;
        v.winsToBoss = 10;
    }
    Ladder(const Ladder&) = delete;

    Framebuffer in(ExplCat cat, int navArea, int cursor) {
        v.cat = cat;
        v.navArea = navArea;
        v.cursor = cursor;
        Framebuffer fb(kActiveW, kActiveH);
        drawExplList(fb, content(), v);
        return fb;
    }
};

int headerRow(int area) { return kExplLeadRows + area * kExplRowsPerArea; }

}  // namespace

// --- Gate: the activity picker says how far into each activity the player is ---
void test_expl_picker_says_where_each_activity_stands() {
    bool areas[kExplSectors] = {};
    ExplPickerView v;
    v.areaCleared = areas;
    const auto on = [&](ExplCat c) {
        v.cursor = explCatRow(c);
        return drawn([&](Framebuffer& f) { drawExplPicker(f, content(), v); });
    };

    // A fresh device has the ladder and three doors it cannot see behind.
    Framebuffer fb = on(ExplCat::Story);
    CHECK(reads(fb, "STORY", Pal::ACCENT) && reads(fb, "THE AREA LADDER", Pal::INK_DIM));
    CHECK(reads(fb, fmt("0/%d AREAS CLEARED", kExplSectors), Pal::INK_DIM));
    CHECK(reads(fb, "??????", Pal::INK_DIM) && reads(fb, "LOCKED", Pal::INK_DIM));
    CHECK(!reads(fb, "ENDLESS", Pal::INK) && !reads(fb, kTourneyName, Pal::INK));
    CHECK(!reads(fb, "CHAPTERS", Pal::INK));
    CHECK(hints(fb, "A NEXT  B OPEN  C BACK", Pal::INK));

    for (bool& a : areas) a = true;
    areas[kExplSectors - 1] = false;
    v.storyChapters = 9;
    fb = on(ExplCat::Story);
    CHECK(reads(fb, fmt("%d/%d AREAS CLEARED", kExplSectors - 1, kExplSectors), Pal::INK_DIM));
    CHECK(reads(fb, "ENDLESS", Pal::INK) && reads(fb, "NO RUN YET", Pal::INK_DIM));
    CHECK(reads(fb, kTourneyName, Pal::INK) && reads(fb, "NO RUN IN PLAY", Pal::INK_DIM));
    CHECK(reads(fb, "CHAPTERS", Pal::INK) && reads(fb, "9 UNLOCKED", Pal::INK_DIM));
    CHECK(!reads(fb, "??????", Pal::INK_DIM));

    // The deepest of the zones speaks for ENDLESS, and a bracket counts rounds from one.
    v.bestDepth[kEndlessZoneCount - 1] = 23;
    v.tourneyRunning = true;
    v.tourneyRound = 1;
    v.tourneyAlive = 3;
    fb = on(ExplCat::Endless);
    CHECK(reads(fb, "BEST DEPTH 23", Pal::INK_DIM) && reads(fb, "ROUND 2 - 3 LEFT", Pal::INK_DIM));
}

// --- Gate: STORY's zone rows name what is open, and what each still holds ---
void test_expl_zone_rows_say_how_far_the_ladder_goes() {
    Ladder at;
    int learn[kExplSectors] = {};
    at.v.areaMovesToLearn = learn;
    at.areas[0] = true;
    for (int s = 0; s < kExplSubAreas; ++s) at.subs[s] = true;
    at.subs[kExplSubAreas] = at.subs[kExplSubAreas + 1] = true;
    // Unlocked bosses are not cleared sub-areas.
    for (int s = 0; s < kExplSubAreas; ++s) at.bosses[kExplSubAreas + s] = true;
    learn[0] = 4;
    const Framebuffer fb = at.in(ExplCat::Story, -1, headerRow(1));
    CHECK(reads(fb, "STORY", Pal::ACCENT));                         // the breadcrumb
    CHECK(reads(fb, area(0).name, Pal::INK) && reads(fb, area(1).name, Pal::ACCENT));
    CHECK(!reads(fb, area(2).name, Pal::INK) && !reads(fb, area(2).name, Pal::INK_DIM));
    CHECK(reads(fb, "??????", Pal::INK_DIM) && reads(fb, "LOCKED", Pal::INK_DIM));
    CHECK(reads(fb, fmt("2/%d CLEARED", kExplSubAreas), Pal::INK_DIM));
    CHECK(reads(fb, "?4", Pal::CALM) && reads(fb, "BEAT", Pal::INK_DIM));
    CHECK(hints(fb, "A NEXT  B OPEN  C BACK", Pal::INK));
}

// --- Gate: a row's state tag says what the place is, and only what can be acted on is bright ---
void test_expl_tags_say_what_the_row_is() {
    Ladder at;
    at.areas[0] = true;
    for (int s = 0; s < kExplSubAreas; ++s) at.subs[kExplSubAreas + s] = true;
    const Framebuffer ladder = at.in(ExplCat::Story, -1, headerRow(0));
    CHECK(beside(ladder, area(1).name, Pal::INK, "> BOSS", Pal::ACCENT));
    const Framebuffer inside = at.in(ExplCat::Story, 0, headerRow(0) + 1);
    CHECK(beside(inside, area(0).subAreas[1], Pal::INK, "OPEN", Pal::CALM));

    // A sub-area counts its own moves, not the same rung's of another area.
    int one[kExplSectors * kExplSubAreas] = {};
    one[kExplSubAreas + 2] = 6;
    at.v.subMovesToLearn = one;
    CHECK(reads(at.in(ExplCat::Story, 1, headerRow(1)), "?6", Pal::CALM));
    CHECK(!reads(at.in(ExplCat::Story, 0, headerRow(0)), "?6", Pal::CALM));

    // A zone the ladder has not opened keeps its glyph and its moves to itself.
    int learn[kExplSectors], subLearn[kExplSectors * kExplSubAreas];
    std::fill(std::begin(learn), std::end(learn), 7);
    std::fill(std::begin(subLearn), std::end(subLearn), 7);
    at.v.areaMovesToLearn = learn;
    at.v.subMovesToLearn = subLearn;
    std::fill(std::begin(at.v.endlessMovesToLearn), std::end(at.v.endlessMovesToLearn), 7);
    for (bool& a : at.areas) a = false;
    const auto glyphs = [](Framebuffer fb) {
        fb.fillRect(kMargin + kRowIcon, 0, kActiveW, kActiveH, palColor(Pal::PAPER));
        fb.fillRect(0, 0, kActiveW, kItemsRowTop, palColor(Pal::PAPER));
        fb.fillRect(0, kActiveH - kHintBandH, kActiveW, kHintBandH, palColor(Pal::PAPER));
        return fb;
    };
    const Framebuffer endless = at.in(ExplCat::Endless, -1, -1);
    CHECK(reads(endless, "LOCKED", Pal::INK_DIM) && !reads(endless, "?7", Pal::CALM));
    CHECK(!anyNonPaper(glyphs(endless), 0, 0, kActiveW, kActiveH));
    // On a fresh ladder only the first area is there to see.
    const Framebuffer fresh = glyphs(at.in(ExplCat::Story, -1, -1));
    CHECK(anyNonPaper(fresh, 0, kExplListTop, kActiveW, kExplListTop + 30));
    CHECK(!anyNonPaper(fresh, 0, kExplListTop + 30, kActiveW, kActiveH));
    const Framebuffer shut = at.in(ExplCat::Story, 1, headerRow(1));
    CHECK(reads(shut, "??????", Pal::INK_DIM) && !reads(shut, "?7", Pal::CALM));
    for (const char* sub : area(1).subAreas)
        CHECK(!reads(shut, sub, Pal::INK) && !reads(shut, sub, Pal::INK_DIM));
}

// --- Gate: a zone wears its own glyph, and one not drawn yet an empty frame ---
void test_expl_rows_wear_their_own_glyph() {
    Ladder at;
    for (bool& a : at.areas) a = true;
    const Framebuffer fb = at.in(ExplCat::Story, -1, -1);
    // Row `slot`'s glyph column, laid beside the glyph it should be.
    const auto wears = [](const Framebuffer& page, const SpriteData* icon, int slot, int pitch) {
        const int y = kExplListTop + slot * pitch;
        const Framebuffer want =
            drawn([&](Framebuffer& f) { drawExplIconSlot(f, icon, y, pitch); });
        return !regionDiffers(page, want, kExplIconX, y, kExplIconX + kRowIcon, y + pitch);
    };
    const int pitch = 30;
    for (int a = 0; a < kExplSectors; ++a) {
        const SpriteData* icon = content().derivedSprite("ICON_SECTOR_", area(a).id);
        CHECK(icon && wears(fb, icon, a, pitch));
        CHECK(reads(fb, area(a).name, Pal::INK));
    }
    CHECK(!wears(fb, nullptr, 0, pitch));
    const Framebuffer blank = drawn([&](Framebuffer& f) { drawExplIconSlot(f, nullptr, 40, 30); });
    CHECK(blank.get(kExplIconX, 45) == palColor(Pal::TRACK));
    CHECK(blank.get(kExplIconX + 1, 46) == palColor(Pal::PAPER));

    // The picker's activities, and a locked one that shows neither glyph nor frame.
    ExplPickerView v;
    const auto picker = [&] {
        return drawn([&](Framebuffer& f) { drawExplPicker(f, content(), v); });
    };
    v.cursor = -1;
    v.areaCleared = at.areas;
    v.storyChapters = 1;
    const int tall = (kExplListBottom - kExplListTop) / kExplCatRows;
    const auto sheet = [&](ExplCat c) {
        switch (c) {
            case ExplCat::Story: return content().sprite("ICON_EXPL_STORY");
            case ExplCat::Chapters: return content().sprite("ICON_EXPL_CHAPTERS");
            case ExplCat::Endless: return content().sprite(kEndlessZones[0]->icon);
            default: return content().derivedSprite("ICON_SECTOR_", area(kTourneyAreaIndex).id);
        }
    };
    const Framebuffer all = picker();
    for (int row = 0; row < kExplCatRows; ++row)
        CHECK(wears(all, sheet(explCatAt(row)), row, tall));
    v.areaCleared = nullptr;
    v.storyChapters = 0;
    const Framebuffer fresh = picker();
    for (int row = 1; row < kExplCatRows; ++row) {
        const int y = kExplListTop + row * tall;
        CHECK(!anyNonPaper(fresh, kExplIconX, y, kExplIconX + kRowIcon, y + tall));
    }
    // A locked row's one line stands in the middle of it.
    int lockY = -1;
    CHECK(finds(fresh, "LOCKED", palColor(Pal::INK_DIM), nullptr, &lockY));
    CHECK(lockY == kExplListTop + tall + (tall - kFontH) / 2);
}

// --- Gate: the row in focus says so, and it is the only one that says it all ---
void test_expl_focus_is_the_row_it_marks() {
    Ladder at;
    for (bool& a : at.areas) a = true;
    const auto marked = [](const Framebuffer& fb, int y, int pitch) {
        const bool bar = fb.get(kActiveW - 4, y + 1) == palColor(Pal::TRACK);
        const bool caret = fb.get(4, y + pitch / 2) == palColor(Pal::ACCENT);
        CHECK(bar == caret);
        return bar;
    };
    for (int on = 0; on < kExplSectors; ++on) {
        const Framebuffer fb = at.in(ExplCat::Story, -1, headerRow(on));
        for (int a = 0; a < kExplSectors; ++a)
            CHECK(marked(fb, kExplListTop + a * 30, 30) == (a == on));
    }
    ExplPickerView v;
    v.areaCleared = at.areas;
    v.storyChapters = 1;
    const int tall = (kExplListBottom - kExplListTop) / kExplCatRows;
    for (int on = 0; on < kExplCatRows; ++on) {
        v.cursor = on;
        const Framebuffer fb = drawn([&](Framebuffer& f) { drawExplPicker(f, content(), v); });
        for (int row = 0; row < kExplCatRows; ++row) {
            CHECK(marked(fb, kExplListTop + row * tall, tall) == (row == on));
            CHECK(opens(fb, explCatBlurb(explCatAt(row)), Pal::INK_DIM) == (row == on));
        }
    }
    // The gauntlet is ruled off from the sub-areas under it.
    const Framebuffer inside = at.in(ExplCat::Story, 0, headerRow(0) + 1);
    CHECK(inside.get(kActiveW / 2, kExplListTop + 30 - 1) == palColor(Pal::TRACK));
    // The breadcrumb's separator stands between EXPL and where the player is.
    CHECK(finds(inside, ">", palColor(Pal::INK_DIM)));
}

// --- Gate: a name or a line too long for its row travels only in focus, and stops short of the
// count and the tag beside it ---
void test_expl_long_names_travel_only_in_focus() {
    Ladder at;
    int learn[kExplSectors * kExplSubAreas];
    std::fill(std::begin(learn), std::end(learn), 88);
    at.v.subMovesToLearn = learn;
    // The longest sub-area name on the ladder, with its boss up: a long line under it too.
    int sector = 0, sub = 0;
    for (int a = 0; a < kExplSectors; ++a)
        for (int s = 0; s < kExplSubAreas; ++s)
            if (textWidth(area(a).subAreas[s]) > textWidth(area(sector).subAreas[sub]))
                sector = a, sub = s;
    for (int a = 0; a < sector; ++a) at.areas[a] = true;
    at.bosses[sector * kExplSubAreas + sub] = true;
    const int row = headerRow(sector) + 1 + sub, top = kExplListTop + (1 + sub) * 30;
    const auto moves = [&](int cursor, int y0, int y1) {
        at.v.beat = 0;
        const Framebuffer still = at.in(ExplCat::Story, sector, cursor);
        for (int beat = 4; beat < 80; beat += 4) {        // whole pulses, so the ink holds
            at.v.beat = beat;
            if (regionDiffers(still, at.in(ExplCat::Story, sector, cursor), 0, y0, kActiveW, y1))
                return true;
        }
        return false;
    };
    const int away = headerRow(sector) + 1 + (sub + 1) % kExplSubAreas;
    CHECK(moves(row, top + 5, top + 5 + kFontH) && !moves(away, top + 5, top + 5 + kFontH));
    CHECK(!moves(away, top + 18, top + 18 + kFontH));

    at.v.beat = 0;
    const Framebuffer fb = at.in(ExplCat::Story, sector, away);
    int leadX = -1, leadY = -1, tagX = -1;
    CHECK(onRow(fb, "?88", Pal::CALM, top + 5) && onRow(fb, "> BOSS", Pal::ACCENT, top + 5));
    leadX = kActiveW - 2 * kMargin - textWidth("> BOSS") - textWidth("?88");
    tagX = kActiveW - kMargin - textWidth("> BOSS");
    leadY = top + 5;
    for (int x : {leadX, tagX})
        for (int i = x - kMargin; i < x; ++i)
            for (int j = 0; j < kFontH; ++j)
                CHECK(fb.get(i, leadY + j) == palColor(Pal::PAPER));
    for (int i = leadX; i < kActiveW; ++i)
        for (int j = 0; j < kFontH; ++j) CHECK(fb.get(i, leadY + j) != palColor(Pal::INK));
}

// --- Gate: a boss's name too long for the line under its sub-area travels in focus ---
void test_expl_long_detail_travels_in_focus() {
    int sector = 0, sub = 0;
    for (int a = 0; a < kExplSectors; ++a)
        for (int s = 0; s < kExplSubAreas; ++s)
            if (textWidth(area(a).subBosses[s].name) >
                textWidth(area(sector).subBosses[sub].name))
                sector = a, sub = s;
    CHECK(textWidth("BOSS: ") + textWidth(area(sector).subBosses[sub].name) >
          kActiveW - kMargin - kExplTextX);
    Ladder at;
    for (int a = 0; a < sector; ++a) at.areas[a] = true;
    at.bosses[sector * kExplSubAreas + sub] = true;
    const int y = kExplListTop + (1 + sub) * 30 + 18;
    const auto line = [&](int cursor, int beat) {
        at.v.beat = beat;
        return at.in(ExplCat::Story, sector, cursor);
    };
    const auto moves = [&](int cursor) {
        bool moved = false;
        for (int beat = 1; beat < 80 && !moved; ++beat)
            moved = regionDiffers(line(cursor, 0), line(cursor, beat), 0, y, kActiveW,
                                  y + kFontH);
        return moved;
    };
    CHECK(moves(headerRow(sector) + 1 + sub));
    CHECK(!moves(headerRow(sector) + 1 + (sub + 1) % kExplSubAreas));
}

// --- Gate: the pips under a zone's name count how deep it stands ---
void test_expl_zone_pips_count_its_depth() {
    Ladder at;
    for (bool& a : at.areas) a = true;
    const Framebuffer fb = at.in(ExplCat::Story, -1, -1);
    for (int a = 0; a < kExplSectors; ++a)
        for (int i = 0; i < kExplSectors; ++i)
            CHECK((fb.get(kExplTextX + i * 8 + 2, kExplListTop + a * 30 + 18 + 2) ==
                   palColor(Pal::ACCENT)) == (i < explSectorTier(a)));
}

// --- Gate: difficulty pips light one per step, and the rest stay hollow ---
void test_difficulty_pips_count_what_they_mark() {
    for (int lit = 0; lit <= 4; ++lit) {
        Framebuffer fb(kActiveW, kActiveH);
        fb.clear(palColor(Pal::PAPER));
        drawDifficultyPips(fb, 20, 20, lit, 4);
        for (int i = 0; i < 4; ++i)
            CHECK(fb.get(20 + i * 8 + 2, 22) == palColor(i < lit ? Pal::ACCENT : Pal::PAPER));
    }
}

// --- Gate: an endless zone's row speaks in the zone's own words ---
void test_expl_endless_rows_use_their_own_words() {
    Ladder at;
    Framebuffer fb = at.in(ExplCat::Endless, -1, 0);
    CHECK(!reads(fb, kEndlessZones[0]->name, Pal::INK) && reads(fb, "??????", Pal::INK_DIM));

    for (bool& a : at.areas) a = true;
    for (int z = 0; z < kEndlessZoneCount; ++z) {
        const EndlessZoneDef& zone = *kEndlessZones[z];
        const int other = (z + 1) % kEndlessZoneCount;
        at.v.progress.exploringSector = kAreaCount + z;
        at.v.bestDepth[z] = 17;
        at.v.bestDepth[other] = 0;
        fb = at.in(ExplCat::Endless, -1, z);
        CHECK(reads(fb, zone.name, Pal::ACCENT) && reads(fb, zone.words.running, Pal::ACCENT));
        CHECK(opens(fb, fmt(zone.words.best, 17), Pal::INK_DIM));
        CHECK(hints(fb, zone.words.hint, Pal::INK));
        const EndlessWords& rest = kEndlessZones[other]->words;
        // The depth stands in the part of the line that never scrolls away.
        CHECK(std::strstr(fmt(zone.words.best, 17).substr(0, 20).c_str(), "17"));
        CHECK(reads(fb, rest.enter, Pal::ACCENT) && opens(fb, rest.noRun, Pal::INK_DIM));
    }
}

// --- Gate: inside an area each row says what it is worth pressing for ---
void test_expl_area_rows_say_what_b_is_for() {
    Ladder at;
    const AreaDef& a = area(0);
    const int boss = headerRow(0);
    const auto on = [&](int row) { return at.in(ExplCat::Story, 0, row); };
    at.v.streakWins = 6;

    // Sub 0 beaten, sub 1's boss up, sub 2 being walked, the rest open.
    at.subs[0] = true;
    at.bosses[0] = at.bosses[1] = true;
    at.v.progress.exploringSector = 0;
    at.v.progress.exploringSub = 2;
    Framebuffer fb = on(boss + 2);
    CHECK(reads(fb, a.name, Pal::ACCENT));                          // the breadcrumb
    CHECK(reads(fb, "AREA GAUNTLET", Pal::INK_DIM) && !reads(fb, a.areaBossName, Pal::INK));
    CHECK(reads(fb, fmt("1/%d SUB-AREAS CLEARED", kExplSubAreas), Pal::INK_DIM));
    CHECK(reads(fb, "RE-ARM TO FARM", Pal::INK_DIM));
    CHECK(opens(fb, fmt("BOSS: %s", a.subBosses[1].name), Pal::INK_DIM));
    CHECK(reads(fb, "WINS 6/10", Pal::INK_DIM) && reads(fb, "BOSS AT 10 WINS", Pal::INK_DIM));
    Framebuffer numbers = fb;                        // the glyph column alone
    numbers.fillRect(kMargin + kRowIcon, 0, kActiveW, kActiveH, palColor(Pal::PAPER));
    for (int s = 0; s < kExplSubAreas; ++s) {
        int nameY = -1, numY = -2;
        CHECK(finds(fb, a.subAreas[s], palColor(Pal::INK), nullptr, &nameY));
        const std::string number = fmt("%d", s + 1);
        CHECK(finds(numbers, number.c_str(), palColor(Pal::INK_DIM), nullptr, &numY));
        // The number stands beside its own two lines, not a neighbour's.
        CHECK(numY > nameY && numY < nameY + 2 * kFontH);
    }
    CHECK(hints(fb, "A NEXT  B FIGHT  C BACK", Pal::INK));
    CHECK(hints(on(boss + 1), "A NEXT  B FARM  C BACK", Pal::INK));
    CHECK(hints(on(boss + 3), "A NEXT  B EXPLORE  C BACK", Pal::INK));

    // All five down, the gauntlet has a name and a warning; beaten, it can be run again.
    for (int s = 0; s < kExplSubAreas; ++s) at.subs[s] = true;
    fb = on(boss);
    CHECK(reads(fb, a.areaBossName, Pal::ACCENT));
    CHECK(reads(fb, fmt("ALL %d BOSSES, NO HEAL", kExplSubAreas), Pal::INK_DIM));
    CHECK(hints(fb, "A NEXT  B FIGHT  C BACK", Pal::INK));
    at.areas[0] = true;
    fb = on(boss);
    CHECK(reads(fb, "> RERUN", Pal::ACCENT) && opens(fb, fmt("TITLE: %s", a.title), Pal::INK_DIM));
    CHECK(hints(fb, "A NEXT  B RERUN  C BACK", Pal::INK));
}

// --- Gate: EXPL's list is told what the game knows ---
void test_expl_list_shows_the_running_game() {
    // The armed sub-area's own streak, and the gauntlet row's own count of moves.
    {
        Game g{StartMode::Hatched, "bruinforce"};
        g.addCombatXp(600000);                      // a pet that wins what it meets
        markEveryStoryRead(g);
        setAutoProgress(g, false);
        g.startExplore(0, 1);
        uint32_t t = 0;
        for (int i = 0; i < 4000 && g.exploreWalk().streak == 0; ++i) {
            if (g.nav() == Game::Nav::Idle) pingExplore(g);
            else if (g.nav() == Game::Nav::Shop || g.nav() == Game::Nav::ModShop) tapC(g);
            else if (g.nav() != Game::Nav::Combat) tapB(g);
            else if (g.combat().outcome() == Combat::Outcome::Ongoing) g.tick(t += kHeartbeatMs);
            else tapB(g);
        }
        CHECK(g.exploreWalk().streak == 1);
        while (g.nav() != Game::Nav::Idle) tapB(g);
        enterSubmenuId(g, SubmenuId::Expl);
        CHECK(says(g, fmt("WINS 1/%d", kExploreStreakToBoss).c_str(), Pal::INK_DIM));
        g.liveOperator().world.sectorCleared[0] = true;
        CHECK(toLearn(g, areaGauntletMovePool(0)) > 0);
        // On the gauntlet's own row, above every sub-area's.
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        int countY = kActiveH, subY = 0;
        const std::string count = fmt("?%d", toLearn(g, areaGauntletMovePool(0)));
        CHECK(finds(fb, count.c_str(), palColor(Pal::CALM), nullptr, &countY));
        CHECK(finds(fb, area(0).subAreas[0], palColor(Pal::INK), nullptr, &subY));
        CHECK(countY < subY);
    }
    // An endless zone's count, and B into the zone the cursor is on.
    for (int z = 0; z < kEndlessZoneCount; ++z) {
        Game g{StartMode::Hatched, "bruinforce"};
        for (bool& cleared : g.liveOperator().world.sectorCleared) cleared = true;
        enterSubmenuId(g, SubmenuId::Expl);
        explPickCategory(g, ExplCat::Endless);
        tapB(g);
        while (g.explScreen().row() != z) tapA(g);
        CHECK(toLearn(g, endlessMovePool(z)) > 0);
        CHECK(says(g, fmt("?%d", toLearn(g, endlessMovePool(z))).c_str(), Pal::CALM));
        tapB(g);
        CHECK(g.nav() == Game::Nav::GearPrep && !g.exploreWalk().active);
        tapB(g);
        CHECK(g.exploreWalk().zone() == kEndlessZones[z]);
        // C comes out on the category it was in.
        Game back{StartMode::Hatched, "bruinforce"};
        for (bool& cleared : back.liveOperator().world.sectorCleared) cleared = true;
        enterSubmenuId(back, SubmenuId::Expl);
        explPickCategory(back, ExplCat::Endless);
        tapB(back);
        tapC(back);
        CHECK(back.explScreen().row() == explCatRow(ExplCat::Endless));
    }
    // B on a boss-ready rung fights that rung's boss, and C out of an area parks on it.
    {
        Game g{StartMode::Hatched, "bruinforce"};
        g.liveOperator().world.sectorCleared[0] = true;
        g.liveOperator().world.subBossUnlocked[1][3] = true;
        enterStoryLadder(g);
        tapA(g);
        tapB(g);
        tapC(g);
        CHECK(g.explScreen().row() == headerRow(1));
        tapB(g);
        while (g.explScreen().row() != headerRow(1) + 4) tapA(g);
        tapB(g);
        CHECK(g.gauntlet() && g.gauntlet()->sector == 1 && g.gauntlet()->sub == 3);
    }
    // A bracket part-fought counts who is left.
    {
        Game g{StartMode::Hatched, "bruinforce"};
        g.liveOperator().world.sectorCleared[0] = true;
        enterSubmenuId(g, SubmenuId::Expl);
        explPickCategory(g, ExplCat::Arena);
        tapB(g);
        const int left = tourneyAliveCount(g.tourneyRun()->alive);
        while (g.nav() == Game::Nav::Tourney) tapC(g);
        CHECK(g.nav() == Game::Nav::Submenu);
        CHECK(says(g, fmt("ROUND 1 - %d LEFT", left).c_str(), Pal::INK_DIM));
    }
}

// --- Gate: the walk's control list says why a switch is doing nothing ---
void test_explore_control_words_its_switches() {
    const auto draw = [](const ExploreControlView& v) {
        Framebuffer fb(kActiveW, kActiveH);
        drawExploreControl(fb, v);
        return fb;
    };
    ExploreControlView v;
    v.sinkholesHeld = 3;
    Framebuffer fb = draw(v);
    CHECK(reads(fb, "NO KEY", Pal::INK_DIM) && reads(fb, "SHORTCUT", Pal::INK_DIM));
    CHECK(reads(fb, "ON X3", Pal::ACCENT) && reads(fb, "AUTO-PROGRESS", Pal::INK));
    CHECK(reads(fb, "100%", Pal::INK) && hints(fb, "A NEXT  B DO  C BACK", Pal::INK_DIM));

    v.hasWarpKey = true;
    v.sinkholesHeld = 0;
    v.autoLabel = "AUTO-RECRAWL";
    v.sound = ExploreSound::OffInCfg;
    v.xpEfficiencyPct = 40;
    fb = draw(v);
    CHECK(!reads(fb, "NO KEY", Pal::INK_DIM) && reads(fb, "SHORTCUT", Pal::INK));
    CHECK(reads(fb, "ON - NONE", Pal::INK_DIM) && reads(fb, "AUTO-RECRAWL", Pal::INK));
    CHECK(reads(fb, "OFF IN CFG", Pal::INK_DIM) && reads(fb, "40%", Pal::WARN));

    v.sinkholeOn = false;
    v.autoOn = true;
    v.sound = ExploreSound::Muted;
    v.xpEfficiencyPct = 130;
    fb = draw(v);
    CHECK(reads(fb, "OFF", Pal::INK_DIM) && reads(fb, "ON", Pal::ACCENT));
    CHECK(reads(fb, "MUTED", Pal::INK_DIM) && reads(fb, "130%", Pal::CALM));
}

// --- Gate: a Wi-Fi event says what it found, and the pet eats that much of it ---
void test_wifi_event_says_and_shows_what_it_found() {
    WifiEventView v;
    v.sectorName = "CITRUS";
    v.banner = "A NEW NETWORK";
    v.outcomeLine = "IT LEFT A CACHE";
    v.discoveryLine = "HOME_ROUTER";
    v.fxBeat = 1000;                                 // the dissolve long over
    const auto glyphLeft = [&](WifiAbsorb a) {
        v.absorb = a;
        Framebuffer fb(kActiveW, kActiveH), bare(kActiveW, kActiveH);
        fb.clear(palColor(Pal::PAPER));
        drawWifiEvent(fb, v);
        CHECK(reads(fb, v.banner, Pal::ACCENT) && reads(fb, v.outcomeLine, Pal::INK_DIM));
        CHECK(reads(fb, v.discoveryLine, Pal::INK_DIM) && hints(fb, "B CONTINUE", Pal::INK));
        int px = 0;
        for (int y = 80; y < kActiveH - kHintBandH; ++y)
            for (int x = 0; x < kActiveW; ++x) px += fb.get(x, y) == palColor(Pal::ACCENT);
        return px;
    };
    const int whole = glyphLeft(WifiAbsorb::Untouched), some = glyphLeft(WifiAbsorb::Nibble);
    CHECK(whole > some && some > whole / 2);
    CHECK(glyphLeft(WifiAbsorb::Whole) == 0 && glyphLeft(WifiAbsorb::None) == 0);
}

// --- Gate: the readout after a wild fight says what the fight cost ---
void test_post_encounter_words_what_a_fight_cost() {
    const auto draw = [](int before, int after, PostEncounterFragState frag, int rise) {
        PostEncounterView v;
        v.bwBefore = before;
        v.bwAfter = after;
        v.bwMax = 20;
        v.fragState = frag;
        v.fragDelta = rise;
        Framebuffer fb(kActiveW, kActiveH);
        fb.clear(palColor(Pal::PAPER));
        drawPostEncounter(fb, v);
        CHECK(reads(fb, "ANY BUTTON", Pal::INK));
        return fb;
    };
    Framebuffer fb = draw(9, 8, PostEncounterFragState::Rose, 5);
    CHECK(reads(fb, "BANDWIDTH 8/20  -1", Pal::INK) && reads(fb, "FRAG +5", Pal::HOT));
    fb = draw(0, 0, PostEncounterFragState::Shielded, 0);
    CHECK(reads(fb, "BANDWIDTH 0/20  LOW", Pal::WARN) && reads(fb, "FRAG SHIELDED", Pal::CALM));
}

// --- Gate: the running game's own depth, bracket and unlearned moves reach EXPL's rows ---
void test_expl_shows_the_running_games_progress() {
    Game g{StartMode::Hatched, "bruinforce"};
    OperatorWorld& world = g.liveOperator().world;
    for (bool& cleared : world.sectorCleared) cleared = true;
    g.livePet().bestDepth[0] = 23;
    enterSubmenuId(g, SubmenuId::Expl);
    CHECK(says(g, "BEST DEPTH 23", Pal::INK_DIM));
    explPickCategory(g, ExplCat::Endless);
    tapB(g);
    CHECK(shows(g, "23"));
    tapC(g);
    explPickCategory(g, ExplCat::Arena);
    tapB(g);
    TourneyRun* run = const_cast<TourneyRun*>(g.tourneyRun());
    CHECK(run != nullptr);
    run->round = 1;
    g.onButton(lift(Button::B));
    tapC(g);
    CHECK(shows(g, "ROUND 2"));

    // Inside an area, a rung is marked while it has a move the pet has not learned.
    explPickCategory(g, ExplCat::Story);
    tapB(g);
    tapB(g);
    const auto marked = [&](int sub) {
        const Framebuffer fb = rendered(g);
        const std::string count = fmt("?%d", toLearn(g, subAreaMovePool(0, sub)));
        int y = -1;
        CHECK(finds(fb, area(0).subAreas[sub], palColor(Pal::INK), nullptr, &y));
        return onRow(fb, count, Pal::CALM, y);
    };
    CHECK(toLearn(g, subAreaMovePool(0, 0)) > 0 && marked(0));
    for (const MoveDef* m : g.content().allMoves()) g.livePet().moves.grant(m->id);
    CHECK(!marked(0));

    // Left alone inside an area, EXPL opens afresh: STORY is the areas again.
    g.onButton(lift(Button::A));
    for (int i = 0; i < 1000 && g.nav() != Game::Nav::Idle; ++i) g.tick(g.nowMs() + kHeartbeatMs);
    enterStoryLadder(g);
    CHECK(shows(g, area(1).name));
}
