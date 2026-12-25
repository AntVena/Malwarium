// test_stat_pages.cpp: native gates for what each STAT page draws and what it reports to the
// INDEX (core/ui/stat_pages.h).
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these.
#include "test_gates.h"

#include "core/model/event_log.h"
#include "core/render/ascii.h"
#include "core/ui/stat_pages.h"
#include "core/ui/stat_rows.h"

namespace {

const ContentRegistry& reg() {
    static const ContentRegistry r = ContentRegistry::embedded();
    return r;
}

// A pet of its own and everything a page reads beside it.
struct Reading {
    explicit Reading(const char* creature = "paypup") {
        pet = Game{StartMode::Hatched, creature}.petRecord();
    }
    Pet pet;
    EventLog log;
    int xpToNext = 100;
    bool hasNextEvo = true;
    uint32_t evoRemainMs = 0;
    int beat = 0;

    StatSources sources() const {
        StatSources s{pet, reg(), log};
        s.xpToNext = xpToNext;
        s.hasNextEvo = hasNextEvo;
        s.evoRemainMs = evoRemainMs;
        return s;
    }
    Framebuffer page(const StatPage& p, int scrollTop = 0, StatPager pager = {0, 9}) const {
        return drawn([&](Framebuffer& f) { p.draw(f, sources(), pager, scrollTop, beat); });
    }
    std::vector<StatIndexRow> index(const StatPage& p) const {
        std::vector<StatIndexRow> rows;
        p.indexRows(sources(), rows);
        return rows;
    }
};

bool barReads(const Framebuffer& fb, const std::string& bar) {
    const Framebuffer want = drawn([&](Framebuffer& f) { drawHintBand(f, bar.c_str()); });
    return !regionDiffers(fb, want, 0, kActiveH - kHintBandH, kActiveW, kActiveH);
}
int lit(const Framebuffer& fb, int x0, int y0, int w, int h, Pal p) {
    int n = 0;
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x) n += fb.get(x, y) == palColor(p);
    return n;
}
int rowOf(const Framebuffer& fb, const char* words, Pal ink) {
    int y = -1;
    CHECK(finds(fb, words, palColor(ink), nullptr, &y));
    return y;
}
std::string lastWord(const char* s) {
    const char* cut = std::strrchr(s, ' ');
    return cut ? cut + 1 : s;
}

}  // namespace

// --- Gate: the header's dots say which page of how many ---
void test_stat_header_dots_mark_the_open_page() {
    const Reading r;
    for (int at = 0; at < 4; ++at) {
        const Framebuffer fb = r.page(kStatBondPage, 0, {at, 4});
        for (int i = 0; i < 4; ++i) {
            const int x = kActiveW - 8 - (4 - i) * 8;
            CHECK(lit(fb, x, 8, 4, 4, i == at ? Pal::INK : Pal::INK_DIM) == 16);
        }
    }
}

// --- Gate: VITALS states the pet's own numbers, each beside its own name ---
void test_stat_vitals_reads_the_pet() {
    Reading r;
    r.pet.generation = 3;
    r.pet.level = 7;
    r.pet.xp = 40;
    r.xpToNext = 90;
    r.pet.model.setHunger(81);
    r.pet.model.setFragmentation(12);
    r.pet.model.setHappiness(63);
    const Framebuffer fb = r.page(kStatVitalsPage);
    CHECK(finds(fb, "GEN 3", palColor(Pal::INK_DIM)) && finds(fb, "LVL 7", palColor(Pal::ACCENT)));
    CHECK(beside(fb, "XP", Pal::INK_DIM, "40/90", Pal::INK_DIM));
    CHECK(beside(fb, "FED", Pal::INK, "81", Pal::INK));
    CHECK(beside(fb, "FRAG", Pal::INK, "12", Pal::INK));
    CHECK(beside(fb, "HAPPY", Pal::INK, "63", Pal::INK));
    CHECK(finds(fb, "TIME RUNS ONLY WHILE ON", palColor(Pal::INK_DIM)));
    CHECK(finds(fb, stageName(Stage::Process), palColor(Pal::ACCENT)));
    CHECK(barReads(fb, "A PAGE  HOLD B INDEX"));

    // The bar fills with the XP, and a number in trouble is lit.
    const int y = rowOf(fb, "XP", Pal::INK_DIM);
    r.pet.xp = 80;
    const Framebuffer more = r.page(kStatVitalsPage);
    CHECK(lit(more, 30, y, 118, 5, Pal::ACCENT) > lit(fb, 30, y, 118, 5, Pal::ACCENT));
    r.pet.model.setHunger(4);
    CHECK(beside(r.page(kStatVitalsPage), "FED", Pal::INK, "4", Pal::HOT));

    // FRAG climbs a ramp of its own, cell by cell, where HAPPY is all its zone's one colour.
    r.pet.model.setFragmentation(90);
    r.pet.model.setHappiness(90);
    const Framebuffer high = r.page(kStatVitalsPage);
    const int frag = rowOf(high, "FRAG", Pal::INK), happy = rowOf(high, "HAPPY", Pal::INK);
    CHECK(high.get(74, frag) != high.get(74 + 8 * 11, frag));
    CHECK(high.get(74, happy) == high.get(74 + 8 * 11, happy));
}

// --- Gate: the care pips name where they lead ---
void test_stat_vitals_names_the_care_path() {
    Reading r;
    std::vector<Framebuffer> seen;
    for (int errors = 0; errors <= kCareDying; ++errors) {
        r.pet.model.setCareMistakes(errors);
        const CareBranch b = r.pet.model.careBranch();
        const char* path = b == CareBranch::Dying ? "DYING" : b == CareBranch::Bad ? "BAD" : "GOOD";
        const Pal ink = b == CareBranch::Dying ? Pal::HOT : b == CareBranch::Bad ? Pal::WARN
                                                                                 : Pal::CALM;
        const Framebuffer fb = r.page(kStatVitalsPage);
        CHECK(beside(fb, "ERRORS", Pal::INK, path, ink));
        const int y = rowOf(fb, "ERRORS", Pal::INK);
        for (const Framebuffer& o : seen) CHECK(regionDiffers(fb, o, 70, y - 2, 150, y + 10));
        seen.push_back(fb);
    }
    CHECK(r.pet.model.careBranch() == CareBranch::Dying);
}

// --- Gate: the clock says hatch, evolve or that there is nowhere left to go ---
void test_stat_vitals_counts_to_the_next_form() {
    Reading r;
    r.evoRemainMs = (2 * 3600 + 5 * 60 + 9) * 1000u;
    CHECK(beside(r.page(kStatVitalsPage), "EVOLVE", Pal::INK, "2:05:09", Pal::INK));
    r.hasNextEvo = false;
    CHECK(beside(r.page(kStatVitalsPage), "EVOLVE", Pal::INK, "MAX", Pal::INK));
    Reading egg{"cryptoshell"};
    egg.evoRemainMs = 61000;
    CHECK(beside(egg.page(kStatVitalsPage), "HATCH", Pal::INK, "0:01:01", Pal::INK));
}

// --- Gate: each bond source fills its own bar, and the total is their sum ---
void test_stat_bond_rows_fill_for_themselves() {
    struct Row { BondSource src; const char* name; const char* how; };
    const Row rows[] = {{BondSource::Food, "MEALS", "+1% A MEAL, IF NOT FULL"},
                        {BondSource::Games, "GAMES", "+0.5% AN ARCADE GAME"},
                        {BondSource::Adventure, "FIGHTS", "+0.01% PER XP WON"}};
    const Reading none;
    const Framebuffer bare = none.page(kStatBondPage);
    for (const Row& row : rows) {
        Reading r;
        int& bp = r.pet.upgrades.bondBp[static_cast<int>(row.src)];
        bp = 4205;
        const Framebuffer some = r.page(kStatBondPage);
        CHECK(beside(some, row.name, Pal::INK, "+42.05%", Pal::ACCENT));
        CHECK(finds(some, row.how, palColor(Pal::INK_DIM)));
        CHECK(std::strcmp(r.index(kStatBondPage)[0].value, "+42%") == 0);
        const int y = rowOf(some, row.name, Pal::INK) + 12;
        for (const Row& o : rows) {
            const int oy = rowOf(some, o.name, Pal::INK);
            CHECK(regionDiffers(some, bare, 0, oy, kActiveW, oy + 24) == (&o == &row));
            if (&o != &row) CHECK(onRow(some, "+0.00%", Pal::INK_DIM, oy));
        }
        // Full: the word, and a bar cut into ten cells rather than one slab.
        bp = kBondSourceCapBp;
        const Framebuffer full = r.page(kStatBondPage);
        CHECK(beside(full, row.name, Pal::INK, "MAX", Pal::ACCENT));
        int cuts = 0;
        for (int x = kMargin + 2; x < kActiveW - kMargin - 2; ++x)
            cuts += full.get(x, y + 4) == palColor(Pal::PAPER);
        CHECK(cuts == 9);
    }
    // The total is drawn double height, so it is read off the sum's own ink.
    Reading all;
    for (int& bp : all.pet.upgrades.bondBp) bp = kBondSourceCapBp;
    CHECK(regionDiffers(all.page(kStatBondPage), bare, 100, 24, kActiveW, 46));
    CHECK(std::strcmp(all.index(kStatBondPage)[0].value, "+300%") == 0);
    CHECK(finds(bare, "ON EVERY XP AWARD", palColor(Pal::INK_DIM)));
}

// --- Gate: every creature's lore is shown to its last word, clear of the band ---
void test_stat_species_shows_all_its_lore() {
    int read = 0;
    for (const CreatureDef* c : reg().allCreatures()) {
        if (!c->hint || !c->context) continue;
        Reading r;
        r.pet.creature = c;
        const Framebuffer fb = r.page(kStatSpeciesPage);
        CHECK(finds(fb, lastWord(c->hint).c_str(), palColor(Pal::INK)));
        CHECK(finds(fb, lastWord(c->context).c_str(), palColor(Pal::INK_DIM)));
        CHECK(barReads(fb, "A PAGE  HOLD B INDEX"));
        if (c->line) {
            char tag[24];
            asciiUpperCopy(tag, sizeof(tag), c->line);
            CHECK(finds(fb, tag, palColor(Pal::INK_DIM)));
            CHECK(std::strncmp(r.index(kStatSpeciesPage)[0].value, tag, 13) == 0);
        }
        ++read;
    }
    CHECK(read > 10);
    CreatureDef blank = *reg().creature("paypup");
    blank.hint = blank.context = nullptr;
    Reading r;
    r.pet.creature = &blank;
    CHECK(finds(r.page(kStatSpeciesPage), "- NO DATA -", palColor(Pal::INK_DIM)));
}

// --- Gate: the log reads newest first, each event under its kind's own mark ---
void test_stat_log_reads_newest_first() {
    Reading r;
    const Framebuffer empty = r.page(kStatLogPage);
    CHECK(finds(empty, "- NO EVENTS YET -", palColor(Pal::INK_DIM)));
    CHECK(finds(empty, "FILLS IN AS YOU PLAY.", palColor(Pal::INK_DIM)));
    CHECK(std::strcmp(r.index(kStatLogPage)[0].value, "EMPTY") == 0);

    const LogEventType kinds[] = {LogEventType::ItemGained, LogEventType::ItemUsed,
                                  LogEventType::CareMistake, LogEventType::CombatWon,
                                  LogEventType::CombatLost};
    for (int i = 0; i < 5; ++i) r.log.push(kinds[i], fmt("EVENT %d", i).c_str());
    CHECK(std::strcmp(r.index(kStatLogPage)[0].value, "5") == 0);
    const Framebuffer fb = r.page(kStatLogPage);
    int y[5];
    for (int i = 0; i < 5; ++i) y[i] = rowOf(fb, fmt("EVENT %d", i).c_str(), Pal::INK);
    for (int i = 1; i < 5; ++i) CHECK(y[i] < y[i - 1]);
    const auto sameMark = [&](int a, int b) {
        for (int dy = -2; dy < 10; ++dy)
            for (int x = 0; x < kMargin + 15; ++x)
                if (fb.get(x, y[a] + dy) != fb.get(x, y[b] + dy)) return false;
        return true;
    };
    CHECK(sameMark(0, 1) && sameMark(3, 4));
    CHECK(!sameMark(0, 2) && !sameMark(2, 3) && !sameMark(0, 3));
}

// --- Gate: a flowed page says how much of it is left, and B leaves nothing out ---
void test_stat_flowed_pages_count_their_windows() {
    const Reading r;
    for (const StatPage* p : {&kStatTiersPage, &kStatLoadoutPage}) {
        std::vector<int> tops{0};
        for (int at = p->nextScroll(r.sources(), 0); at != 0 && tops.size() < 20;
             at = p->nextScroll(r.sources(), at))
            tops.push_back(at);
        const int n = static_cast<int>(tops.size());
        CHECK(p != &kStatTiersPage || n > 1);
        for (int i = 0; i < n; ++i)
            CHECK(barReads(r.page(*p, tops[i]), n > 1 ? fmt("B MORE %d/%d  HOLD B INDEX", i + 1, n)
                                                      : "A PAGE  HOLD B INDEX"));
    }
    const Framebuffer none = r.page(kStatBuffsPage);
    CHECK(finds(none, "- NO ACTIVE BUFFS -", palColor(Pal::INK_DIM)));
    CHECK(barReads(none, "A PAGE  HOLD B INDEX"));
}

// --- Gate: the INDEX counts what the pages under it show ---
void test_stat_index_counts_what_the_pages_show() {
    Reading r;
    CHECK(std::strcmp(r.index(kStatBuffsPage)[0].value, "NONE") == 0);
    r.pet.usb.hold = true;
    CHECK(std::strcmp(r.index(kStatBuffsPage)[0].value, "1") == 0);
    r.pet.level = 12;
    CHECK(std::strcmp(r.index(kStatVitalsPage)[0].value, "LVL 12") == 0);

    // A stat's row opens on that stat's heading and counts its own rungs.
    const auto held = [](const StatIndexRow& row) { return std::atoi(row.value); };
    const std::vector<StatIndexRow> before = r.index(kStatTiersPage);
    r.pet.statPoints[1] = 500;
    const std::vector<StatIndexRow> after = r.index(kStatTiersPage);
    CHECK(after.size() == 1 + kLevelStatCount);
    CHECK(held(before[0]) == 0 && held(after[0]) > 0 && held(after[0]) == held(after[2]));
    const std::vector<ProseRow> rows = buildTierRows(r.pet.statPoints);
    int rungs = 0;
    for (int i = 1; i <= kLevelStatCount; ++i) {
        const StatIndexRow& row = after[i];
        CHECK(row.sub && (i == 1 ? row.anchor == 0 : row.anchor > after[i - 1].anchor));
        CHECK(isHeading(rows[row.anchor].kind) &&
              std::strcmp(rows[row.anchor].label, row.label) == 0);
        rungs += std::atoi(std::strchr(row.value, '/') + 1);
        if (i != 2) CHECK(held(row) == 0);
    }
    CHECK(rungs == std::atoi(std::strchr(after[0].value, '/') + 1));

    // MOVES and MODS add up to the page's own count.
    ModPool spares;
    for (const ModDef* m : reg().allMods())
        for (int slot = 1; slot < kModSlots; ++slot)
            if (r.pet.mods.slotOf(m->id) < 0 && !r.pet.mods.equipped(slot)) {
                spares.grant(m->id, 1);
                r.pet.mods.install(slot, m->id, spares);
            }
    const std::vector<StatIndexRow> kit = r.index(kStatLoadoutPage);
    CHECK(kit.size() == 3 && kit[1].anchor == 0 && kit[2].anchor > 0);
    CHECK(held(kit[0]) == held(kit[1]) + held(kit[2]));
    CHECK(held(kit[1]) == r.pet.moves.equippedCount(MoveLoadout::slotsForStage(Stage::Process)));
    CHECK(held(kit[2]) == r.pet.mods.equippedCount() && held(kit[1]) != held(kit[2]));
    CHECK(std::string(kit[2].value) == fmt("%d/%d", r.pet.mods.equippedCount(), kModSlots));
    const Reading egg{"cryptoshell"};
    CHECK(egg.index(kStatLoadoutPage).size() == 1);
    CHECK(finds(egg.page(kStatLoadoutPage), "- NO LOADOUT -", palColor(Pal::INK)));
}
