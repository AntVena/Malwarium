// test_stat.cpp: native gates for STAT paging, the loadout readout and the effect-text budget.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these. A save-vNN gate sits with the
// feature whose field it migrates, not in a migrations pile of its own.
#include <cctype>
#include <cstdio>

#include "test_gates.h"
#include "core/content/items/item_families.h"
#include "core/model/combat_factory.h"
#include "core/ui/widgets.h"

namespace {

bool onStatPage(const Game& g, const char* title) {
    return std::strcmp(g.statReader().page().title(), title) == 0;
}

// A turns STAT's pages until `title` is up, as a player looks for one.
void openStatPage(Game& g, const char* title) {
    for (std::size_t n = StatReader::pages().size(); n > 0 && !onStatPage(g, title); --n)
        g.onButton(press(Button::A));
    CHECK(onStatPage(g, title));
}

}  // namespace

// The stage named under its node keeps clear of the XP bar below it, whichever node it is.
void test_stat_stage_name_stands_clear_of_the_xp_bar() {
    int named = 0;
    for (const char* id : {"cryptoshell", "paypup", "malbear", "goliauth"}) {
        Game g{StartMode::Hatched, id};
        enterSubmenuId(g, SubmenuId::Stat);
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        int x = 0, y = 0;
        if (!finds(fb, stageName(g.petRecord().creature->stage), palColor(Pal::ACCENT), &x, &y))
            continue;
        ++named;
        for (int row = y + kFontH; row < y + kFontH + 4; ++row)
            for (int col = 0; col < 150; ++col) CHECK(fb.get(col, row) == palColor(Pal::PAPER));
    }
    CHECK(named == 4);
}

// STAT is the reader's table of pages in A order, landing on VITALS (+ an XP bar).
// Cycled by A, and C backs out. (Device/account stats live on the Hacker PROFILE slot.)
void test_stat_paging_loadout_xp() {
    Game g{StartMode::Hatched};
    g.model().setHunger(100);                        // full gauge -> 10 lit cells
    enterSubmenuId(g, SubmenuId::Stat);
    Framebuffer p0(kActiveW, kActiveH);
    g.render(p0);                                    // page 0 = VITALS (landing)
    CHECK(litCellsGray(p0, 70, 110, 82) == 10);       // full hunger gauge (fresh pet)

    // the XP bar fills with banked XP: a half-level of XP paints
    // the fill region that an empty (0 XP) fresh pet leaves blank on the landing page.
    Game g3{StartMode::Hatched};
    g3.addCombatXp(g3.petRecord().xpToNextLevel() / 2);
    enterSubmenuId(g3, SubmenuId::Stat);
    Framebuffer p0xp(kActiveW, kActiveH);
    g3.render(p0xp);
    CHECK(regionDiffers(p0, p0xp, 31, 66, 120, 72));  // XP bar fill differs

    // A -> BOND (a distinct page).
    g.onButton(press(Button::A));
    CHECK(onStatPage(g, "BOND"));
    Framebuffer p1(kActiveW, kActiveH);
    g.render(p1);
    CHECK(!fbEqual(p0, p1));

    // A -> TIERS (distinct again), then LOADOUT.
    g.onButton(press(Button::A));
    CHECK(onStatPage(g, "TIERS"));
    Framebuffer p2(kActiveW, kActiveH);
    g.render(p2);
    CHECK(!fbEqual(p1, p2));
    g.onButton(press(Button::A));
    CHECK(onStatPage(g, "LOADOUT"));
    Framebuffer p3(kActiveW, kActiveH);
    g.render(p3);
    CHECK(!fbEqual(p2, p3));
    // ...and the rest of the lap puts VITALS back, whatever the roster grows to.
    openStatPage(g, "VITALS");
    Framebuffer wrap(kActiveW, kActiveH);
    g.render(wrap);
    CHECK(fbEqual(p0, wrap));                          // cycle wraps to VITALS
}

// buildLoadoutRows(): the STAT LOADOUT page's row model. Every UNLOCKED slot yields exactly one
// row carrying BOTH the name AND the effect text: the equipped move, or (when the slot is EMPTY)
// the innate Quick Jab fallback tagged isDefault. There is NO standalone default row (Quick Jab is
// not a dedicated fixture; it surfaces only inside an empty slot). An empty MODS loadout still
// gets its section (a "- NONE -" row); an egg collapses to one "- no loadout -" line.
void test_loadout_rows_model() {
    ContentRegistry r = ContentRegistry::embedded();
    MoveLoadout ml = MoveLoadout::starting();   // owns 3, equips packet_storm (slot 0 only)
    ModSlots mods = ModSlots::starting();         // equips firewall_patch + clock_speed_boost

    auto rows = buildLoadoutRows(r, ml, mods, Stage::Process);

    bool sawMovesHeader = false, sawModsHeader = false;
    for (const auto& row : rows) {
        if (isHeading(row.kind) && std::strcmp(row.label, "MOVES") == 0) sawMovesHeader = true;
        if (isHeading(row.kind) && std::strcmp(row.label, "MODS") == 0) sawModsHeader = true;
    }
    CHECK(sawMovesHeader && sawModsHeader);

    // At Process the pet has 2 slots: slot 0 = packet_storm (equipped), slot 1 = empty →
    // the Quick Jab fallback. So there's a DEFAULT-tagged row, it names Quick Jab and
    // carries its effect, and it appears AFTER the equipped move (in slot order), NOT as a
    // leading fixture. The first non-header row is the equipped move, not the default.
    auto isDefaultRow = [](const ProseRow& r) {
        return std::strcmp(r.tag, "DEFAULT") == 0;
    };
    const ProseRow* firstMove = nullptr;
    const ProseRow* defaultRow = nullptr;
    for (const auto& row : rows) {
        if (isHeading(row.kind)) continue;
        if (!firstMove) firstMove = &row;
        if (isDefaultRow(row) && !defaultRow) defaultRow = &row;
    }
    CHECK(firstMove && !isDefaultRow(*firstMove));        // equipped move leads, not the default
    const MoveDef* def = r.move(ml.defaultMove());
    CHECK(defaultRow && def && std::strcmp(defaultRow->label, def->displayName) == 0);
    CHECK(defaultRow && !defaultRow->body.empty() &&
          std::strcmp(defaultRow->body.c_str(), effectText(*def).c_str()) == 0);

    // Every UNLOCKED slot yields one row: equipped moves by name+effect, empty slots as
    // the default. Exact row count = 2 headers + (one row per unlocked slot) + mod rows.
    auto containsNameAndEffect = [&](const char* name, const EffectText& effect) {
        for (const auto& row : rows)
            if (!isHeading(row.kind) && std::strcmp(row.label, name) == 0 &&
                !row.body.empty() &&
                std::strcmp(row.body.c_str(), effect.c_str()) == 0)
                return true;
        return false;
    };
    const int unlocked = MoveLoadout::slotsForStage(Stage::Process);
    for (int i = 0; i < unlocked; ++i) {
        if (const char* id = ml.equipped(i)) {
            const MoveDef* m = r.move(id);
            CHECK(m && containsNameAndEffect(m->displayName, effectText(*m)));
        }
    }
    int equippedModCount = 0;
    for (int i = 0; i < kModSlots; ++i) {
        if (const char* id = mods.equipped(i)) {
            const ModDef* m = r.mod(id);
            CHECK(m && containsNameAndEffect(m->displayName, effectText(*m)));
            ++equippedModCount;
        }
    }
    CHECK(equippedModCount > 0);   // ModSlots::starting does equip mods (sample)
    CHECK(static_cast<int>(rows.size()) == 2 + unlocked + equippedModCount);

    // No mods equipped -> a single "- NONE -" row (the section still appears).
    ModSlots noMods;   // default-constructed: equipped(i) == nullptr for every slot
    auto rowsNoMods = buildLoadoutRows(r, ml, noMods, Stage::Process);
    bool sawNone = false;
    for (const auto& row : rowsNoMods)
        if (!isHeading(row.kind) && std::strcmp(row.label, "- NONE -") == 0) sawNone = true;
    CHECK(sawNone);

    // An egg collapses the whole page to one line, no headers.
    auto eggRows = eggLoadoutRows();
    CHECK(eggRows.size() == 1 && !isHeading(eggRows[0].kind) && eggRows[0].body.empty());
    CHECK(std::strcmp(eggRows[0].label, "- NO LOADOUT -") == 0);
}

// Descriptions are TEMPLATES over their own row (core/content/effect_text.h): a
// description writes `{mag}` and the value is substituted from the same row, so a
// balance retune can never leave the prose quoting the old number. That only holds
// while every token a row names actually resolves: an unknown or misspelt token is
// passed through braces and all, which is exactly what this asserts against, across
// every item / mod / move in the shipped tables. It also catches the reverse mistake:
// a bare digit typed into prose that a {token} should have supplied is invisible to
// the expander, so the stat line is checked to be carrying the row's magnitudes
// independently of whatever the prose says.
void test_effect_text_templates_resolve() {
    auto clean = [](const EffectText& t) {
        return std::strchr(t.c_str(), '{') == nullptr &&
               std::strchr(t.c_str(), '}') == nullptr;
    };
    forEachItem([&](const ItemDef& d) { CHECK(clean(effectText(d))); });
    for (int i = 0; i < kModsCount; ++i) CHECK(clean(effectText(kMods[i])));
    for (int i = 0; i < kMovesCount; ++i) CHECK(clean(effectText(kMoves[i])));

    // A worked case end to end: Tripwire's two magnitudes land in the right holes
    // (magnitude = the reflected damage, magnitude2 = the Health threshold. The
    // pair a hand-written sentence is most likely to transpose).
    const ModDef* tw = nullptr;
    for (int i = 0; i < kModsCount; ++i)
        if (std::strcmp(kMods[i].id, "tripwire") == 0) tw = &kMods[i];
    CHECK(tw && tw->magnitude == 10 && tw->magnitude2 == 40);
    CHECK(std::strcmp(effectText(*tw).c_str(),
                      "Below 40% Health, reflects 10 damage to any attacker.") == 0);

    // Every structured magnitude a row carries reaches the player through the stat
    // line whether or not the prose mentions it: the Tor-Tilla Chip's description is
    // pure flavour, so its Happiness 10 has to come from here.
    const ItemDef* chip = ContentRegistry::embedded().item("tortilla_chip");
    CHECK(chip && std::strstr(effectText(*chip).c_str(), "10") == nullptr);
    CHECK(chip && std::strcmp(statLine(*chip).c_str(), "HAPPY +10") == 0);

    // Descriptions are drawn with FONT_UI (core/render/font_glyphs.cpp), whose table
    // stops at ASCII 126: a typographic dash or ellipsis renders as a run of
    // blanks AND measures 3 characters wide, throwing off every wrap that sizes
    // itself with textWidth(). So the tables stay ASCII-only.
    auto ascii = [](const char* s) {
        for (const char* p = s; *p; ++p)
            if (static_cast<unsigned char>(*p) > 127) return false;
        return true;
    };
    forEachItem([&](const ItemDef& d) { CHECK(ascii(d.effect)); });
    for (int i = 0; i < kModsCount; ++i) CHECK(ascii(kMods[i].effect));
    for (int i = 0; i < kMovesCount; ++i) CHECK(ascii(kMoves[i].effect));
    // The stat-tier ladder is drawn with the same font on the same page as the loadout
    // it sits beside (STAT's TIERS), so it lives under the same rule even though it is
    // a core/model table rather than a content one.
    for (int i = 0; i < kLevelStatCount; ++i)
        for (int t = 0; t < kStatTierCount; ++t) {
            const StatTierDef& d = statTier(static_cast<LevelStat>(i), t);
            CHECK(ascii(d.name));
            CHECK(ascii(d.effect));
        }

    // {|token|} renders the magnitude unsigned, for prose that carries the sign.
    ItemDef probe = kItemFamilies[0].rows[0];
    probe.effect = "{hunger} then {|hunger|}";
    probe.effects[0] = {ItemEffect::Kind::Hunger, -15};
    probe.effects[1] = {};
    CHECK(std::strcmp(effectText(probe).c_str(), "-15 then 15") == 0);

    // An unknown token survives as literal braces, which is what makes the sweep
    // above a real gate rather than a formality.
    probe.effect = "{nosuchfield}";
    CHECK(std::strcmp(effectText(probe).c_str(), "{nosuchfield}") == 0);
}

// A move's readout is what two moves are compared by, so every magnitude a row sets has to
// change it. Taken off one field at a time, across the whole roster.
void test_every_move_rider_is_in_its_readout() {
    static constexpr int MoveDef::* const kRiders[] = {
        &MoveDef::stackPowerPct,    &MoveDef::stackPowerCap,       &MoveDef::stackDefensePct,
        &MoveDef::stackDefenseCap,  &MoveDef::armorPiercePct,      &MoveDef::lockTurns,
        &MoveDef::dotDamage,        &MoveDef::dotTurns,            &MoveDef::stealPowerPct,
        &MoveDef::stealDefensePct,  &MoveDef::stealSpeedPct,       &MoveDef::stealCurrentHpPct,
        &MoveDef::stealMaxHpPct,    &MoveDef::shieldPool,          &MoveDef::trapArm,
        &MoveDef::trapEvasionPct,   &MoveDef::trapReboundPct,      &MoveDef::trapArmorRot,
        &MoveDef::trapPassiveBonusPct, &MoveDef::replicaSpawnPct,  &MoveDef::speedRefundPct,
        &MoveDef::poolRetaliateDot, &MoveDef::poolRetaliateTurns,  &MoveDef::scrambleTurns,
        &MoveDef::ransomCashPct,
    };
    for (int i = 0; i < kMovesCount; ++i)
        for (int MoveDef::* rider : kRiders) {
            if (kMoves[i].*rider == 0) continue;
            MoveDef without = kMoves[i];
            without.*rider = 0;
            CHECK(std::strcmp(statLine(kMoves[i]).c_str(), statLine(without).c_str()) != 0);
        }
}

// A content row's panel is the readout GRID plus the prose (ui/spec_sheet.h), and the
// two share one band. The grid is reserved first and never cut, so the prose is what
// overruns, and it loses its tail with no ellipsis and no
// warning. This gates the three bands where that can happen, measured through the
// renderers' own wrap + grid packing so it can't drift from what ships:
//   * ITEMS / MODS detail. Grid + prose must fit the band above their footer rows.
//   * an area STOREFRONT: kShopDescLines, much tighter, and only binding on the rows
//     an area actually stocks (a full shop's worst case; a short list gets more).
//   * MOVE detail. The prose must fit what the page leaves under that move's own grid.
//   * every RIG SHOP row's readout, swept across its whole tier ladder, must fit the
//     space under its name in a kRigRowPitch row (rig_upgrade.h's rigSpec).
// STAT's LOADOUT and BUFFS pages are deliberately NOT on this list: they budget no
// lines at all, sizing each row to the prose it holds and scrolling what is left
// over (stat_flowed.cpp), so there is no number for content to outgrow there.
// Prose is also checked against EffectText's own buffer, which caps it before any
// screen is involved.
// It also catches a readout LABEL that outgrew SpecRow's buffer, which truncates
// silently (a 20-char flag losing its last letter is invisible in review).
void test_effect_text_fits_its_screen_budget() {
    constexpr int kMaxW = kActiveW - 2 * 8;   // both margins, every panel screen
    // Both taken from the screens themselves (layout.h's kLineH, items_screen's own
    // band): a literal here is a number that goes stale the moment the font or the
    // panel moves, and a panel budget that reads high is one that passes an item
    // whose description is being cut on the device.
    const int kDetailPanelLines = itemDetailPanelLines();
    auto proseLines = [&](const EffectText& t) {
        return textWrapLines(t.c_str(), kMaxW);
    };
    auto labelsIntact = [](const SpecRows& s) {
        for (int i = 0; i < s.count; ++i) {
            const SpecRow& r = s.rows[i];
            if (std::strlen(r.label) >= sizeof(r.label) - 1) return false;  // truncated
            if (std::strlen(r.value) >= sizeof(r.value) - 1) return false;
            if (textWidth(r.label) + kFontAdvance + textWidth(r.value) > kMaxW)
                return false;                                              // unpackable
        }
        return true;
    };
    auto panelFits = [&](const SpecRows& s, const EffectText& prose) {
        return labelsIntact(s) &&
               gridLines(kMaxW, s.rows, s.count) + proseLines(prose) <= kDetailPanelLines;
    };
    forEachItem([&](const ItemDef& d) { CHECK(panelFits(specRows(d), effectText(d))); });
    // MODS budgets its panel differently: its floor grows with the readout, so the
    // prose gets a FIXED number of lines whatever the grid costs. Held to that number
    // rather than to the ITEMS band, which would pass a mod whose tail is being cut.
    for (int i = 0; i < kModsCount; ++i) {
        CHECK(labelsIntact(specRows(kMods[i])));
        CHECK(proseLines(effectText(kMods[i])) <= modDetailProseLines());
    }
    for (int i = 0; i < kMovesCount; ++i) {
        CHECK(labelsIntact(specRows(kMoves[i])));
        CHECK(proseLines(effectText(kMoves[i])) <= moveDetailProseLines(kMoves[i]));
    }

    // Prose is capped by EffectText's own buffer before any screen sees it, so a row
    // that reaches the cap has already lost its tail: catch that at the source rather
    // than wondering why a sentence stops mid-word on the device.
    forEachItem([&](const ItemDef& d) { CHECK(!effectText(d).atCap()); });
    for (int i = 0; i < kModsCount; ++i) CHECK(!effectText(kMods[i]).atCap());
    for (int i = 0; i < kMovesCount; ++i) CHECK(!effectText(kMoves[i]).atCap());

    // The Rig Shop builds its readout the same way (rigSpec), and its values are the
    // longest anyone builds: a "NOW -> NEXT" pair at a deep tier. Sweep every row
    // across its ladder: no truncation, and the grid has to fit the space a SHOP row
    // leaves under its name (kRigRowPitch minus the name line).
    constexpr int kRigRowGridLines = (kRigRowPitch - (kFontH + 5)) / (kFontH + 3);
    for (int i = 0; i < kRigUpgradeCount; ++i) {
        const RigUpgradeDef& d = kRigUpgrades[i];
        // Bandwidth is deliberately uncapped (kRigLevelUnlimited), so bound the sweep
        // at a level far past any real tier ladder rather than iterating a million.
        const int top = d.maxLevel < 300 ? d.maxLevel : 300;
        for (int lvl = 0; lvl <= top; ++lvl) {
            const SpecRows s = rigSpec(d, lvl);
            CHECK(labelsIntact(s));
            CHECK(gridLines(kMaxW, s.rows, s.count) <= kRigRowGridLines);
        }
    }

    ContentRegistry reg;
    reg.addSource(embeddedContent());
    for (int a = 0; a < kAreaCount; ++a) {
        const AreaDef& ar = area(a);
        for (int i = 0; i < ar.shop.listingCount; ++i) {
            const ItemDef* d = reg.item(ar.shop.listings[i].id);
            CHECK(d && proseLines(effectText(*d)) <= kShopDescLines);
        }
        for (int i = 0; i < ar.modShop.listingCount; ++i) {
            const ModDef* m = reg.mod(ar.modShop.listings[i].id);
            CHECK(m && proseLines(effectText(*m)) <= kShopDescLines);
        }
    }
}

// The STAT LOADOUT page's B-scroll: B is a no-op on the pages that don't flow rows
// (VITALS / AUDIT LOG), it advances the row window on LOADOUT, and wraps back to
// the top once it runs past the end. The fresh starting loadout (2 moves + 2 mods +
// 2 section headers) already outruns one screen, so no extra setup is needed to
// force a scroll.
//
// B is a tap/hold pair on these pages (the hold opens the INDEX), so the advance
// settles on the RELEASE: every press here is a complete tapB.
void test_stat_loadout_b_scroll() {
    Game g{StartMode::Hatched};
    enterSubmenuId(g, SubmenuId::Stat);

    // VITALS: B is a no-op.
    Framebuffer v0(kActiveW, kActiveH); g.render(v0);
    tapB(g);
    Framebuffer v0b(kActiveW, kActiveH); g.render(v0b);
    CHECK(fbEqual(v0, v0b));

    // On to LOADOUT; TIERS flows rows of its own and is walked by its own gate below.
    // Confirm the starting loadout really does overflow the visible window (the
    // precondition this test needs).
    openStatPage(g, "LOADOUT");
    auto rows = buildLoadoutRows(g.content(), g.petRecord().moves, g.petRecord().mods,
                                 g.pet()->stage);
    CHECK(g.statReader().page().nextScroll(g.statSources(), 0) != 0);

    Framebuffer l0(kActiveW, kActiveH); g.render(l0);
    tapB(g);                                     // scroll forward one window
    Framebuffer l1(kActiveW, kActiveH); g.render(l1);
    CHECK(!fbEqual(l0, l1));                     // the row window actually moved

    // Keep pressing to the end of the list: every window is a fresh view, and the
    // one past the last wraps home. How many windows that takes depends on how tall
    // the rows are (each is sized to its own prose), so the walk is bounded by the
    // row count rather than assuming a fixed window.
    bool wrapped = false;
    for (int i = 0; i < static_cast<int>(rows.size()) && !wrapped; ++i) {
        tapB(g);
        Framebuffer ln(kActiveW, kActiveH); g.render(ln);
        wrapped = fbEqual(l0, ln);
    }
    CHECK(wrapped);

    // C -> back to the carousel (resets the reader); B re-enters the submenu (cursor
    // is still parked on STAT's slot); back on LOADOUT confirms the scroll reset
    // (renders identically to the first LOADOUT view, l0).
    tapC(g);
    tapB(g);
    openStatPage(g, "LOADOUT");
    Framebuffer l3(kActiveW, kActiveH); g.render(l3);
    CHECK(fbEqual(l0, l3));

    // BUFFS flows rows too, but with nothing armed it has none to scroll, so B is
    // inert there; AUDIT LOG never scrolls at all.
    openStatPage(g, "BUFFS");
    Framebuffer b0(kActiveW, kActiveH); g.render(b0);
    tapB(g);
    Framebuffer b0b(kActiveW, kActiveH); g.render(b0b);
    CHECK(fbEqual(b0, b0b));

    openStatPage(g, "AUDIT LOG");
    Framebuffer a0(kActiveW, kActiveH); g.render(a0);
    tapB(g);
    Framebuffer a0b(kActiveW, kActiveH); g.render(a0b);
    CHECK(fbEqual(a0, a0b));
}

// buildTierRows(): the TIERS page's row model. The investment ladder, read back as the
// player sees it. One heading per stat carrying that stat's point total, then one row per
// rung. The TAG is the whole page: it is the only channel reporting state (the pages have
// to stay legible in grayscale) and the only thing that answers "how far to the next one",
// so it is what this gate reads rather than the pixels.
void test_tier_rows_report_where_the_pet_stands() {
    // A pet with one stat on each side of every interesting boundary: nothing invested,
    // one point short of the first rung, exactly on it, and past the second.
    const int points[kLevelStatCount] = {0, kStatTier1Points - 1, kStatTier1Points,
                                         kStatTier2Points};
    const auto rows = buildTierRows(points);
    // One heading plus one row per rung, per stat: the page draws whatever the shared
    // table holds, so the count is a statement about the table and not about the page.
    CHECK(static_cast<int>(rows.size()) == kLevelStatCount * (1 + kStatTierCount));

    for (int i = 0; i < kLevelStatCount; ++i) {
        const int base = i * (1 + kStatTierCount);
        const ProseRow& head = rows[base];
        CHECK(isHeading(head.kind));
        CHECK(head.body.empty());                    // a heading explains nothing itself
        char expect[16];
        std::snprintf(expect, sizeof(expect), "%d PTS", points[i]);
        CHECK(std::strcmp(head.tag, expect) == 0);   // the stat's own count rides its heading

        const int reached = statTiersReached(points[i]);
        for (int t = 0; t < kStatTierCount; ++t) {
            const ProseRow& row = rows[base + 1 + t];
            CHECK(!isHeading(row.kind));
            CHECK(!row.body.empty());                // every rung says what it does
            CHECK(std::strcmp(row.label, statTier(static_cast<LevelStat>(i), t).name) == 0);
            if (t < reached) {
                CHECK(std::strcmp(row.tag, "HELD") == 0);
            } else if (t == reached) {
                // The rung being climbed names the distance, and it is the SAME distance
                // the shared progress helper reports: a page that did its own arithmetic
                // here is exactly how a screen starts lying about the engine.
                std::snprintf(expect, sizeof(expect), "%d TO GO",
                              statTierPointsToNext(points[i]));
                CHECK(std::strcmp(row.tag, expect) == 0);
            } else {
                std::snprintf(expect, sizeof(expect), "AT %d", statTierPoints(t));
                CHECK(std::strcmp(row.tag, expect) == 0);
            }
            CHECK(row.tag[0] != '\0');               // no rung is left unlabelled
        }
    }

    // The boundary belongs to the rung, read off the page: one point short reads as
    // climbing, exactly on it reads as held.
    CHECK(std::strcmp(rows[1 * (1 + kStatTierCount) + 1].tag, "1 TO GO") == 0);
    CHECK(std::strcmp(rows[2 * (1 + kStatTierCount) + 1].tag, "HELD") == 0);

    // A null point array is not a crash: the page is drawn from whatever Game hands it,
    // and an empty list draws as an empty page rather than reading off nothing.
    CHECK(buildTierRows(nullptr).empty());
}

// The TIERS page reads the stat the way the FIGHT does: total points, an Epic dish's
// off-level grant included. A page counting only earned points would promise a rung the
// engine had already granted, or withhold one it had, and the off-level points are
// precisely the ones that carry a committed pet to the top of the ladder.
void test_tier_page_counts_off_level_points() {
    Game g{StartMode::Hatched};
    g.addCombatXp(1200);                        // some earned points, spread at random
    const int earned = g.petRecord().statPoints[0];
    const auto before = buildTierRows(nullptr);      // (the null case, again cheaply)
    CHECK(before.empty());

    int points[kLevelStatCount];
    for (int i = 0; i < kLevelStatCount; ++i) points[i] = g.petRecord().totalStatPoint(i);
    CHECK(points[0] == earned + g.petRecord().statBonusPoint(0));
    // What the page would draw for POWER's heading is that total, not the earned half.
    const auto rows = buildTierRows(points);
    char expect[16];
    std::snprintf(expect, sizeof(expect), "%d PTS", points[0]);
    CHECK(std::strcmp(rows[0].tag, expect) == 0);
    // ...and the rung it reports is the one the engine would resolve from the same count.
    Combatant c;
    c.maxHealth = 100;
    applyLevelStatPoints(c, points);
    const bool pageSaysHeld = std::strcmp(rows[2].tag, "HELD") == 0;   // POWER's T2 row
    CHECK(pageSaysHeld == (c.piercePct > 0));
}

// The flowed pages TILE their rows: each B press opens the window just past the one
// drawn, the walk moves forward every step, and it wraps home once the last row has
// been shown. A stalled or backward step is a row that can never be read or one that
// shows twice. Checked on a Daemon holding a full kit, the longest list the page can
// be handed.
void test_stat_prose_windows_tile_the_list() {
    Game g{StartMode::Hatched, "wire_heir"};
    g.fillLoadout();
    const auto rows = buildLoadoutRows(g.content(), g.petRecord().moves, g.petRecord().mods,
                                       g.pet()->stage);
    const int total = static_cast<int>(rows.size());
    const StatPage* loadout = StatReader::findPage("LOADOUT");
    CHECK(loadout != nullptr);
    if (!loadout) return;
    const StatSources src = g.statSources();
    int top = loadout->nextScroll(src, 0);
    CHECK(top != 0);             // it really does need scrolling

    int windows = 1;
    for (int prev = 0; top != 0 && windows <= total; ++windows) {
        CHECK(top > prev);       // a window that does not move would never reach the end
        CHECK(top < total);
        prev = top;
        top = loadout->nextScroll(src, top);
    }
    CHECK(top == 0);             // the walk wrapped home
    CHECK(windows > 1);
}

// Release gate 1 (grayscale readability) on every screen that lacked a dedicated
// grayscale test. Each must read with colour stripped: ink text + structure.
void test_remaining_screens_grayscale() {
    Framebuffer fb(kActiveW, kActiveH);
    const int W = kActiveW, H = kActiveH;

    // MAINT list.
    { Game g{StartMode::Hatched}; g.model().setFragmentation(40);
      enterSubmenuId(g, SubmenuId::Maint); g.render(fb);
      CHECK(hasDarkInk(fb, 0, 0, W, H)); }

    // MAINT action detail.
    { Game g{StartMode::Hatched}; g.model().setFragmentation(40);
      enterSubmenuId(g, SubmenuId::Maint); g.onButton(press(Button::B));
      CHECK(g.nav() == Game::Nav::Detail);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, W, H)); }

    // MAINT process (running) then outcome (resolved): both render via Process.
    { Game g{StartMode::Hatched}; g.model().setFragmentation(40);
      enterSubmenuId(g, SubmenuId::Maint); g.onButton(press(Button::B));
      g.onButton(press(Button::B));                 // start the non-interruptible run
      CHECK(g.nav() == Game::Nav::Process);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, W, H));   // progress bar + label
      uint32_t t = 0;
      for (int i = 0; i < kProcessBeats + 1; ++i) g.tick(t += kHeartbeatMs);
      CHECK(g.nav() == Game::Nav::Process);            // resolved, awaiting dismiss
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, W, H)); }   // outcome text

    // Item detail.
    { Game g{StartMode::Hatched}; enterSubmenuId(g, SubmenuId::Items);
      g.onButton(press(Button::B)); CHECK(g.nav() == Game::Nav::Detail);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, W, H)); }

    // Feeding modal (Use the first food item).
    { Game g{StartMode::Hatched}; enterSubmenuId(g, SubmenuId::Items);
      g.onButton(press(Button::B)); g.onButton(press(Button::B));   // detail -> Use
      CHECK(g.nav() == Game::Nav::ModalFeeding);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, W, H)); }

    // Lockout modal.
    { Game g{StartMode::Hatched}; g.model().setHunger(0); g.tick(1);
      CHECK(g.petRecord().armed.lockoutActive);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, W, H)); }

    // STAT's AUDIT LOG.
    { Game g{StartMode::Hatched}; enterSubmenuId(g, SubmenuId::Stat);
      openStatPage(g, "AUDIT LOG");
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, W, H)); }

    // TRAIN list shell (a submenu with a deferred ·soon· action).
    { Game g{StartMode::Hatched}; enterLoadoutTab(g, 1);
      g.render(fb); CHECK(hasDarkInk(fb, 0, 0, W, H)); }
}

// Event-driven repaint: no free-running loop. Between
// heartbeats a static screen issues no redraw; a heartbeat repaints (idle
// animation); a state change (button) repaints exactly once, then quiesces.
void test_event_driven_repaint() {
    Game g{StartMode::Hatched};
    g.tick(0);                              // consume the initial dirty paint
    CHECK(!g.tick(10));                     // static, mid-heartbeat -> no repaint
    CHECK(!g.tick(20));
    CHECK(g.tick(kHeartbeatMs));            // heartbeat boundary -> animation repaint
    g.onButton(press(Button::A));           // state change (summon cursor)
    CHECK(g.tick(kHeartbeatMs + 10));      // exactly one repaint for the change...
    CHECK(!g.tick(kHeartbeatMs + 20));     // ...then it quiesces
}

// Release gate 2 (legible before the x1.75 upscale) + the creature gates,
// sampled at the logical sprite resolution: each pet's frame 0 must read as a
// clear silhouette (a solid object, neither empty nor a full block) with distinct
// grayscale value steps (shading, not one flat blob).
void test_sprite_grayscale_legibility() {
    ContentRegistry r = ContentRegistry::embedded();
    // The full Ransomware chain (Boot->Process->Script->Daemon) + Pingcub: each
    // sprite; incl. the single-frame Malbear / Daemon-branch frames: must
    // pass the shading/silhouette law.
    const char* ids[] = {"cryptoshell", "paypup", "malbear", "bruinforce",
                         "berserkernel", "pingcub"};
    for (const char* id : ids) {
        const CreatureDef* c = r.creature(id);
        CHECK(c != nullptr);
        const SpriteData* s = c ? r.creatureSprite(*c) : nullptr;
        CHECK(s != nullptr);
        if (!s) continue;
        int opaque = 0;
        bool band[5] = {false, false, false, false, false};   // 5 luminance steps
        for (int y = 0; y < s->h; ++y)
            for (int x = 0; x < s->frameW; ++x) {
                if (spriteAlphaAt(*s, x, y) < 128) continue;   // frame 0
                ++opaque;
                int b = static_cast<int>(luminance(spriteColorAt(*s, x, y)) * 5);
                if (b > 4) b = 4;
                if (b < 0) b = 0;
                band[b] = true;
            }
        const int cells = s->frameW * s->h;
        CHECK(opaque > cells / 10 && opaque < cells * 95 / 100);   // clear silhouette
        int bands = 0;
        for (bool v : band) if (v) ++bands;
        CHECK(bands >= 3);                                          // distinct value steps
    }
}

// ===========================================================================
// Carousel submenus (CFG · ARCH · MODS · TRAIN · EXPL)
// ===========================================================================

// A permanent upgrade has to be READABLE, or a player has no way to know a pet carries
// one: nothing else reports them. No home-screen icon (they never lapse and ask nothing
// of the operator), no shop row, no timer. The BUFFS page is the whole surface, and it
// has to hold ALL of them, since a well-fed pet can be carrying every grant at once.
//
// They also have to READ as permanent, which is what the PERMANENT heading is for: a
// standing grant listed among the things counting down is a standing grant the player
// will expect to lose. The heading is emitted by the first row under it and never over
// an empty section, so this gate reads the rows THROUGH it rather than by index.
void test_buffs_page_lists_the_permanent_upgrades() {
    ContentRegistry r = ContentRegistry::embedded();
    // Nothing armed, and nothing granted: the page is empty.
    Pet pet;
    CHECK(buildBuffRows(r, pet, {}).empty());

    // The DISH that grants an effect, resolved off the item table rather than named by a
    // literal here: renaming a dish must not need a test edit to go with it.
    auto dishFor = [&](ItemEffect::Kind k) -> const ItemDef* {
        for (const ItemDef* it : r.allItems())
            for (const ItemEffect& e : it->effects)
                if (e.kind == k) return it;
        return nullptr;
    };

    // The buffs (not the headings) of a page, in order: what the reader actually sees
    // listed, with the section signage taken back out.
    auto entries = [](const std::vector<ProseRow>& rows) {
        std::vector<const ProseRow*> out;
        for (const ProseRow& row : rows)
            if (!isHeading(row.kind)) out.push_back(&row);
        return out;
    };
    auto hasHeading = [](const std::vector<ProseRow>& rows, const char* label) {
        for (const ProseRow& row : rows)
            if (isHeading(row.kind) && std::strcmp(row.label, label) == 0) return true;
        return false;
    };

    PetUpgrades& u = pet.upgrades;
    u.bandwidthRegenMin = 1;
    const std::vector<ProseRow> one = buildBuffRows(r, pet, {});
    CHECK(entries(one).size() == 1);
    // The standing grant is filed under PERMANENT, and nothing is armed, so the page
    // carries no ARMED heading over an empty section.
    CHECK(hasHeading(one, "PERMANENT"));
    CHECK(!hasHeading(one, "ARMED"));
    const ItemDef* bw = dishFor(ItemEffect::Kind::BandwidthRegenBonusMin);
    CHECK(bw && std::strcmp(entries(one)[0]->label, bw->displayName) == 0);
    CHECK(!entries(one)[0]->suffix[0]);   // it never lapses, so it carries no countdown

    // A Restore Point is listed while it is armed, and only then.
    for (const RestorePoint at : {RestorePoint::Armed, RestorePoint::Spent}) {
        Pet saved = pet;
        saved.grants.restorePoint = at;
        CHECK(hasHeading(buildBuffRows(r, saved, {}), "ARMED") == (at == RestorePoint::Armed));
    }

    // Everything at once: the regen shave, one row per off-level stat point, the XP rate.
    for (int& b : u.statBonus) b = 1;
    u.xpRatePct = 25;
    const std::vector<ProseRow> all = buildBuffRows(r, pet, {});
    CHECK(entries(all).size() == static_cast<size_t>(2 + kLevelStatCount));
    for (const ProseRow& row : all) CHECK(!row.suffix[0]);
    // Each stat point is named by its own dish, in stat order.
    const ItemEffect::Kind kStatKinds[kLevelStatCount] = {
        ItemEffect::Kind::StatPointPower, ItemEffect::Kind::StatPointDefense,
        ItemEffect::Kind::StatPointSpeed, ItemEffect::Kind::StatPointHealth};
    for (int i = 0; i < kLevelStatCount; ++i) {
        const ItemDef* d = dishFor(kStatKinds[i]);
        CHECK(d && std::strcmp(entries(all)[1 + i]->label, d->displayName) == 0);
    }
    const ItemDef* xp = dishFor(ItemEffect::Kind::XpRateBonusPct);
    CHECK(xp && std::strcmp(entries(all)[1 + kLevelStatCount]->label,
                            xp->displayName) == 0);
}

// Everything a pet can have armed is on the page, once each, named by the item that arms it. The
// two that run out say how long is left, and each zone's gear is read off that zone alone.
void test_buffs_page_lists_everything_armed() {
    const ContentRegistry r = ContentRegistry::embedded();
    using Kind = ItemEffect::Kind;
    const auto rowOf = [](const std::vector<ProseRow>& rows, const char* label) {
        const ProseRow* found = nullptr;
        for (const ProseRow& row : rows)
            if (std::strcmp(row.label, label) == 0) {
                CHECK(!found);
                found = &row;
            }
        return found;
    };
    Pet pet;
    pet.armed.trojanDivert = true;
    BuffReadings now;
    now.backupRemainMs = 90 * 1000;
    now.patchRemainMs = 61 * 60 * 1000;
    const std::vector<ProseRow> timed = buildBuffRows(r, pet, now);
    CHECK(timed.size() == 4 && isHeading(timed[0].kind) && !rowOf(timed, "PERMANENT"));
    const ProseRow* backup = rowOf(timed, r.item("backup_drive")->displayName);
    const ProseRow* patch = rowOf(timed, "FRESH PATCH");
    const ProseRow* usb = rowOf(timed, r.item("ambig_usb")->displayName);
    CHECK(backup && std::strcmp(backup->suffix, "1:30 LEFT") == 0);
    CHECK(patch && std::strcmp(patch->suffix, "61:00 LEFT") == 0);
    CHECK(usb && !usb->suffix[0] && usb->body.buf[0]);

    for (const ItemDef* d : r.allItems())
        for (const ItemEffect& e : d->effects) {
            if (e.kind != Kind::ArmDepthMultiplier && e.kind != Kind::SetStartDepth) continue;
            Pet dressed;
            BuffReadings worn;
            if (e.kind == Kind::SetStartDepth) dressed.armed.gear[e.zone].startDepth = e.magnitude;
            else worn.arming[e.zone].depthMultiplier = e.magnitude;
            const std::vector<ProseRow> rows = buildBuffRows(r, dressed, worn);
            CHECK(rows.size() == 2);
            // Two items may arm the same thing, so what has to match is the effect.
            bool same = false;
            for (const ItemDef* named : r.allItems())
                if (std::strcmp(named->displayName, rows[1].label) == 0)
                    for (const ItemEffect& n : named->effects)
                        same |= n.kind == e.kind && n.zone == e.zone && n.magnitude == e.magnitude;
            CHECK(same);
        }
}

// STAT's landing page and its SPECIES page each open with a header that packs a
// creature's NAME against fixed chrome on the right: GEN + stage on one, the line tag
// on the other. Both halves are content: a twelve-letter creature beside METAMORPHIC
// LINE fills the line exactly, and one letter more prints through it.
//
// Both rows now lay the right-hand chrome out first and give the name what is left, so
// a name that outgrows its column scrolls instead of overprinting. That is the safety
// net; this is the budget. A name held to the room its own worst chrome leaves is one a
// player reads at a glance instead of waiting out a marquee for.
//
// Measured through the same arithmetic the two rows use, so it cannot drift from them:
//   * SPECIES is a drawLabelValue pair at kMargin. Name + tag <= kActiveW - 3*kMargin.
//   * STAT lays out stage, then GEN beside it with a 6px gap, and the name takes the
//     rest between the margins.
void test_creature_name_headers_pack() {
    const ContentRegistry reg = ContentRegistry::embedded();
    constexpr int kPairRoom = kActiveW - 3 * kMargin;

    for (const CreatureDef* c : reg.allCreatures()) {
        // SPECIES: the widest tag any line can put beside this name is its own.
        char tag[24];
        std::snprintf(tag, sizeof(tag), "%s", c->line ? c->line : "");
        for (char* p = tag; *p; ++p)
            *p = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
        CHECK(textWidth(c->displayName) + textWidth(tag) <= kPairRoom);

        // STAT: name against GEN alone, since the stage moved down to the indicator.
        // GEN runs to two digits before a player is likely to see a third.
        const int genX = kActiveW - kMargin - textWidth("GEN 99");
        CHECK(textWidth(c->displayName) <= genX - 2 * kMargin);

        // The stage word the indicator now carries, under the leftmost node: the
        // widest of the four starting from the furthest-left x.
        for (int s = 0; s <= static_cast<int>(Stage::Daemon); ++s)
            CHECK(kMargin + textWidth(stageName(static_cast<Stage>(s))) <=
                  kActiveW - kMargin);
    }
}

// STAT's INDEX: the jump list held-B opens over the six pages. It is the answer to the
// reader's one real cost (a levelled, kitted pet is a lap of six pages and several
// windows of each to look at any one thing), so what it has to prove is that a jump
// LANDS: on the page a row names, and on the SECTION of it the row is anchored to.
//
// The landing itself stays free: entering STAT opens VITALS with no menu in front of it,
// which is what makes hunger and frag a two-press check, and the index is what the rarer
// long jump costs instead.
void test_stat_index_jumps_to_a_page_and_a_section() {
    Game g{StartMode::Hatched};
    g.addCombatXp(400000);              // far enough up the ladder for held rungs
    enterSubmenuId(g, SubmenuId::Stat);

    const StatReader& reader = g.statReader();
    // The front door: VITALS, unscrolled, no index.
    CHECK(onStatPage(g, "VITALS"));
    CHECK(reader.screen() == StatScreen::Page);

    // A tap of B is the window advance, not the index: the two share the key and only
    // the dwell tells them apart.
    uint32_t t = 0;
    g.tick(t);
    g.onButton(press(Button::B));
    g.tick(t += kStatIndexHoldMs / 2);
    g.onButton(lift(Button::B));
    CHECK(reader.screen() == StatScreen::Page);

    // Held past the dwell, it opens the index: with the cursor already on what was
    // being read, so backing straight out is a no-op rather than a jump.
    g.onButton(press(Button::B));
    g.tick(t += kStatIndexHoldMs + kHeartbeatMs);
    CHECK(reader.screen() == StatScreen::Index);
    g.onButton(lift(Button::B));
    auto rows = reader.indexRows(g.statSources());
    const StatPage* vitals = StatReader::findPage("VITALS");
    CHECK(rows[reader.indexRow()].page == vitals);   // parked on VITALS
    tapC(g);                                          // C leaves the index, not STAT
    CHECK(reader.screen() == StatScreen::Page);
    CHECK(onStatPage(g, "VITALS"));
    CHECK(g.nav() == Game::Nav::Submenu);

    // The roster: every page is reachable, and the two flowed ones carry a sub-row per
    // section. One per combat stat, and the loadout's two halves.
    int subs = 0;
    for (const StatIndexRow& r : rows) {
        CHECK(r.page != nullptr);
        if (r.sub) ++subs;
    }
    for (const StatPage* p : StatReader::pages()) {
        bool listed = false;
        for (const StatIndexRow& r : rows) listed = listed || (r.page == p && !r.sub);
        CHECK(listed);
    }
    CHECK(subs == kLevelStatCount + 2);

    // Open the LAST stat's section off the index: the page it names, anchored at that
    // stat's own heading, since walking there costs several windows.
    const StatPage* tiers = StatReader::findPage("TIERS");
    int target = -1;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
        if (rows[i].sub && rows[i].page == tiers) target = i;
    CHECK(target >= 0);
    const int anchor = rows[target].anchor;

    g.onButton(press(Button::B));
    g.tick(t += kStatIndexHoldMs + kHeartbeatMs);
    g.onButton(lift(Button::B));
    CHECK(reader.screen() == StatScreen::Index);
    while (reader.indexRow() != target) g.onButton(press(Button::A));
    tapB(g);
    CHECK(reader.screen() == StatScreen::Page);
    CHECK(onStatPage(g, "TIERS"));
    CHECK(reader.scroll() == anchor);

    // And the anchor is a HEADING, so the window opens on the section rather than
    // partway into it. Rebuilt from the pet's own points, which is what the page does.
    int points[kLevelStatCount];
    for (int i = 0; i < kLevelStatCount; ++i) points[i] = g.petRecord().totalStatPoint(i);
    const auto tierRows = buildTierRows(points);
    CHECK(anchor < static_cast<int>(tierRows.size()));
    CHECK(isHeading(tierRows[anchor].kind));

    // Re-entering STAT still lands on the front door, not on the page last read.
    tapC(g);
    CHECK(g.nav() == Game::Nav::Cursor);
    g.onButton(press(Button::B));
    CHECK(onStatPage(g, "VITALS"));
    CHECK(reader.scroll() == 0);
    CHECK(reader.screen() == StatScreen::Page);
}

// A flowed page is read a SECTION at a time. The window rule (prose_page.cpp) says a
// heading ends the window before it once that window is at least half full, which is
// what makes each press of the scroll key land on the next group, and what keeps a
// heading from being stranded at the foot of a screen with its own rows on the next one.
// The half-full clause is the other half of it: a section longer than one window leaves
// a tail behind, and breaking after a one-row tail would spend a whole screen on it.
void test_prose_windows_break_on_sections() {
    const int points[kLevelStatCount] = {kStatTier2Points, kStatTier2Points,
                                         kStatTier2Points, kStatTier2Points};
    const auto rows = buildTierRows(points);
    const int total = static_cast<int>(rows.size());

    constexpr int kTop = 26;   // TIERS' row top; the section rule is the flow's at any top
    int windows = 0;
    for (int top = 0; top < total; ++windows) {
        const int shown = proseRowsFitting(rows, top, kTop);
        CHECK(shown >= 1);                          // the fit never stalls
        // No window ENDS on a heading: a fence with nothing behind it is not a fence.
        CHECK(!isHeading(rows[top + shown - 1].kind) || shown == 1);
        top += shown;
    }
    // Every stat's heading opens a window of its own: the sections here are the whole
    // reason a reader presses the key, and there are four of them.
    CHECK(windows >= kLevelStatCount);
    CHECK(proseWindowCount(rows, kTop) == windows);
    CHECK(proseWindowIndex(rows, 0, kTop) == 0);
}

// STAT's two COLLECTION pages are the device's first per-PET progress readout: what this
// creature has eaten and what it has learned, against everything it could. The 'Pedia has
// always been able to say what the DEVICE has met; neither of these numbers was on the
// device at all, and neither is the same claim.
//
// What has to hold is that the palate is the PET's. A dish counts when it is fed, not
// when it is bought; a second helping is not a second dish; and a new egg starts the
// plate empty however much its predecessor got through.
void test_palate_is_per_pet_and_counts_meals() {
    Game g{StartMode::Hatched};
    const ItemDef* dish = nullptr;
    for (const ItemDef* d : g.content().allItems())
        if (d && itemCategory(*d) == ItemDef::Category::Food) { dish = d; break; }
    CHECK(dish != nullptr);
    if (!dish) return;

    // Holding is not tasting: the bag fills the operator's collection and leaves the
    // pet's plate alone.
    g.inventory().add(dish->id, 2);
    g.tick(1000);
    CHECK(g.operatorRecord().shelves.itemCollected(dish->id));
    CHECK(!g.petRecord().hasEaten(dish->id));
    CHECK(g.petRecord().foodsEaten.empty());

    // Feeding it is what counts it, and counts it once however many helpings follow.
    useItem(g, dish->id);
    CHECK(g.petRecord().hasEaten(dish->id));
    CHECK(g.petRecord().foodsEaten.size() == 1);
    useItem(g, dish->id);
    CHECK(g.petRecord().foodsEaten.size() == 1);

    // The grid reads the same set: exactly one cell is lit, and the sections' totals add
    // up to the whole shelf rather than to whatever this pet has met.
    auto rows = buildFoodRows(g.content(), {dish});
    int lit = 0, total = 0, cells = 0;
    for (const FoodRow& r : rows) {
        if (r.section) { total += r.total; continue; }
        cells += r.count;
        for (int c = 0; c < r.count; ++c)
            if (r.eaten[c]) ++lit;
    }
    CHECK(lit == 1);
    CHECK(cells == total);
    CHECK(total > 1);

    // A new pet is a new plate. The DEVICE's collection is untouched by it: that is the
    // difference between the two sets, and the reason both are worth keeping.
    g.resetToHatch();
    CHECK(g.petRecord().foodsEaten.empty());
    CHECK(!g.petRecord().hasEaten(dish->id));
    CHECK(g.operatorRecord().shelves.itemCollected(dish->id));
}

// The favourite dish: rolled per pet from the Rare-or-better foods, secret until the pet
// is fed it, and then a standing +kFavouriteFoodStatBonus on every combat stat, the
// Comfort Food row, a bracket on the FOODS grid and a PERMANENT row on BUFFS.
void test_favourite_food_is_found_by_feeding_it() {
    Game g{StartMode::Hatched};
    CHECK(g.petRecord().foundFavouriteFood() == nullptr);

    // A meal of anything rolls a favourite, and it is always an eligible dish: checked
    // over many pets so a roll that strays outside the pool has room to show up.
    const ItemDef* snack = nullptr;
    for (const ItemDef* d : g.content().allItems())
        if (d && d->type == ItemDef::Type::Food && !favouriteFoodEligible(*d)) { snack = d; break; }
    CHECK(snack != nullptr);
    if (!snack) return;
    for (uint32_t i = 0; i < 20; ++i) {
        Game h{StartMode::Hatched};
        h.seedRng(i * 7919u + 1u);
        h.inventory().add(snack->id, 1);
        useItem(h, snack->id);
        const ItemDef* fav = h.petRecord().upgrades.favouriteFood;
        CHECK(fav != nullptr && favouriteFoodEligible(*fav));
        CHECK(h.petRecord().foundFavouriteFood() == nullptr);   // eating a snack finds nothing
    }

    // Feed the favourite: the first eligible dish the ITEMS flow will actually serve.
    int before[kLevelStatCount];
    for (int i = 0; i < kLevelStatCount; ++i) before[i] = g.petRecord().totalStatPoint(i);
    const ItemDef* fav = nullptr;
    for (const ItemDef* d : g.content().allItems()) {
        if (!d || !favouriteFoodEligible(*d)) continue;
        g.livePet().upgrades.favouriteFood = g.content().item(d->id);
        g.inventory().add(d->id, 1);
        useItem(g, d->id);
        if (g.petRecord().hasEaten(d->id)) { fav = d; break; }
    }
    CHECK(fav != nullptr);
    if (!fav) return;
    CHECK(g.petRecord().foundFavouriteFood() == fav);
    CHECK(g.hasAchievement(ach::kFavouriteFood));
    for (int i = 0; i < kLevelStatCount; ++i)
        CHECK(g.petRecord().totalStatPoint(i) == before[i] + kFavouriteFoodStatBonus);
    // Not an Epic-dish grant: the once-per-life gates still read the dishes alone.
    for (int i = 0; i < kLevelStatCount; ++i) CHECK(g.petRecord().upgrades.statBonus[i] == 0);

    int marked = 0;
    for (const FoodRow& r : buildFoodRows(g.content(), {fav}, g.petRecord().foundFavouriteFood()))
        for (int c = 0; c < r.count; ++c)
            if (r.favourite[c]) { ++marked; CHECK(r.cells[c] == fav); }
    CHECK(marked == 1);
    bool listed = false;
    for (const ProseRow& b : buildBuffRows(g.content(), g.petRecord(), {}))
        if (!isHeading(b.kind) && std::strcmp(b.label, "FAVOURITE DISH") == 0) listed = true;
    CHECK(listed);

    // A new egg is a new pet with its own secret.
    g.resetToHatch();
    CHECK(g.petRecord().foundFavouriteFood() == nullptr);
    for (int i = 0; i < kLevelStatCount; ++i) CHECK(g.petRecord().statBonusPoint(i) == 0);
}

// The rack keeps what a pet has eaten and which dish it loves: through the freeze, the
// thaw and the save blob between them.
void test_rack_keeps_the_palate_and_the_favourite() {
    // Close the feeding modal and clear any held achievement banner, so the ARCH walk
    // below starts from the home screen, where its presses land.
    auto settle = [](Game& g) {
        for (int i = 0; i < 20; ++i) {
            if (g.nav() == Game::Nav::ModalFeeding) g.onButton(press(Button::B));
            else if (g.achBannerHeld()) g.dismissAchievementBanner();
            else if (g.nav() == Game::Nav::Submenu || g.nav() == Game::Nav::Detail) tapC(g);
            else break;
        }
        CHECK(!g.achBannerHeld() &&
              (g.nav() == Game::Nav::Idle || g.nav() == Game::Nav::Cursor));
    };
    MemSaveStore store;
    const ItemDef* dish = nullptr;
    const ItemDef* fav = nullptr;
    {
        Game g(StartMode::Hatched, "paypup", &store);
        for (const ItemDef* d : g.content().allItems())
            if (d && d->type == ItemDef::Type::Food && !favouriteFoodEligible(*d)) { dish = d; break; }
        for (const ItemDef* d : g.content().allItems())
            if (d && favouriteFoodEligible(*d)) { fav = d; break; }
        CHECK(dish && fav);
        if (!dish || !fav) return;
        g.livePet().upgrades.favouriteFood = g.content().item(fav->id);
        g.inventory().add(dish->id, 1);
        useItem(g, dish->id);
        CHECK(g.petRecord().hasEaten(dish->id));
        settle(g);

        enterArchNewEgg(g);                          // Paypup to the rack, a new egg
        pickFirstEggLine(g);
        CHECK(g.operatorRecord().arch.rack.size() == 1);
        CHECK(g.petRecord().foodsEaten.empty());   // the egg behind it has a clean plate
        g.tick(kSaveAutosaveMs + kHeartbeatMs);
    }
    if (!dish || !fav) return;
    {
        Game g(StartMode::Hatched, "paypup", &store);  // reboot over the same store
        CHECK(g.operatorRecord().arch.rack.size() == 1);
        settle(g);
        enterArchStoredPet(g, "paypup");
        archConfirmAction(g);                        // Deploy
        CHECK(g.pet() && std::strcmp(g.pet()->id, "paypup") == 0);
        CHECK(g.petRecord().hasEaten(dish->id));
        CHECK(g.petRecord().foodsEaten.size() == 1);
        CHECK(g.petRecord().upgrades.favouriteFood == fav);
        CHECK(!g.petRecord().upgrades.favouriteFound);
    }
}

// The MOVES page's row model: every move this pet could ever learn, its own line first
// and the common pool after, and NOTHING it could not. A page that listed another line's
// moves would be inviting the player to chase something the equip gate will never let
// them hold (moveAllowedForLine).
// Every shipped move draws a glyph. A line move without art of its own draws its line's
// glyph, so a loadout picks its line's moves out at a glance, and a generic one draws
// its family's, which matches the mechanic the row carries.
void test_every_move_has_an_icon() {
    const ContentRegistry reg = ContentRegistry::embedded();
    int families[5] = {};
    for (const MoveDef* m : reg.allMoves()) {
        const SpriteData* icon = moveIcon(reg, m->id);
        CHECK(icon != nullptr);
        char own[48];
        std::snprintf(own, sizeof(own), "ICON_MOVE_%s", m->id);
        for (char* c = own; *c; ++c) *c = static_cast<char>(std::toupper(*c));
        if (reg.sprite(own)) continue;
        if (m->line) {
            char line[32];
            std::snprintf(line, sizeof(line), "ICON_LINE_%s", m->line);
            for (char* c = line; *c; ++c) *c = static_cast<char>(std::toupper(*c));
            CHECK(icon == reg.sprite(line));
            continue;
        }
        ++families[static_cast<int>(moveFamily(*m))];
        if (m->lockTurns > 0) CHECK(moveFamily(*m) == MoveFamily::Stun);
        if (m->lockTurns == 0 && m->dotDamage > 0) CHECK(moveFamily(*m) == MoveFamily::Dot);
    }
    for (int n : families) CHECK(n > 0);   // no family glyph ships without a move under it
}

void test_move_dex_lists_only_what_this_pet_could_learn() {
    Game g{StartMode::Hatched};
    const char* line = g.pet()->line;
    CHECK(line != nullptr);
    const auto rows = buildMoveDexRows(g.content(), g.petRecord().moves, line,
                                       g.pet()->stage);

    int sections = 0, listed = 0, known = 0;
    for (const ProseRow& r : rows) {
        if (isHeading(r.kind)) { ++sections; continue; }
        ++listed;
        if (r.tag[0]) ++known;
        // Every row names a move this pet is allowed to hold.
        const MoveDef* m = nullptr;
        for (const MoveDef* c : g.content().allMoves())
            if (c && std::strcmp(c->displayName, r.label) == 0) m = c;
        CHECK(m && moveAllowedForLine(*m, line));
    }
    CHECK(sections == 2);                 // the pet's line, and the common pool
    CHECK(listed < g.content().allMoves().size());   // another line's rows are absent
    // A freshly hatched pet owns its whole line (MoveLoadout::startingForLine) plus its
    // innate move, and none of the pool it has not gone and won yet.
    CHECK(known > 0 && known < listed);
}
