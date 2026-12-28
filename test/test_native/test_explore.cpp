// test_explore.cpp (native gates for EXPL): the nested ladder, walking, encounters and boss rounds.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these. A save-vNN gate sits with the
// feature whose field it migrates, not in a migrations pile of its own.
#include "test_gates.h"

#include "core/ui/expl_layout.h"

#include "core/model/weighted_pick.h"
#include "core/model/boss_roster.h"
#include "core/model/combat_enemy.h"
#include "core/model/combat_factory.h"
#include "core/model/combat_rewards.h"
#include "core/model/enemy_scaling.h"
#include "core/model/level_curves.h"
#include "core/model/move_pools.h"
#include "core/model/wild_roster.h"

// battle fatigue is a per-fight FRAGMENTATION tax (no separate meter).
//   (1) hands-off auto-explore PAUSES once frag hits the danger gate, and resumes once
//       a defrag drops it back below (the mode stays armed throughout);
//   (2) resolved wild non-boss fights accrue Fragmentation (the pet degrades from
//       fighting), so endless farming forces a defrag.
// Each half of the guard does its own job: the trigger tier makes the tax rarer, the amount
// tier lowers its ceiling and never its floor, and a full Heat Sink cut takes all of it.
void test_battle_fatigue_guard() {
    const auto tax = [](const FatigueGuard& guard, int* most) {
        int hits = 0;
        uint32_t rng = 1;
        *most = 0;
        for (int i = 0; i < 4000; ++i) {
            const int frag = battleFatigueFrag(guard, rng);
            CHECK(frag == 0 || frag >= kBattleFatigueFragMin);
            hits += frag > 0;
            *most = std::max(*most, frag);
        }
        return hits;
    };
    int most = 0;
    const int bare = tax({}, &most);
    CHECK(bare > 0 && most == kBattleFatigueFragMax);
    CHECK(tax({kFragTriggerMaxTier, 0, 0}, &most) < bare && most == kBattleFatigueFragMax);
    CHECK(tax({0, 1, 0}, &most) > 0 && most == kBattleFatigueFragMax - 1);
    CHECK(tax({0, 99, 0}, &most) > 0 && most == kBattleFatigueFragMin);
    CHECK(tax({0, 0, 150}, &most) == 0);
    // Each tier rolls its own advertised chance, inside a couple of points.
    for (int tier = 0; tier <= kFragTriggerMaxTier; ++tier) {
        const int want = tier ? kFragTriggerReducedPct[tier - 1] : kBattleFatigueChancePct;
        CHECK(std::abs(tax({tier, 0, 0}, &most) * 100 / 4000 - want) <= 3);
    }
}

void test_battle_fatigue() {
    // (1) The auto-explore pause gate.
    {
        Game g{StartMode::Hatched};
        enterWalk(g);                                    // arm explore, resting at idle
        g.model().setFragmentation(kBattleFatigueAutoPauseFrag);  // too fragmented
        const int steps0 = g.exploreWalk().steps;
        uint32_t t = 0;
        for (int i = 0; i < 300; ++i) g.tick(t += kHeartbeatMs);
        CHECK(g.exploreWalk().steps == steps0);               // paused: no auto-steps fired
        CHECK(g.exploreWalk().active);                        // ...but the mode stays armed
        CHECK(std::strcmp(g.exploreWalk().flavor, "TOO FRAGMENTED - DEFRAG") == 0);
        g.model().setFragmentation(0);                   // a defrag clears the fatigue
        for (int i = 0; i < 300 && g.exploreWalk().steps == steps0; ++i)
            g.tick(t += kHeartbeatMs);
        CHECK(g.exploreWalk().steps > steps0);                // stepping resumes
    }
    // (2) Wild fights fatigue the pet: with the Bandwidth shield EXHAUSTED,
    //     frag climbs over several wild wins. (A stocked pool would absorb the
    //     tax instead: that's covered by test_bandwidth_farming_resource (6).) Keep the
    //     pool pinned at 0 each iteration so the slow regen can't sneak a charge back in.
    {
        Game g{StartMode::Hatched};
        const int frag0 = g.model().fragmentation();
        walkToEncounter(g);
        g.setBandwidth(0);
        int wilds = 0, guard = 0;
        uint32_t t = 0;
        while (wilds < 4 && guard++ < 400) {
            g.setBandwidth(0);                          // no shield → fatigue applies
            switch (g.nav()) {
                case Game::Nav::Combat: {
                    for (int i = 0; i < 400 &&
                         g.combat().outcome() == Combat::Outcome::Ongoing; ++i)
                        g.tick(t += kHeartbeatMs);
                    if (g.combat().outcome() == Combat::Outcome::Win) ++wilds;
                    for (int i = 0; i < 40 && g.nav() == Game::Nav::Combat; ++i)
                        g.tick(t += kHeartbeatMs);       // auto-dismiss the result hold
                    break;
                }
                case Game::Nav::Wifi: g.onButton(press(Button::B)); break;
                case Game::Nav::Shop: tapC(g); break;
                case Game::Nav::ModShop: tapC(g); break;
                case Game::Nav::Idle:
                    if (g.exploreWalk().active) pingExplore(g);   // fire the next event
                    else guard = 400;                        // explore ended (a loss) → stop
                    break;
                default: tapC(g); break;  // dismiss in-place events
            }
        }
        CHECK(wilds >= 3);                               // actually fought several wilds
        CHECK(g.model().fragmentation() > frag0);        // battle fatigue accrued frag
    }
}

// hands-free auto-step: the mode steps ITSELF on a timer from the idle
// habitat. No button mashing. Ticking ~kWalkAutoStepBeats heartbeats fires a
// guaranteed event hands-free (here the deterministic first roll leaves Idle).
void test_explore_autosteps_hands_free() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.exploreWalk().active);
    uint32_t t = 0;
    // Tick hands-free until the first guaranteed event fires (leaves Idle).
    for (int i = 0; i < 2000 && g.nav() == Game::Nav::Idle; ++i)
        g.tick(t += kHeartbeatMs);
    CHECK(g.nav() != Game::Nav::Idle);                  // reached an event, zero presses
    CHECK(g.exploreWalk().steps >= 1);
}

// every step is a guaranteed event: pinging from the idle habitat NEVER
// leaves you resting on a "quiet" beat. Each ping resolves a real event (an
// in-place one keeps you at Idle, a full-screen one moves nav). Over many pings the
// step counter climbs one-for-one and at least one full-screen event is reached.
void test_explore_every_step_is_an_event() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    int before = g.exploreWalk().steps;
    bool sawScreenEvent = false;
    uint32_t t = 0;
    for (int i = 0; i < 60; ++i) {
        if (g.nav() == Game::Nav::Idle) {
            pingExplore(g);
            CHECK(g.exploreWalk().steps == before + 1);      // the ping DID step
            before = g.exploreWalk().steps;
            if (g.nav() != Game::Nav::Idle) sawScreenEvent = true;
        } else {
            // Dismiss whatever full-screen event we landed on, back to Idle.
            switch (g.nav()) {
                case Game::Nav::Wifi:      g.onButton(press(Button::B)); break;
                case Game::Nav::Shop:      tapC(g); break;
                case Game::Nav::ModShop:      tapC(g); break;
                case Game::Nav::Combat:
                    for (int j = 0; j < 400 &&
                            g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
                        g.tick(t += kHeartbeatMs);
                    g.onButton(press(Button::B));
                    break;
                default: g.onButton(press(Button::B)); break;
            }
        }
    }
    CHECK(sawScreenEvent);                               // wild dominates the table
}

// A wild encounter auto-starts the shared combat core with LIVE stakes:
// this replaces debugStartCombat as the real entry point. A raised pet beats the
// sector[0] malbeast; on dismiss it returns to the IDLE habitat with explore-mode
// STILL running (never the EXPL list or the carousel), advances the win-streak, and
// logs a COMBAT_WON with wild-win rewards.
void test_encounter_fight_live_combat_win() {
    Game g{StartMode::Hatched};
    walkToEncounter(g);                                 // lands IN the auto-started fight
    const int bits0 = g.operatorRecord().bits;
    const int xp0 = g.petRecord().xp;   // measure THIS fight's delta: the walk here may
                                    // pass through an awakened-guardian combat
    const int streak0 = g.exploreWalk().streak;
    CHECK(g.nav() == Game::Nav::Combat);
    CHECK(g.combat().stakes() == Combat::Stakes::Live);
    uint32_t t = 0;
    for (int i = 0; i < 400 && g.combat().outcome() == Combat::Outcome::Ongoing; ++i)
        g.tick(t += kHeartbeatMs);
    CHECK(g.combat().outcome() == Combat::Outcome::Win);
    g.onButton(press(Button::B));                        // dismiss
    // A won WILD fight parks on the post-encounter status readout first
    // before the habitat: any button dismisses it too.
    CHECK(g.nav() == Game::Nav::PostEncounter);
    g.onButton(press(Button::B));                        // dismiss the readout
    CHECK(g.nav() == Game::Nav::Idle);                    // back to the habitat,
    CHECK(g.exploreWalk().active);                             // mode keeps running
    CHECK(g.exploreWalk().streak == streak0 + 1);              // a win advances the streak
    // payout scales with the opponent: the sector-0 malbeast is a 1-pip
    // (Process-tier, R=2) wild, so a win pays randInt(2, 4). No mods
    // equipped → no bonus.
    const int gained = g.operatorRecord().bits - bits0;
    CHECK(gained >= 2 && gained <= 4);
    CHECK(g.petRecord().xp - xp0 == kWildWinXpReward);       // this fight = the flat wild-win XP
    CHECK(g.log().size() >= 1 && g.log().at(0).type == LogEventType::CombatWon);
}

// Hands-off end-to-end: a wild fight auto-starts, auto-resolves, then
// auto-DISMISSES after the result hold (with ZERO button presses), so explore-mode
// keeps stepping on its own. A raised pet wins, so the streak advances and the mode
// stays armed. (Without the auto-dismiss the fight would park on the result beat
// forever, stalling the background loop.)
void test_explore_auto_continues_after_fight() {
    Game g{StartMode::Hatched};
    walkToEncounter(g);                                 // lands IN the auto-started fight
    CHECK(g.nav() == Game::Nav::Combat);
    const int streak0 = g.exploreWalk().streak;
    // Tick hands-free: resolve -> hold -> auto-dismiss back to the idle habitat.
    uint32_t t = 0;
    bool returned = false;
    for (int i = 0; i < 2000 && !returned; ++i) {
        g.tick(t += kHeartbeatMs);
        if (g.nav() == Game::Nav::Idle) returned = true;
    }
    CHECK(returned);                                     // auto-dismissed, no presses
    CHECK(g.exploreWalk().active);                            // mode still running
    CHECK(g.exploreWalk().streak == streak0 + 1);             // the win advanced the streak
}

// ---------------------------------------------------------------------------
// Post-encounter status readout: a brief BANDWIDTH/FRAG delta
// overlay after an EXPLORE wild fight resolves, so the player knows whether to
// keep exploring or go defrag. Resolve-and-stop-at-the-overlay helper (mirrors
// winAutoExploreFight, but doesn't assume Win: a Lose also reaches it).
// ---------------------------------------------------------------------------
static void resolveWildFightToPostEncounter(Game& g, uint32_t& t) {
    for (int i = 0; i < 400 && g.combat().outcome() == Combat::Outcome::Ongoing; ++i)
        g.tick(t += kHeartbeatMs);
    // Bounded only so a stuck fight fails as a test rather than hanging: the loop
    // exits the moment the nav leaves Combat. The hold is the reveal hold PLUS the
    // beaten rival's dissolve, which the auto-dismiss waits out (FightScreen::beat).
    for (int i = 0; i < 200 && g.nav() == Game::Nav::Combat; ++i)
        g.tick(t += kHeartbeatMs);
}

// A WON farm fight (a re-armed CLEARED sub-area) with Bandwidth still in the pool
// hits the shield: the overlay reports the exact 1-charge spend AND
// SHIELDED (never a frag rise alongside it. The two are mutually exclusive).
void test_post_encounter_reports_bandwidth_shield() {
    Game g{StartMode::Hatched};
    walkToEncounter(g);
    const int S = g.exploreWalk().sector, U = g.exploreWalk().sub;
    g.liveOperator().world.subCleared[S][U] = true;            // a re-farm ground now
    CHECK(g.bandwidth() == kBandwidthMax);       // fresh pool
    const int frag0 = g.model().fragmentation();
    uint32_t t = 0;
    resolveWildFightToPostEncounter(g, t);
    CHECK(g.combat().outcome() == Combat::Outcome::Win);
    CHECK(g.nav() == Game::Nav::PostEncounter);  // parked on the readout, not idle yet
    // Bandwidth line: exactly 1 charge spent this encounter.
    CHECK(g.fight().result.bwBefore == kBandwidthMax);
    CHECK(g.fight().result.bwAfter == kBandwidthMax - 1);
    CHECK(g.bandwidth() == kBandwidthMax - 1);
    // Frag line: SHIELDED, and indeed no rise happened.
    CHECK(g.fight().result.shielded);
    CHECK(g.fight().result.fragAfter == g.fight().result.fragBefore);
    CHECK(g.model().fragmentation() == frag0);
    // The rendered overlay reads (grayscale-safe, per the release gate).
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
    // Any button dismisses early, straight back to the habitat (explore-mode live).
    tapC(g);
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(g.exploreWalk().active);
}

// With Bandwidth drained to 0, a farm win is UNSHIELDED: the fatigue tax
// can land (it's a chance roll, so this samples several fights). When it lands the
// overlay reports the exact +n rise; the shield flag stays off throughout, and
// bandwidth (already 0) never reads as spent again ("nothing to spend" case).
void test_post_encounter_reports_frag_rise_when_unshielded() {
    Game g{StartMode::Hatched};
    walkToEncounter(g);
    const int S = g.exploreWalk().sector, U = g.exploreWalk().sub;
    g.liveOperator().world.subCleared[S][U] = true;
    g.setBandwidth(0);                      // nothing left to spend -> no shield
    bool sawRise = false;
    uint32_t t = 0;
    for (int fights = 0; fights < 20 && !sawRise; ++fights) {
        resolveWildFightToPostEncounter(g, t);
        CHECK(g.nav() == Game::Nav::PostEncounter);
        CHECK(!g.fight().result.shielded);        // bandwidth stayed 0 -> never shielded
        CHECK(g.fight().result.bwBefore == 0);
        CHECK(g.fight().result.bwAfter == 0);      // "nothing to spend", not a fresh -1
        const int before = g.fight().result.fragBefore, after = g.fight().result.fragAfter;
        CHECK(after >= before);                   // never SHIELDED and rose at once
        if (after > before) sawRise = true;
        g.onButton(press(Button::B));             // dismiss -> back to the habitat
        if (!g.exploreWalk().active) break;             // a loss ended this run
        pingExplore(g);
        if (g.nav() != Game::Nav::Combat) break;   // landed on a non-combat event; stop
    }
    CHECK(sawRise);                                // the tax landed at least once
}

// Sim-Battle (TRAIN's safe-stakes practice fight) never touches Bandwidth or the
// explore stakes, so it must never route to Nav::PostEncounter on dismiss:
// confirms the overlay is explore-Wild-only, not "any resolved fight".
void test_post_encounter_never_for_sim_battle() {
    Game g{StartMode::Hatched, "paypup"};
    enterSimBattle(g);
    CHECK(g.nav() == Game::Nav::Combat);
    CHECK(g.combat().stakes() == Combat::Stakes::Safe);
    uint32_t t = 0;
    for (int i = 0; i < 400 && g.combat().outcome() == Combat::Outcome::Ongoing; ++i)
        g.tick(t += kHeartbeatMs);
    g.onButton(press(Button::B));                 // dismiss
    CHECK(g.nav() != Game::Nav::PostEncounter);    // straight to the TRAIN loadout
    CHECK(g.nav() == Game::Nav::Submenu);
}

// The post-encounter readout names the stat a level-up gained (surface the
// stat delta). Asserted directly on the render function. A non-null level line paints
// its own band (y~100), a null one leaves it blank, so it's checked without grinding a
// fight to an organic level-up. The frag state is None so nothing else occupies that band.
void test_post_encounter_level_line_renders() {
    Framebuffer withLine(kActiveW, kActiveH), noLine(kActiveW, kActiveH);
    PostEncounterView pv;
    pv.bwBefore = kBandwidthMax;
    pv.bwAfter = kBandwidthMax - 1;
    pv.bwMax = kBandwidthMax;
    drawPostEncounter(noLine, pv);
    pv.levelLine = "LVL 3  POWER +1";
    drawPostEncounter(withLine, pv);
    // The two frames are identical except for the level band (y~100): the line paints
    // there only when present, and nothing above it changes. (regionDiffers is theme-
    // agnostic: hasDarkInk can't be used since PAPER itself is a dark fill.)
    CHECK(regionDiffers(withLine, noLine, 0, 96, kActiveW, 112));  // the line renders
    CHECK(!regionDiffers(withLine, noLine, 0, 0, kActiveW, 90));   // ...only there
}

// ---------------------------------------------------------------------------
// Sector clearing: linear complete-to-advance gating + boss/gauntlet
// ---------------------------------------------------------------------------

// The linear gate: sector 0 is always open; sector N>0 opens
// only once sector N-1 is cleared; a null flags array = only sector 0. Rank plays
// no part (reward-only).
void test_expl_sector_linear_gating() {
    CHECK(ladderAreaOpen(0, nullptr));            // sector 0 always open
    CHECK(!ladderAreaOpen(1, nullptr));           // null flags -> nothing else open
    bool none[kExplSectors] = {false, false};
    CHECK(ladderAreaOpen(0, none));
    CHECK(!ladderAreaOpen(1, none));              // sector 0 not cleared -> 1 locked
    bool one[kExplSectors] = {true, false, false};
    CHECK(ladderAreaOpen(0, one));
    CHECK(ladderAreaOpen(1, one));                // sector 0 cleared -> 1 open
    CHECK(!ladderAreaOpen(2, one));               // sector 1 NOT cleared -> 2 locked
    CHECK(!ladderAreaOpen(-1, one));
    bool two[kExplSectors] = {true, true, false};
    CHECK(ladderAreaOpen(2, two));               // sectors 0+1 cleared -> 2 opens
    CHECK(!ladderAreaOpen(kExplSectors, two));   // no area past the last -> closed
    // Sub-area names are table-indexed and non-empty for every sector.
    for (int s = 0; s < kExplSectors; ++s)
        for (int i = 0; i < kExplSubAreas; ++i)
            CHECK(explSubAreaName(s, i)[0] != '\0');
    CHECK(explSubAreaName(0, kExplSubAreas)[0] == '\0');   // out of range -> ""
    // Content spot-checks, addressed by area ID rather than ladder index: what an area
    // IS must survive being moved, so a reorder should never land here. The one genuinely
    // positional fact (its tier) is asserted against the position, not a literal.
    auto rung = [](const char* id) {
        for (int i = 0; i < kExplSectors; ++i)
            if (std::strcmp(area(i).id, id) == 0) return i;
        return -1;
    };
    const int sea = rung("net_sea_crossing");     // sailed, between the bayou and the moors
    CHECK(sea >= 0);
    CHECK(std::strcmp(explSectorName(sea), "NET-SEA CROSSING") == 0);
    CHECK(explSectorTier(sea) == sea + 1);
    CHECK(std::strcmp(sectorTitle(sea), "BUNDLE BREAKER") == 0);
    CHECK(std::strcmp(explSubAreaName(sea, 0), "UNINSTALL UNDERTOW") == 0);
    CHECK(std::strcmp(explSubAreaName(sea, kExplSubAreas - 1), "SANDBOX BEACH") == 0);
    CHECK(std::strcmp(area(sea).shop.name, "FLOATING POINT") == 0);
    CHECK(std::strcmp(area(sea).modShop.name, "THE HARDENED SHELL") == 0);
    const int moors = rung("napstorrent_moors");  // Napster/P2P, marshy journey → the castle
    CHECK(moors >= 0);
    CHECK(std::strcmp(explSectorName(moors), "NAPSTORRENT MOORS") == 0);
    CHECK(explSectorTier(moors) == moors + 1);
    CHECK(std::strcmp(sectorTitle(moors), "MOOR MARAUDER") == 0);
    CHECK(std::strcmp(explSubAreaName(moors, 0), "SEEDER SHALLOWS") == 0);
    CHECK(std::strcmp(explSubAreaName(moors, kExplSubAreas - 1), "CASTLE CAUSEWAY") == 0);
    CHECK(std::strcmp(area(moors).shop.name, "MOOR-TO-MOOR") == 0);
    const int keep = rung("castle_rapidscare");   // where the Moors' Castle Causeway arrives
    CHECK(keep >= 0);
    CHECK(std::strcmp(explSectorName(keep), "CASTLE RAPIDSCARE") == 0);
    CHECK(explSectorTier(keep) == keep + 1);
    CHECK(std::strcmp(sectorTitle(keep), "KING OF THE KEEP") == 0);
    CHECK(std::strcmp(explSubAreaName(keep, 0), "404 DRAWBRIDGE") == 0);
    CHECK(std::strcmp(explSubAreaName(keep, kExplSubAreas - 1), "COMMENT CATACOMBS") == 0);
    CHECK(std::strcmp(area(keep).shop.name, "SPAM & SCRAM") == 0);
    CHECK(std::strcmp(area(keep).modShop.name, "THE GHOST IN THE MACHINE") == 0);
    // The causeway walks up to the keep, so the fiction needs those two ADJACENT: the
    // one ordering constraint on the ladder, and the thing a future insert must not break.
    CHECK(keep == moors + 1);
}

// Every EXPL name and storefront banner is drawn through drawTextMarquee (widgets.h),
// so one that outgrows the column beside its right-aligned tag SCROLLS rather than
// drawing over it. That is what lets the world keep names like UNINSTALL UNDERTOW at
// FONT_UI's 8px advance instead of renaming the ladder to fit a font.
//
// What still has to hold is that the overflow stays scrollable. A line more than twice
// its column takes a cycle longer than anyone will watch it for, and a name that long
// is a naming problem the marquee would only be hiding. Budgets are measured through
// the renderers' own metrics so they can't drift from what ships.
// A hint band is the one line on a screen that CANNOT yield: it is drawn centred in a
// full-width strip, nothing scrolls it, and a band wider than the canvas loses whichever
// control sits at the ends. Silently, and only in the state that draws that band. So
// every band's copy is measured here rather than discovered on the panel.
void test_hint_bands_fit_the_canvas() {
    static const char* const kBands[] = {
        "B CONTINUE", "A NEXT B USE C CANCEL", "A+C CMD B STAT C RUN A SKIP",
        "A ZONE  B OPEN  C BACK", "A NEXT  B OPEN  C BACK",
        "HOLD B FILTER  C TYPES", "A SWITCH  B DO",
        "A NEXT", "B SET  C BACK", "B BUY   C LEAVE", "B APPLIES",
    };
    for (const char* b : kBands) CHECK(textWidth(b) <= kActiveW);
}

void test_expl_names_stay_scrollable() {
    // Every EXPL row is a TITLE line. Name at kExplTextX, then the "?n" move-to-learn lead
    // and the state tag right-aligned against the 8px margin with a margin's gap each.
    // Over a DETAIL line running the full width from the same x. Each name is budgeted
    // against the widest tag ITS OWN row pairs with, plus the widest lead ANY row can
    // draw (the lead rides every unlocked row, so no row gets to skip it), then allowed
    // twice that before it counts as unscrollable.
    const int titleX = kExplTextX, margin = kMargin;
    const int leadW = textWidth(kExplLearnLeadMax) + margin;
    const int subNameW  = kActiveW - margin - (textWidth("EXPLORING") + margin) - leadW - titleX;
    const int areaNameW = kActiveW - margin - (textWidth("LOCKED") + margin) - leadW - titleX;
    const int bossNameW = kActiveW - margin - (textWidth("> BOSS") + margin) - leadW - titleX;
    const int detailW   = kActiveW - margin - titleX;
    // The breadcrumb header inside an area: "EXPL", the cursor triangle, then the area
    // name at a fixed offset past both.
    const int crumbX = margin + textWidth("EXPL") + 16;
    for (int s = 0; s < kExplSectors; ++s) {
        CHECK(textWidth(explSectorName(s)) <= 2 * areaNameW);         // top-level zone row
        CHECK(textWidth(explSectorName(s)) <= 2 * (kActiveW - margin - crumbX));
        CHECK(textWidth(area(s).areaBossName) <= 2 * bossNameW);      // the area-gauntlet row
        // The Title a cleared area grants rides that same row's DETAIL line, as do the
        // sub-boss names on a boss-ready sub-area row.
        CHECK(textWidth("TITLE: ") + textWidth(sectorTitle(s)) <= 2 * detailW);
        for (int i = 0; i < kExplSubAreas; ++i) {
            CHECK(textWidth(explSubAreaName(s, i)) <= 2 * subNameW);
            // The BANNER is what the row advertises; the ROUND names are what the fight
            // announces once it starts. Both are boss names a player reads, so both are
            // budgeted here: an escort authored wider than its banner would otherwise
            // ship unchecked.
            const SubBossDef& b = area(s).subBosses[i];
            CHECK(textWidth("BOSS: ") + textWidth(b.name) <= 2 * detailW);
            if (i == 0)   // ...and the area boss, which the gauntlet's last round announces
                CHECK(textWidth("BOSS: ") + textWidth(area(s).areaBossName) <= 2 * detailW);
            for (int r = 0; r < b.roundCount(); ++r)
                CHECK(textWidth("BOSS: ") + textWidth(b.round(r).name) <= 2 * detailW);
        }
        // Storefront headers: drawn at the left margin, with the Bits wallet right-
        // aligned opposite. Budget the wallet at a 6-figure purse plus its unit.
        const int storeNameW = kActiveW - 2 * margin - textWidth("999999 B");
        CHECK(textWidth(area(s).shop.name) <= 2 * storeNameW);
        CHECK(textWidth(area(s).modShop.name) <= 2 * storeNameW);
    }
}

// THE LEVEL IS THE LIST (explRowInLevel): STORY's own level draws one row per AREA and
// none of the sub-areas, an opened area draws that area's block and nothing else, and
// ENDLESS draws its two zones. That is what keeps any drawn list a handful of rows
// however long the ladder grows, instead of a window over the whole thing.
//
// And the ARENA row is in NO level: the bracket is a category, one press off the
// picker, so its row address exists only to hold its unlock state (explRowState).
void test_expl_level_scoped_rows() {
    int top = 0;
    for (int r = 0; r < explRowCount(); ++r) {
        if (!explRowInLevel(r, ExplCat::Story, -1)) continue;
        ++top;
        CHECK(explRowZone(r) < 0 && explRowSub(r) < 0);   // area headers only
    }
    CHECK(top == kExplSectors);
    for (int a = 0; a < kExplSectors; ++a) {
        int inside = 0;
        for (int r = 0; r < explRowCount(); ++r) {
            if (!explRowInLevel(r, ExplCat::Story, a)) continue;
            ++inside;
            // Its own block only, not a neighbour's rows, and no special row.
            CHECK(explRowZone(r) < 0 && explRowArea(r) == a);
        }
        CHECK(inside == 1 + kExplSubAreas);                 // boss row + its sub-areas
    }
    int endless = 0;
    for (int r = 0; r < explRowCount(); ++r) {
        if (!explRowInLevel(r, ExplCat::Endless, -1)) continue;
        ++endless;
        CHECK(explRowZone(r) == kDeepWebZone || explRowZone(r) == kDarkWebZone);
    }
    CHECK(endless == kExplLeadRows);
    // The picker draws categories, not zones.
    for (int r = 0; r < explRowCount(); ++r) CHECK(!explRowInLevel(r, ExplCat::None, -1));
}

// Combat::begin's carry-health (the gauntlet no-heal contract): a round that
// carries a wounded Health in starts there, not at full; a fresh round (-1) starts
// full; the carry is clamped to [1, maxHealth].
void test_combat_carry_health() {
    ContentRegistry r = ContentRegistry::embedded();
    Combatant p = mkCombatant(r, "P", 60, 10, {"quick_jab"});
    Combatant e = mkCombatant(r, "E", 40, 8, {"quick_jab"});
    Combat c;
    c.begin(p, e, {Combat::Stakes::Live, 111, Combat::Opener::BySpeed, /*carry=*/-1});
    CHECK(c.player().health == 60);               // fresh round: full
    c.begin(p, e, {Combat::Stakes::Live, 111, Combat::Opener::BySpeed, /*carry=*/25});
    CHECK(c.player().health == 25);               // carried wounded Health
    c.begin(p, e, {Combat::Stakes::Live, 111, Combat::Opener::BySpeed, /*carry=*/999});
    CHECK(c.player().health == 60);               // clamped to max
    c.begin(p, e, {Combat::Stakes::Live, 111, Combat::Opener::BySpeed, /*carry=*/0});
    CHECK(c.player().health == 1);                // never a dead start
}

// The Bits payout bounds: a NORMAL opponent pays [R, R²];
// a BOSS sums R such rolls -> [R², R³]. Sampled over many rolls, every draw stays
// in range and the extremes are reachable.
void test_bits_reward_bounds() {
    uint32_t rng = 0xC0FFEEu;
    for (int R = 1; R <= 4; ++R) {
        int nLo = 0, nHi = 0;
        for (int i = 0; i < 4000; ++i) {
            const int n = normalBitsReward(R, rng);
            CHECK(n >= R && n <= R * R);           // normal draw: [R, R²]
            if (n == R) ++nLo;
            if (n == R * R) ++nHi;
            // Boss sums R normal draws -> [R², R³] (Process 4..8, Script 9..27,
            // Daemon 16..64). The exact extremes need all R draws to agree, which
            // is astronomically rare for R≥3, so only the range is asserted here.
            const int b = bossBitsReward(R, rng);
            CHECK(b >= R * R && b <= R * R * R);
        }
        CHECK(nLo > 0 && nHi > 0);                 // both normal extremes reachable
    }
}

// Grind wild WINS on the currently-armed frontier sub-area until its boss unlocks,
// then trigger the boss MANUALLY from EXPL and beat it so the sub-area is CLEARED
// (Re)arms the frontier first, so calling it in order clears sub-areas
// 0..4 one by one. Assumes a pet strong enough to win reliably (a leveled Daemon).
static void clearSubArea(Game& g, int area, int sub) {
    uint32_t t = 0;
    // This helper drives the sub-boss (startSubAreaBoss) and the area boss (the
    // caller's own loop) by hand, one fight at a time: auto-progress defaulting ON
    // would otherwise auto-launch each boss itself the instant a streak/clear crosses
    // its threshold, out from under the manual trigger this helper is mid-sequencing.
    setAutoProgress(g, false);
    g.startExplore(area, sub);                  // (re)arm THIS sub-area (cleared subs
                                                   // are now selectable → "first row" is
                                                   // ambiguous; arm the target directly)
    CHECK(g.exploreWalk().sector == area && g.exploreWalk().sub == sub);
    // Grind to the boss unlock. The boss never rolls as an event (manual trigger), so
    // the loop reaches it only via a 10-win streak; a stray loss re-arms defensively.
    for (int i = 0; i < 60000 && !g.operatorRecord().world.subBossReady(area, sub); ++i) {
        switch (g.nav()) {
            case Game::Nav::Idle:
                if (g.exploreWalk().active) pingExplore(g); else g.startExplore(area, sub);
                break;
            case Game::Nav::Wifi: g.onButton(press(Button::B)); break;
            case Game::Nav::Shop: tapC(g); break;
            case Game::Nav::ModShop: tapC(g); break;
            case Game::Nav::Combat:
                for (int j = 0; j < 800 &&
                        g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
                    g.tick(t += kHeartbeatMs);
                g.onButton(press(Button::B));
                break;
            default: g.onButton(press(Button::B)); break;
        }
    }
    // 10-win streak unlocked its boss
    CHECK(g.operatorRecord().world.subBossReady(area, sub));
    // Trigger THIS sub's boss directly: cleared subs are re-farmable (selectable),
    // so the EXPL "first-selectable" row isn't uniquely the boss-ready frontier.
    // The UI FIGHT-BOSS path is covered by test_expl_nested_list_nav.
    g.startSubAreaBoss(area, sub);                // "> FIGHT BOSS" on the frontier row
    CHECK(g.nav() == Game::Nav::Combat);
    for (int i = 0; i < 40000 && !g.operatorRecord().world.subAreaCleared(area, sub); ++i) {
        if (g.nav() != Game::Nav::Combat) break;
        for (int j = 0; j < 800 &&
                g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
            g.tick(t += kHeartbeatMs);
        g.onButton(press(Button::B));              // advance the round / dismiss
    }
    // its boss beaten → sub-area cleared
    CHECK(g.operatorRecord().world.subAreaCleared(area, sub));
}

// Fight the boss of `area`'s sub-area `sub` to its verdict and dismiss it.
static void fightSubBoss(Game& g, int area, int sub) {
    static uint32_t t = 0;
    g.startSubAreaBoss(area, sub);
    CHECK(g.nav() == Game::Nav::Combat);
    for (int i = 0; i < 800 && g.combat().outcome() == Combat::Outcome::Ongoing; ++i)
        g.tick(t += kHeartbeatMs);
    g.onButton(press(Button::B));
}

// A boss's clear is on the medium the moment its verdict is dismissed, not a debounce later.
void test_a_boss_clear_is_written_at_once() {
    MemSaveStore store;
    Game g{StartMode::Hatched, "bruinforce", &store};
    g.addCombatXp(600000);
    setAutoProgress(g, false);
    fightSubBoss(g, 0, 0);
    CHECK(g.operatorRecord().world.subAreaCleared(0, 0));
    const Game rebooted(StartMode::Hatched, "paypup", &store);
    CHECK(rebooted.operatorRecord().world.subAreaCleared(0, 0));
}

// A Backup Drive that fires in a boss fight is spent, as it is in any other.
void test_a_boss_fight_spends_the_backup_drive() {
    Game g{StartMode::Hatched, "paypup"};
    g.inventory().add("backup_drive", 1);
    useItem(g, "backup_drive");
    CHECK(g.backupShieldArmed());
    // Bosses band toward the pet's level, so which one knocks it down is not this test's
    // business: up the areas until one does.
    using Use = Combatant::BackupUse;
    for (int a = 0; a < kAreaCount && g.combat().player().backupUse == Use::None; ++a) {
        CHECK(g.backupShieldArmed());
        fightSubBoss(g, a, kSubAreasPerArea - 1);
    }
    CHECK(g.combat().player().backupUse != Use::None);
    CHECK(!g.backupShieldArmed());
}

// An enemy with nothing new to teach leaves the drop to the pet's own line: the one move of
// it the pet is missing, and never another line's.
void test_a_win_fills_a_gap_in_the_pets_own_line() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);
    setAutoProgress(g, false);
    const char* line = g.pet()->line;
    const char* gap = nullptr;
    MoveLoadout& moves = g.livePet().moves;
    moves = MoveLoadout{};
    for (const MoveDef* m : g.content().allMoves()) {
        const bool own = m->line && std::strcmp(m->line, line) == 0;
        if (own && !gap) gap = m->id;
        else if (own || !m->line) moves.grant(m->id);
    }
    CHECK(gap && !moves.owns(gap));
    for (int i = 0; i < 40 && !moves.owns(gap); ++i) fightSubBoss(g, 0, 0);
    CHECK(moves.owns(gap));
    for (const MoveDef* m : g.content().allMoves())
        if (m->line && std::strcmp(m->line, line) != 0) CHECK(!moves.owns(m->id));
}

// EXPL opened from a walk in an endless zone rests on that zone's own row.
void test_expl_opens_on_the_zone_being_walked() {
    for (int zone = 0; zone < kEndlessZoneCount; ++zone) {
        Game g{StartMode::Hatched, "bruinforce"};
        for (bool& cleared : g.liveOperator().world.sectorCleared) cleared = true;
        g.startEndlessZone(zone);
        CHECK(g.exploreWalk().zone());
        enterSubmenuId(g, SubmenuId::Expl);
        CHECK(g.explScreen().row() == zone);
    }
}

// Run the armed walk (auto-fighting whatever it rolls, declining storefronts), until
// `done`, or a bound. The walk stopping (a loss cancels explore-mode) ends it too, so a
// caller's CHECK reports the real outcome instead of the loop spinning to its bound.
template <typename F>
static void runWalkUntil(Game& g, F done) {
    uint32_t t = 0;
    for (int i = 0; i < 60000 && !done(); ++i) {
        switch (g.nav()) {
            case Game::Nav::Idle:
                if (!g.exploreWalk().active) return;    // the walk ended: stop, don't re-arm
                pingExplore(g);
                break;
            case Game::Nav::Combat:
                for (int j = 0; j < 800 &&
                        g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
                    g.tick(t += kHeartbeatMs);
                g.onButton(press(Button::B));
                break;
            case Game::Nav::Shop:
            case Game::Nav::ModShop: tapC(g); break;
            default: g.onButton(press(Button::B)); break;
        }
    }
}

// AUTO-PROGRESS steps the ladder POSITIONALLY: the next rung by index, never "the next
// unbeaten one". That is what lets a finished ladder keep rotating, and it means an area
// spliced into the middle of kAreaList joins the rotation with no rule to update.
void test_auto_progress_steps_positionally() {
    // Mid-area, every sub-area already cleared (so no sub-boss is ever due again and
    // only the positional step can move the walk): the rung after 1 is 2.
    { Game g{StartMode::Hatched, "bruinforce"};
      g.addCombatXp(600000);
      for (int s = 0; s < kExplSubAreas; ++s) g.liveOperator().world.subCleared[0][s] = true;
      g.liveOperator().world.sectorCleared[0] = true;
      setAutoProgress(g, true);
      g.startExplore(0, 1);
      g.setWalkStreak(kExploreStreakToBoss);   // the step condition, met
      runWalkUntil(g, [&] { return g.exploreWalk().sub != 1; });
      CHECK(g.exploreWalk().active && g.exploreWalk().sector == 0 && g.exploreWalk().sub == 2);
      CHECK(g.exploreWalk().streak < kExploreStreakToBoss); }  // re-armed → streak reset

    // On the LAST sub-area with the gauntlet not standing (an earlier sub-area is still
    // unbeaten: what arming auto-progress midway through an area leaves behind), the
    // rotation wraps to the area's first rung rather than stalling on a fight it can't
    // start. Coming round again is what eventually makes the gauntlet reachable.
    { Game g{StartMode::Hatched, "bruinforce"};
      g.addCombatXp(600000);
      const int last = kExplSubAreas - 1;
      g.liveOperator().world.subCleared[0][last] = true;         // ...but sub-area 0 is not
      setAutoProgress(g, true);
      g.startExplore(0, last);
      g.setWalkStreak(kExploreStreakToBoss);
      runWalkUntil(g, [&] { return g.exploreWalk().sub != last; });
      CHECK(g.exploreWalk().active && g.exploreWalk().sector == 0 && g.exploreWalk().sub == 0); }
}

// A won gauntlet rolls the rotation on to the next OPEN area instead of relaunching
// itself: the one step the shared hand-back hook can't read off the armed sub-area,
// since "the gauntlet is next" and "the gauntlet just happened" leave the walk standing
// on the same rung. Also proves a CLEARED area's gauntlet is re-runnable at all.
void test_auto_progress_gauntlet_rolls_to_next_area() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);                    // level hard: the gauntlet is winnable
    for (int s = 0; s < kExplSubAreas; ++s) g.liveOperator().world.subCleared[0][s] = true;
    g.liveOperator().world.sectorCleared[0] = true;              // area 0 DONE, and so re-runnable
    setAutoProgress(g, true);
    g.startExplore(0, kExplSubAreas - 1);       // the last rung before the gauntlet
    g.setWalkStreak(kExploreStreakToBoss);
    const int bits0 = g.operatorRecord().bits;
    runWalkUntil(g, [&] { return g.exploreWalk().sector != 0; });
    CHECK(g.exploreWalk().active);
    CHECK(g.exploreWalk().sector == 1 && g.exploreWalk().sub == 0);   // rolled on, didn't repeat
    CHECK(g.operatorRecord().bits > bits0);                       // the re-run paid its Bits lump
}

// The walk badge on a CLEARED, re-armed sub-area answers the question the mode it is
// running under actually raises. With auto-progress armed the walk moves itself on at
// kExploreStreakToBoss wins, so the badge counts those down ("NEXT IN n") and tracks the
// STREAK; with the mode off nothing steps but the player, so it falls back to the
// Bandwidth farming pool and tracks THAT. The pool is spelled out on the status line
// under the badge either way, which is why the hands-off case can spend the slot on
// something the screen doesn't already say twice.
void test_auto_progress_badge_counts_down() {
    constexpr int kBadgeY0 = kLivingTop + 4, kBadgeY1 = kLivingTop + 4 + kFontH;
    Framebuffer a(kActiveW, kActiveH), b(kActiveW, kActiveH);

    // ARMED: the badge moves with the streak (the countdown), and not with the pool.
    { Game g{StartMode::Hatched, "bruinforce"};
      g.liveOperator().world.subCleared[0][0] = true;
      setAutoProgress(g, true);
      g.startExplore(0, 0);
      g.setBandwidth(g.rig().bandwidthMax());
      g.setWalkStreak(3); g.render(a);
      g.setWalkStreak(4); g.render(b);
      CHECK(regionDiffers(a, b, 0, kBadgeY0, kActiveW, kBadgeY1));
      g.setWalkStreak(4);
      g.setBandwidth(g.rig().bandwidthMax() - 1); g.render(a);
      CHECK(!regionDiffers(a, b, 0, kBadgeY0, kActiveW, kBadgeY1)); }

    // OFF: exactly the reverse. The pool is the readout, the streak is not.
    { Game g{StartMode::Hatched, "bruinforce"};
      g.liveOperator().world.subCleared[0][0] = true;
      setAutoProgress(g, false);
      g.startExplore(0, 0);
      g.setBandwidth(g.rig().bandwidthMax());
      g.setWalkStreak(3); g.render(a);
      g.setWalkStreak(4); g.render(b);
      CHECK(!regionDiffers(a, b, 0, kBadgeY0, kActiveW, kBadgeY1));
      g.setBandwidth(g.rig().bandwidthMax() - 1); g.render(a);
      CHECK(regionDiffers(a, b, 0, kBadgeY0, kActiveW, kBadgeY1)); }

    // The countdown is the streak's complement, floored: it never reads past the step.
    { Game g{StartMode::Hatched};
      g.startExplore(0, 0);
      g.setWalkStreak(0);
      CHECK(g.exploreWalk().winsToBoss() == kExploreStreakToBoss);
      g.setWalkStreak(kExploreStreakToBoss - 1);
      CHECK(g.exploreWalk().winsToBoss() == 1);
      g.setWalkStreak(kExploreStreakToBoss + 5);
      CHECK(g.exploreWalk().winsToBoss() == 0); }

    // The countdown is never what makes the line too long for a label to share it: at
    // its widest it measures no wider than the numeric fields the badge already draws in
    // that same slot, so whatever fits beside those fits beside this.
    { char next[16], wins[16], farm[16];
      std::snprintf(next, sizeof(next), "NEXT IN %d", kExploreStreakToBoss);
      std::snprintf(wins, sizeof(wins), "WINS %d/%d", kExploreStreakToBoss,
                    kExploreStreakToBoss);
      std::snprintf(farm, sizeof(farm), "FARM %d/%d", kBandwidthMax, kBandwidthMax);
      const int widest = textWidth(wins) > textWidth(farm) ? textWidth(wins)
                                                           : textWidth(farm);
      CHECK(textWidth(next) <= widest); }
}

// The walk badge draws two fields on ONE line (the armed rung on the left, the mode's
// status on the right), and nothing in the drawing measures them against each other, so an
// area whose short name runs long overprints its own status instead of failing anywhere a
// build could see it. This is where that is seen: every shipped area, at every rung, against
// the widest right field the badge can put beside it.
void test_explore_badge_fields_never_collide() {
    // The badge's own geometry (drawExploreBadge): the label starts a cursor's width in
    // from the margin, the right field is anchored to the far margin.
    constexpr int kLabelX = kMargin + 12;
    char wins[16], boss[16], next[16], farm[16];
    std::snprintf(wins, sizeof(wins), "WINS %d/%d", kExploreStreakToBoss,
                  kExploreStreakToBoss);
    std::snprintf(boss, sizeof(boss), "BOSS READY");
    std::snprintf(next, sizeof(next), "NEXT IN %d", kExploreStreakToBoss);
    std::snprintf(farm, sizeof(farm), "FARM %d/%d", kBandwidthMax, kBandwidthMax);
    int widest = 0;
    for (const char* f : {wins, boss, next, farm})
        if (textWidth(f) > widest) widest = textWidth(f);
    const int rightEdge = kActiveW - kMargin - widest;

    for (int a2 = 0; a2 < kExplSectors; ++a2) {
        for (int sub = 0; sub < kExplSubAreas; ++sub) {
            Game g{StartMode::Hatched};
            g.startExplore(a2, sub);
            char label[20] = {}, line[28];
            g.exploreBadgeLabel(label, sizeof(label));
            std::snprintf(line, sizeof(line), "EXPL %s", label);
            CHECK(kLabelX + textWidth(line) < rightEdge);
        }
    }
    // ...and the dive, whose label is composed rather than authored, measured against the
    // one field it can draw at a depth no dive reaches.
    { Game g{StartMode::Hatched};
      for (int a2 = 0; a2 < kExplSectors; ++a2) g.liveOperator().world.sectorCleared[a2] = true;
      g.startEndlessZone(kDeepWebZone);
      char label[20] = {}, line[28], depth[16];
      g.exploreBadgeLabel(label, sizeof(label));
      std::snprintf(line, sizeof(line), "EXPL %s", label);
      std::snprintf(depth, sizeof(depth), "DEPTH %d", 9999);
      CHECK(kLabelX + textWidth(line) < kActiveW - kMargin - textWidth(depth)); }
}

// The walk's A+C overlay carries the rung's XP RATE, and the rate is the whole payout
// (the level-difference curve against the rung's own depth, plus every live multiplier),
// so an operator deciding whether to let auto-progress keep walking a rung can see what
// it is paying rather than infer it from the level numbers.
void test_explore_xp_efficiency_reads_the_rung() {
    // A fresh pet on the first rung fights at parity: the flat base, 100%.
    { Game g{StartMode::Hatched};
      g.startExplore(0, 0);
      CHECK(g.exploreXpEfficiencyPct() == 100); }

    // Deeper on the same ladder is the same pet punching up: strictly more per win,
    // and the rung is what moved.
    { Game g{StartMode::Hatched};
      g.startExplore(0, 0);
      const int shallow = g.exploreXpEfficiencyPct();
      g.startExplore(0, kExplSubAreas - 1);
      CHECK(g.exploreXpEfficiencyPct() > shallow); }

    // ...and a pet that has outgrown a rung is taxed for farming it, but the tax stops
    // at the curve's floor, so two pets that have both outgrown it by miles read the
    // same trickle rather than nothing at all.
    { Game g{StartMode::Hatched}, far{StartMode::Hatched};
      g.addCombatXp(600000);
      far.addCombatXp(6000000);
      g.startExplore(0, 0);
      far.startExplore(0, 0);
      CHECK(far.petRecord().level > g.petRecord().level);
      const int pct = g.exploreXpEfficiencyPct();
      CHECK(pct > 0 && pct < 100);
      CHECK(far.exploreXpEfficiencyPct() == pct); }

    // The dive has no rung to read, so its own scale is the answer: parity at depth 0
    // (the flat base) and rising with the streak, which is what makes the endless zone
    // the one place a levelled pet is not taxed for being there. Its FOOTHOLD is part of
    // that scale: inside it every dive is the same parity fight, so a readout that
    // ramped there would be advertising a rate the walk is not paying.
    { Game g{StartMode::Hatched};
      for (int a2 = 0; a2 < kExplSectors; ++a2) g.liveOperator().world.sectorCleared[a2] = true;
      g.startEndlessZone(kDeepWebZone);                  // the dive unlocks on a cleared ladder
      CHECK(g.exploreWalk().inDive());
      g.setWalkStreak(0);
      CHECK(g.exploreXpEfficiencyPct() == 100);
      g.setWalkStreak(kDeepWebRampFreeDepth);
      CHECK(g.exploreXpEfficiencyPct() == 100);   // still standing on the foothold
      g.setWalkStreak(64);
      CHECK(g.exploreXpEfficiencyPct() > 100); }

    // ...and the CRAWL is read as its own zone rather than decoded as a ladder rung. It
    // pays a multiple of the flat base from its very first win (kDarkWebXpPct) because the
    // pet that reaches it has a level bar an order of magnitude longer than the one the
    // dive opens for, so the terminal zone reads as the best XP on the device by a wide
    // margin at every depth the two share, not by the sliver a shared base would leave.
    { Game crawl{StartMode::Hatched}, dive{StartMode::Hatched};
      for (int a2 = 0; a2 < kExplSectors; ++a2) {
          crawl.liveOperator().world.sectorCleared[a2] = true;
          dive.liveOperator().world.sectorCleared[a2] = true;
      }
      crawl.startEndlessZone(kDarkWebZone);
      dive.startEndlessZone(kDeepWebZone);
      CHECK(crawl.exploreWalk().zone() == &kDarkWebCrawl);
      for (const int depth : {0, 16, 64}) {
          crawl.setWalkStreak(depth);
          dive.setWalkStreak(depth);
          CHECK(crawl.exploreXpEfficiencyPct() > 4 * dive.exploreXpEfficiencyPct());
      }
      crawl.setWalkStreak(0);
      const int shallow = crawl.exploreXpEfficiencyPct();
      crawl.setWalkStreak(64);
      CHECK(crawl.exploreXpEfficiencyPct() > shallow); }   // ...and its depth still pays

    // The overlay draws it, and draws it as a FOOTER: two walks whose rungs pay
    // differently differ under the rule, and their action rows are pixel-identical:
    // the rate is a reading, not a row the cursor can land on.
    { Framebuffer shallow(kActiveW, kActiveH), deep(kActiveW, kActiveH);
      auto openOverlay = [](Game& g, int sub, Framebuffer& fb) {
          g.startExplore(0, sub);
          g.onButton(chordAC());
          CHECK(g.nav() == Game::Nav::ExploreControl);
          g.render(fb);
      };
      Game a2{StartMode::Hatched}, b2{StartMode::Hatched};
      openOverlay(a2, 0, shallow);
      openOverlay(b2, kExplSubAreas - 1, deep);
      CHECK(a2.exploreXpEfficiencyPct() != b2.exploreXpEfficiencyPct());
      CHECK(regionDiffers(shallow, deep, 0, 162, kActiveW, 180));   // the footer moved
      CHECK(!regionDiffers(shallow, deep, 0, 46, kActiveW, 158)); } // ...and only it
}

// End-to-end: clear all 5 sub-areas of an area (each = a 10-win streak →
// FIGHT BOSS), which unlocks the AREA boss = a 5-stage gauntlet of those sub-area
// bosses; beating that sets sectorCleared[0], unlocks area 1, pays a Bits lump, and
// grants the Title. Uses a heavily-leveled Daemon so the ladder + no-heal gauntlet
// are winnable deterministically (a fresh Process pet is not meant to clear a finale).
void test_explore_streak_unlocks_boss_then_clears() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);                    // level hard: enough stat points to clear
    markEveryStoryRead(g);                        // the gauntlet's chapters have their own gate
    CHECK(!g.operatorRecord().world.areaCleared(0));
    for (int s = 0; s < kExplSubAreas; ++s) CHECK(!g.operatorRecord().world.subBossReady(0, s));
    { bool fl[kExplSectors] = {g.operatorRecord().world.areaCleared(0),
                               g.operatorRecord().world.areaCleared(1)};
      CHECK(!ladderAreaOpen(1, fl)); }            // area 1 locked at the start

    // Clear every sub-area in order (linear within the area).
    for (int s = 0; s < kExplSubAreas; ++s) {
        clearSubArea(g, 0, s);
        // A sub-area clear does NOT clear the area (that needs the area boss).
        CHECK(!g.operatorRecord().world.areaCleared(0));
    }
    // all 5 sub-areas cleared → area boss
    CHECK(g.operatorRecord().world.areaBossReady(0));
    const int bits0 = g.operatorRecord().bits;

    // Trigger the AREA boss: the 5-stage gauntlet, carried Health, no heal. clearSubArea
    // leaves explore-mode armed on the last sub, so EXPL resumes INSIDE area 0 on that
    // row; A wraps within the area to the boss-ready header and B launches the AREA BOSS.
    uint32_t t = 0;
    enterSubmenuId(g, SubmenuId::Expl);            // a running walk resumes INSIDE area 0
    g.onButton(press(Button::A));                  // armed sub -> boss-ready header
    g.onButton(press(Button::B));                  // AREA BOSS (boss-ready header)
    CHECK(g.nav() == Game::Nav::Combat);
    for (int i = 0; i < 80000 && !g.operatorRecord().world.areaCleared(0); ++i) {
        if (g.nav() != Game::Nav::Combat) break;
        for (int j = 0; j < 800 &&
                        g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
            g.tick(t += kHeartbeatMs);
        g.onButton(press(Button::B));              // advance the round / dismiss
    }
    CHECK(g.operatorRecord().world.areaCleared(0));  // the 5-stage gauntlet cleared the area
    CHECK(g.operatorRecord().bits > bits0);                       // a Bits lump was paid
    { bool fl[kExplSectors] = {g.operatorRecord().world.areaCleared(0),
                               g.operatorRecord().world.areaCleared(1)};
      CHECK(ladderAreaOpen(1, fl)); }             // area 1 is now unlocked
    // clearing the area grants its Title, and the first one auto-equips.
    CHECK(g.operatorRecord().world.titleUnlocked(0));  // Citrus Circuit's Title earned
    CHECK(!g.operatorRecord().world.titleUnlocked(1));  // area 1 not cleared -> not earned
    CHECK(g.operatorRecord().world.equippedTitle == 0);  // auto-equipped (was none before)
    CHECK(std::strcmp(g.equippedTitleName(), sectorTitle(0)) == 0);
}

// The nested-list row model as pure functions: row decode, per-state tags,
// and selectability (A skips headers/locked/cleared; the frontier + boss + area-boss
// rows are selectable). Boss-ready takes priority over exploring so FIGHT BOSS stays
// reachable; a cleared area's subs go inert and its header becomes AREA-BOSS ready.
void test_expl_nested_row_helpers() {
    // The two ENDLESS zones lead (the DeepWeb Dive, then the DarkWeb Crawl), the ladder
    // follows offset by kExplLeadRows. Written against the constants
    // rather than against literals, so adding a zone moves the ladder without moving this.
    CHECK(explRowCount() == kExplLeadRows + kExplSectors * (1 + kExplSubAreas));
    constexpr int kDwRow = 0;                                    // the DeepWeb Dive row
    constexpr int kCrawlRow = 1;                                 // the DarkWeb Crawl row
    const int kFirstArea = kExplLeadRows;                        // area 0's header
    CHECK(explRowZone(kDwRow) == kDeepWebZone && explRowZone(kCrawlRow) != kDeepWebZone);
    CHECK(explRowZone(kCrawlRow) == kDarkWebZone && explRowZone(kDwRow) != kDarkWebZone);
    CHECK(explRowZone(kFirstArea) < 0);                        // area 0's header
    CHECK(explRowArea(kFirstArea) == 0 && explRowSub(kFirstArea) == -1);
    CHECK(explRowArea(kFirstArea + 1) == 0 && explRowSub(kFirstArea + 1) == 0);
    const int kArea1 = kFirstArea + (1 + kExplSubAreas);
    CHECK(explRowArea(kArea1) == 1 && explRowSub(kArea1) == -1);
    CHECK(explRowArea(kArea1 + kExplSubAreas) == 1 &&
          explRowSub(kArea1 + kExplSubAreas) == kExplSubAreas - 1);

    constexpr int N = kExplSectors * kExplSubAreas;
    bool cleared[N] = {}, boss[N] = {};
    bool area[kExplSectors] = {};
    // Fresh: area 0 open (all 5 subs OPEN/selectable); area 1 locked (subs LOCKED).
    CHECK(explRowState(kFirstArea, {area, cleared, boss, -1, -1}) ==
          ExplRowState::AreaProgress);
    for (int r = kFirstArea + 1; r <= kFirstArea + kExplSubAreas; ++r)
        CHECK(explRowState(r, {area, cleared, boss, -1, -1}) == ExplRowState::SubOpen);
    CHECK(explRowState(kArea1, {area, cleared, boss, -1, -1}) == ExplRowState::AreaLocked);
    CHECK(explRowState(kArea1 + 1, {area, cleared, boss, -1, -1}) == ExplRowState::SubLocked);
    CHECK(!explRowSelectable(ExplRowState::AreaLocked));
    CHECK(!explRowSelectable(ExplRowState::AreaProgress));
    CHECK(!explRowSelectable(ExplRowState::SubLocked));
    CHECK(explRowSelectable(ExplRowState::SubOpen));

    // Arm sub-area 1 → EXPLORING; unlock its boss → FIGHT BOSS (priority); clear it →
    // CLEARED but RE-FARMABLE. (row 2 = area 0, sub 0; flat index 0.)
    CHECK(explRowState(kFirstArea + 1, {area, cleared, boss, 0, 0}) == ExplRowState::SubExploring);
    boss[0] = true;
    CHECK(explRowState(kFirstArea + 1, {area, cleared, boss, 0, 0}) == ExplRowState::SubBossReady);
    boss[0] = false; cleared[0] = true;
    CHECK(explRowState(kFirstArea + 1, {area, cleared, boss, -1, -1}) == ExplRowState::SubCleared);
    CHECK(explRowSelectable(ExplRowState::SubCleared));   // re-armable to FARM
    // A cleared sub that is the ARMED sub reads EXPLORING (which one you're farming),
    // and cleared wins over a still-set boss-unlock flag (no FIGHT BOSS on a done sub).
    CHECK(explRowState(kFirstArea + 1, {area, cleared, boss, 0, 0}) == ExplRowState::SubExploring);
    boss[0] = true;
    CHECK(explRowState(kFirstArea + 1, {area, cleared, boss, -1, -1}) == ExplRowState::SubCleared);
    boss[0] = false;

    // All 5 sub-areas cleared → area 0 header is AREA-BOSS ready (selectable).
    for (int s = 0; s < kExplSubAreas; ++s) cleared[s] = true;
    CHECK(explRowState(kFirstArea, {area, cleared, boss, -1, -1}) == ExplRowState::AreaBossReady);
    CHECK(explRowSelectable(ExplRowState::AreaBossReady));
    // Clear the area → header CLEARED (inert); area 1 opens (its subs become OPEN).
    // The area-0 sub rows stay CLEARED but SELECTABLE: a fully-cleared area is still a
    // farmable training ground.
    area[0] = true;
    CHECK(explRowState(kFirstArea, {area, cleared, boss, -1, -1}) == ExplRowState::AreaCleared);
    CHECK(explRowState(kFirstArea + 1, {area, cleared, boss, -1, -1}) == ExplRowState::SubCleared);
    CHECK(explRowSelectable(explRowState(kFirstArea + 1, {area, cleared, boss, -1, -1})));
    CHECK(explRowState(kArea1, {area, cleared, boss, -1, -1}) == ExplRowState::AreaProgress);
    CHECK(explRowState(kArea1 + 1, {area, cleared, boss, -1, -1}) == ExplRowState::SubOpen);

    // DeepWeb Dive (row 0): LOCKED until EVERY area is cleared, then OPEN
    // (> DIVE, selectable); DIVING when armed (exploringSector == kDeepWebSector).
    CHECK(explRowState(kDwRow, {area, cleared, boss, -1, -1}) == ExplRowState::EndlessLocked);
    CHECK(!explRowSelectable(ExplRowState::EndlessLocked));
    for (int a = 0; a < kExplSectors; ++a) area[a] = true;       // beat the whole game
    CHECK(explRowState(kDwRow, {area, cleared, boss, -1, -1}) == ExplRowState::EndlessOpen);
    CHECK(explRowSelectable(ExplRowState::EndlessOpen));
    CHECK(explRowState(kDwRow, {area, cleared, boss, kDeepWebSector, 0}) ==
          ExplRowState::EndlessRunning);
    CHECK(explRowSelectable(ExplRowState::EndlessRunning));
}

// The AREA boss is a 5-stage gauntlet: the area's first four sub-area bosses in order,
// then the area boss itself on the signature rung, with Health climbing to it. Five stages
// whatever escorts a sub-area has grown: the gauntlet fights each BOSS, under its banner,
// not that boss's own supporting cast.
void test_area_boss_gauntlet_composition() {
    for (int a = 0; a < kExplSectors; ++a) {
        BossGauntlet gg = areaBoss(a);
        CHECK(static_cast<int>(gg.rounds.size()) == kExplSubAreas);   // 5 stages
        CHECK(gg.stageRank >= 2);
        for (int s = 0; s < kExplSubAreas - 1; ++s)
            CHECK(std::strcmp(gg.rounds[s].name, area(a).subBosses[s].name) == 0);
        CHECK(std::strcmp(gg.rounds[kExplSubAreas - 1].name, area(a).areaBossName) == 0);
        // The finale is the signature rung's fight with the area boss's own move on top:
        // same Health, the same kit plus one.
        const BossGauntlet apex = subAreaBoss(a, kExplSubAreas - 1);
        const CombatEnemy& last = gg.rounds[kExplSubAreas - 1];
        CHECK(last.maxHealth == apex.rounds.back().maxHealth);
        CHECK(last.moveIds.size() ==
              apex.rounds.back().moveIds.size() + (area(a).areaBossMoveId ? 1u : 0u));
        CHECK(gg.rounds[kExplSubAreas - 1].maxHealth > gg.rounds[0].maxHealth);  // apex
    }
}

// A SUB-AREA boss is fought as the rounds its own row spells out. The default is one
// round carrying the banner, and that round must stay identical to what a boss was
// before rounds existed, since every unauthored rung is balanced around it. A row that
// DOES author rounds gets them in order, with SubBossRound::rung read as a depth delta:
// an escort is the same fight a rung shallower, so it is strictly the weaker enemy.
void test_sub_boss_rounds_and_escorts() {
    int plain = 0, gauntlets = 0;
    for (int a = 0; a < kExplSectors; ++a)
        for (int s = 0; s < kExplSubAreas; ++s) {
            const SubBossDef& b = area(a).subBosses[s];
            const BossGauntlet g = subAreaBoss(a, s);
            CHECK(static_cast<int>(g.rounds.size()) == b.roundCount());
            CHECK(std::strcmp(g.name, b.name) == 0);          // the banner is the gauntlet's
            if (b.roundCount() == 1) {
                ++plain;
                CHECK(std::strcmp(g.rounds[0].name, b.name) == 0);
                // The one round IS the area-boss round for this rung: the shared shape
                // both paths build from, so a drift between them can't hide.
                CHECK(g.rounds[0].maxHealth == areaBoss(a).rounds[s].maxHealth);
                continue;
            }
            ++gauntlets;
            for (int r = 0; r < b.roundCount(); ++r) {
                CHECK(std::strcmp(g.rounds[r].name, b.round(r).name) == 0);
                // A negative rung is strictly the softer fight AT EVERY RUNG, including
                // sub 0: a doorway boss's escort has to reach below the area's own first
                // sub-area to be an escort at all, and flooring there would make the
                // authored `-1` a silent no-op.
                if (b.round(r).rung < 0)
                    CHECK(g.rounds[r].maxHealth < areaBoss(a).rounds[s].maxHealth);
                CHECK(g.rounds[r].maxHealth > 0);
            }
        }
    // Both shapes are represented, or the branches above prove nothing.
    CHECK(plain > 0);
    CHECK(gauntlets > 0);
}

// EVERY GENERIC MOVE IS CARRIED BY SOMEBODY. A drop is drawn from the defeated enemy's
// KIT (Game::rollEnemyMoveDrop), so a generic move no enemy carries is not "rare": it is
// unreachable, and nothing about the row says so. Two shipped braces were exactly that
// until the boss pool placed them. This walks the whole enemy population and fails on the
// next one, which is the only thing that makes authoring a move safe.
//
// LINE moves are exempt and not accidentally so: a hatch owns its whole line kit
// (MoveLoadout::startingForLine), so they need no enemy to teach them.
void test_every_generic_move_is_carried() {
    ContentRegistry reg = ContentRegistry::embedded();
    std::vector<const char*> kits;
    auto swallow = [&](const BossGauntlet& g) {
        for (const CombatEnemy& e : g.rounds)
            for (const char* m : e.moveIds) kits.push_back(m);
    };
    for (int a = 0; a < kExplSectors; ++a) {
        for (int s = 0; s < kExplSubAreas; ++s) swallow(subAreaBoss(a, s));
        swallow(areaBoss(a));
        // ...and the area's GUARDIAN, which is the only carrier of its own move
        // (content_moves.cpp's guardian pool). It is met on the WALK rather than the
        // ladder, so nothing above would ever build it, and a guardian move left out of
        // this sweep would read as an orphan when it is the most reliably reachable
        // family there is.
        for (const char* m : guardianEnemy(a, 0).moveIds) kits.push_back(m);
    }
    // The wild pool, both variants, and at every RUNG, because applyWildSubAreaRamp
    // REPLACES a wild's kit with the depth ladder rather than adding to it. Two moves
    // (buffer_overflow, rootkit_strike) live only on that ladder's deep rungs, so walking
    // the unramped base kit alone would call them orphans.
    //
    // The same walk is where a wild's KIT SIZE is held to the budget, since it builds
    // every one there is. THREE riders sit on top of the ladder's own rung (the area's
    // pair and the creature's signature), and both the ceiling (kWildKitMax) and the
    // single brace matter for the same reason a boss is capped at kMaxBossTeaches:
    // Combat::chooseMove is uniform, so each extra move is a share of the turns, and a
    // second brace would be a wild spending half the fight holding.
    auto sweepWild = [&](const CombatEnemy& e) {
        int braces = 0;
        for (const char* m : e.moveIds) {
            kits.push_back(m);
            if (const MoveDef* d = reg.move(m))
                if (d->kind == MoveDef::Kind::Defend) ++braces;
        }
        CHECK(braces <= 1);
        CHECK(static_cast<int>(e.moveIds.size()) <= kWildKitMax);
    };
    // Each area's OWN pair (wildMalbeastIn), at every rung of it: what a walk there
    // actually meets, now that areas name pairs rather than all reading their tier's.
    for (uint32_t v = 0; v < kWildMalbeastVariants; ++v)
        for (int a = 0; a < kExplSectors; ++a)
            for (int s = 0; s < kExplSubAreas; ++s) {
                CombatEnemy w = wildMalbeastIn(a, v);
                applyWildSubAreaRamp(w, a, s);
                sweepWild(w);
            }
    // ...and the DEEPWEB DIVE, whose kit comes from a different path entirely
    // (applyEndlessScale, not the sub-area ramp). Its own pair rides ALONGSIDE the drawn
    // rung and the Defend is depth-gated, so a spread of depths either side of
    // EndlessZoneDef::wildDefendDepth is what proves both halves reachable.
    for (uint32_t v = 0; v < 4096; ++v)
        for (int depth : {0, kDeepWebDive.wildDefendDepth, kDeepWebBossMoveDepth}) {
            CombatEnemy d = endlessWild(kDeepWebDive, depth, v);
            applyEndlessScale(d, kDeepWebDive, /*petLevel=*/10, depth, /*roll=*/v * 7919u + 1u);
            sweepWild(d);
        }
    // ...and the DARKWEB CRAWL, which fields its own on its own kit.
    for (uint32_t v = 0; v < 4096; ++v) {
        CombatEnemy c = endlessWild(kDarkWebCrawl, kDeepWebBossMoveDepth, v);
        applyEndlessScale(c, kDarkWebCrawl, /*petLevel=*/10, /*depth=*/0, /*roll=*/v * 7919u + 1u);
        sweepWild(c);
    }
    auto carried = [&](const char* id) {
        for (const char* m : kits)
            if (std::strcmp(m, id) == 0) return true;
        return false;
    };
    int checked = 0;
    for (int i = 0; i < kMovesCount; ++i) {
        const MoveDef& m = kMoves[i];
        if (m.line) continue;                        // a line kit is granted at hatch
        // The innate jab sits outside the owned pool entirely: rollEnemyMoveDrop skips
        // it by name, so carrying it teaches nobody anything.
        if (std::strcmp(m.id, "quick_jab") == 0) continue;
        ++checked;
        CHECK(carried(m.id));
    }
    CHECK(checked > 20);                             // guard against a vacuous pass

    // Every id a boss NAMES must resolve: a typo'd `teaches` entry would otherwise be a
    // move that exists in the table and can never be found, the same bug from the other
    // end. And no kit may hold two Defend moves: chooseMove is uniform, so a second brace
    // is a boss spending half its turns bracing rather than fighting.
    for (int a = 0; a < kExplSectors; ++a) {
        if (const char* am = area(a).areaBossMoveId) {
            CHECK(reg.move(am) != nullptr);
            // The banner's own move costs the WHOLE gauntlet: it rides the final round and
            // nowhere else, so it can't be farmed off the sub-area that happens to sit last.
            const BossGauntlet g = areaBoss(a);
            auto holds = [&](const CombatEnemy& e) {
                for (const char* id : e.moveIds)
                    if (std::strcmp(id, am) == 0) return true;
                return false;
            };
            CHECK(holds(g.rounds[kExplSubAreas - 1]));
            for (int r = 0; r < kExplSubAreas - 1; ++r) CHECK(!holds(g.rounds[r]));
            CHECK(!holds(subAreaBoss(a, kExplSubAreas - 1).rounds[0]));
        }
        for (int s = 0; s < kExplSubAreas; ++s) {
            for (const char* id : area(a).subBosses[s].teaches)
                if (id) CHECK(reg.move(id) != nullptr);
            for (const CombatEnemy& e : subAreaBoss(a, s).rounds) {
                int braces = 0;
                for (const char* id : e.moveIds)
                    if (const MoveDef* m = reg.move(id))
                        if (m->kind == MoveDef::Kind::Defend) ++braces;
                CHECK(braces <= 1);
            }
        }
    }
}

// A place's wild pair is its own: no other place hands out either half, so where a move was
// learned says where the pet has been.
void test_every_place_has_its_own_wild_pair() {
    std::vector<const char*> pairs;
    for (int a = 0; a < kAreaCount; ++a) {
        pairs.push_back(area(a).wildAttackMoveId);
        pairs.push_back(area(a).wildDefendMoveId);
    }
    for (const EndlessZoneDef* z : kEndlessZones) {
        pairs.push_back(z->wildAttackMoveId);
        pairs.push_back(z->wildDefendMoveId);
    }
    for (size_t i = 0; i < pairs.size(); ++i)
        for (size_t j = 0; j < i; ++j) CHECK(std::strcmp(pairs[i], pairs[j]) != 0);
}

// A THREAT rider is declared on the area's OWN row (AreaDef::apexThreatMoveId) and
// reaches a player on exactly one enemy: that area's SIGNATURE sub-boss (sub 4), where it
// is telegraphed and matched by the counter-mod that area's loot table pays out. Walked
// off the ladder rather than named per index, so splicing an area in carries every rider
// with it instead of failing here.
void test_boss_threat_moves_area_adjacent() {
    auto hasMove = [](const BossGauntlet& g, const char* id) {
        for (const char* m : g.rounds[0].moveIds)
            if (std::strcmp(m, id) == 0) return true;
        return false;
    };
    const int sig = kExplSubAreas - 1;
    int riders = 0, unarmed = 0;
    for (int a = 0; a < kExplSectors; ++a) {
        const char* rider = area(a).apexThreatMoveId;
        if (!rider) { ++unarmed; continue; }         // an area may debut no threat
        ++riders;
        CHECK(hasMove(subAreaBoss(a, sig), rider));  // on its own signature...
        CHECK(!hasMove(subAreaBoss(a, 0), rider));   // ...and no earlier sub of it
        for (int b = 0; b < kExplSectors; ++b) {     // nor any other area's signature:
            if (b == a) continue;                    // areas never cross threats
            CHECK(!hasMove(subAreaBoss(b, sig), rider));
            CHECK(area(b).apexThreatMoveId == nullptr ||
                  std::strcmp(area(b).apexThreatMoveId, rider) != 0);  // one rider, one area
        }
    }
    // Both shapes are actually represented, or the loop above proves nothing: at least one
    // rung declares no rider (the entry area, where a telegraph would have no counter to
    // buy yet) and most declare one.
    CHECK(unarmed >= 1);
    CHECK(riders >= 3);
}

// The apex riders are the only thing a boss knows that nothing else does, and until the
// move drop reached the boss path they were unobtainable: a boss round returns via
// finishBossRound() before applyCombatResult's drop block ever runs. Beating Pirate
// Bayou's signature sub-boss (the one carrying `system_hang`) enough times must
// eventually teach it, which is the re-run incentive the mode was missing.
//
// Re-fought rather than cleared once: the roll is kBossMoveDropPct and its kit holds
// three moves a Ransomware pet lacks, so any single win is a minority chance. It
// converges fast because learning one narrows the pool for the next.
void test_boss_teaches_its_own_apex_move() {
    const int sig = kExplSubAreas - 1;
    const char* rider = area(1).apexThreatMoveId;      // Pirate Bayou -> system_hang
    CHECK(rider && std::strcmp(rider, "system_hang") == 0);

    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);                        // level hard: the boss is winnable
    setAutoProgress(g, false);
    CHECK(!g.petRecord().moves.owns(rider));               // unobtainable at the start

    uint32_t t = 0;
    for (int fight = 0; fight < 40 && !g.petRecord().moves.owns(rider); ++fight) {
        g.startSubAreaBoss(1, sig);
        if (g.nav() != Game::Nav::Combat) break;
        for (int i = 0; i < 800 && g.nav() == Game::Nav::Combat; ++i) {
            for (int j = 0; j < 800 &&
                    g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
                g.tick(t += kHeartbeatMs);
            g.onButton(press(Button::B));              // advance the round / dismiss
        }
    }
    CHECK(g.petRecord().moves.owns(rider));                // ...and now it is a reward
}

// The EXPL list's "?n" LEAD: how many moves the pet in front of you could still learn in
// each zone. It is the same promise the combat KIT page's prize gutter makes about one
// rival (Game::rivalTeachableMoveMask), made about a place, so it has to come out of the
// same filter. A lead counting something the drop roll would refuse is the screen
// advertising a reward the game cannot pay, which is the one way this can be wrong.
void test_expl_move_leads_count_what_a_zone_can_teach() {
    // The POOLS are content: what can be fought in a zone, kits and all. Every one has to
    // fit the two digits the row budget reserves for the lead (kExplLearnLeadMax), and
    // every zone has to be a subset of the area row that stands for it: an area row
    // promising less than one of its own rungs would send a player past the thing they
    // came for.
    auto within = [](const std::vector<const char*>& inner,
                     const std::vector<const char*>& outer) {
        for (const char* id : inner) {
            bool found = false;
            for (const char* o : outer)
                if (std::strcmp(o, id) == 0) { found = true; break; }
            if (!found) return false;
        }
        return true;
    };
    for (int a = 0; a < kExplSectors; ++a) {
        CHECK(static_cast<int>(areaMovePool(a).size()) <= 99);
        CHECK(within(areaGauntletMovePool(a), areaMovePool(a)));
        for (int sub = 0; sub < kExplSubAreas; ++sub)
            CHECK(within(subAreaMovePool(a, sub), areaMovePool(a)));
    }
    CHECK(static_cast<int>(endlessMovePool(kDeepWebZone).size()) <= 99);
    // The crawl fights the deep pool: past its own pair and its wilds' signatures, nothing in
    // it is new.
    std::vector<const char*> shared = endlessMovePool(kDeepWebZone);
    shared.push_back(kDarkWebCrawl.wildAttackMoveId);
    shared.push_back(kDarkWebCrawl.wildDefendMoveId);
    for (const EndlessZoneDef* z : kEndlessZones)
        for (uint32_t roll = 0; roll < 4096; ++roll) {
            const char* sig = endlessWild(*z, kDeepWebBossMoveDepth, roll).signatureMoveId;
            shared.push_back(sig);
            CHECK(within({sig}, endlessMovePool(z == &kDeepWebDive ? kDeepWebZone : kDarkWebZone)));
        }
    CHECK(within(endlessMovePool(kDarkWebZone), shared));

    Game g{StartMode::Hatched};
    // A fresh pet owns its own line's kit and none of the generic pool, so the first area
    // (whose wilds, bosses and guardian all carry generic rows) has something to teach
    // from the shallowest rung up.
    CHECK(toLearn(g, subAreaMovePool(0, 0)) > 0);
    CHECK(toLearn(g, areaMovePool(0)) >= toLearn(g, subAreaMovePool(0, 0)));
    CHECK(toLearn(g, areaMovePool(0)) >= toLearn(g, areaGauntletMovePool(0)));

    // Learn a rung out and its lead goes: that is the state this exists to show, since a
    // CLEARED tag says nothing about whether the rung still owes the pet a move.
    for (const char* id : subAreaMovePool(0, 0)) g.livePet().moves.grant(id);
    CHECK(toLearn(g, subAreaMovePool(0, 0)) == 0);
    // ...and only that rung's. The deep end of the same area keeps its own kits, which is
    // what stops the lead collapsing into one number per area.
    CHECK(toLearn(g, subAreaMovePool(0, kExplSubAreas - 1)) > 0);
    CHECK(toLearn(g, areaMovePool(0)) > 0);

    // The AREA GAUNTLET is its own fight and not the area: the banner's move rides the
    // final round and nowhere else (areaBoss), so a player who has learned every rung of
    // the area out on the walk is still owed that one by the gauntlet row.
    if (area(0).areaBossMoveId) {
        Game h{StartMode::Hatched};
        for (int sub = 0; sub < kExplSubAreas; ++sub)
            for (const char* id : subAreaMovePool(0, sub)) h.livePet().moves.grant(id);
        CHECK(toLearn(h, subAreaMovePool(0, kExplSubAreas - 1)) == 0);
        CHECK(toLearn(h, areaGauntletMovePool(0)) > 0);
        CHECK(toLearn(h, areaMovePool(0)) > 0);              // the area still owes it too
    }

    // Learn the lot and every lead in the game goes out: nothing keeps counting a move
    // the pet already has.
    for (int a = 0; a < kExplSectors; ++a)
        for (const char* id : areaMovePool(a)) g.livePet().moves.grant(id);
    for (int zone = 0; zone < kEndlessZoneCount; ++zone)
        for (const char* id : endlessMovePool(zone)) g.livePet().moves.grant(id);
    for (int a = 0; a < kExplSectors; ++a) {
        CHECK(toLearn(g, areaMovePool(a)) == 0);
        CHECK(toLearn(g, areaGauntletMovePool(a)) == 0);
        for (int sub = 0; sub < kExplSubAreas; ++sub)
            CHECK(toLearn(g, subAreaMovePool(a, sub)) == 0);
    }
    CHECK(toLearn(g, endlessMovePool(kDeepWebZone)) == 0);
    CHECK(toLearn(g, endlessMovePool(kDarkWebZone)) == 0);
}

// A beaten zone is DONE only when it has nothing left to teach the pet standing in front
// of it; while it still holds something it is BEAT, which claims the fight and nothing
// more. The screen must never call a place finished while it is still holding a move:
// the tag is the loudest word on the row, so a player reads it instead of the count.
void test_expl_beaten_is_not_done_until_learned_out() {
    auto word = [](ExplRowState s, int learn) { return explRowTagWord(s, learn); };
    for (ExplRowState s : {ExplRowState::AreaCleared, ExplRowState::SubCleared}) {
        CHECK(std::strcmp(word(s, 1), "BEAT") == 0);
        CHECK(std::strcmp(word(s, 12), "BEAT") == 0);
        CHECK(std::strcmp(word(s, 0), "DONE") == 0);
    }
    // No other state is moved by the count: an OPEN rung with moves in it is still OPEN,
    // and the lead beside it is what says there is something there.
    CHECK(std::strcmp(word(ExplRowState::SubOpen, 9), "OPEN") == 0);
    CHECK(std::strcmp(word(ExplRowState::SubOpen, 0), "OPEN") == 0);
    CHECK(std::strcmp(word(ExplRowState::SubLocked, 9), "LOCKED") == 0);
    // ...and BEAT is drawn in the same column DONE was, so the rule costs no row width.
    CHECK(textWidth("BEAT") == textWidth("DONE"));

    // The rule against the real ladder: clear area 0's first rung on a pet that has
    // learned none of it, and the row reads BEAT; teach it out and the same row reads
    // DONE without anything about the save changing.
    Game g{StartMode::Hatched};
    const int learn = toLearn(g, subAreaMovePool(0, 0));
    CHECK(learn > 0);
    CHECK(std::strcmp(word(ExplRowState::SubCleared, learn), "BEAT") == 0);
    for (const char* id : subAreaMovePool(0, 0)) g.livePet().moves.grant(id);
    CHECK(std::strcmp(word(ExplRowState::SubCleared, toLearn(g, subAreaMovePool(0, 0))),
                      "DONE") == 0);
}

// Two-level nested-list nav: the TOP level lands on the DeepWeb
// row + area HEADERS; B on an area DRILLS in; INSIDE, A cycles that area's subs (+ the
// boss-ready header) and B acts (arm / FIGHT BOSS / AREA BOSS); C pops back to the area
// list. The rendered page is unchanged, only the traversal is two-level.
void test_expl_nested_list_nav() {
    // Drill into area 0, then A-cycle its subs: sub 0 cleared (FARMABLE), sub 1 boss-ready,
    // subs 2-4 open. Inside, firstLandable = sub 0; two A's reach sub 2; B arms it.
    { Game g{StartMode::Hatched, "bruinforce"};
      g.liveOperator().world.subCleared[0][0] = true;
      g.liveOperator().world.subBossUnlocked[0][1] = true;
      enterStoryLadder(g);
      g.onButton(press(Button::B));                 // drill into area 0 (cursor -> sub 0)
      g.onButton(press(Button::A));                 // farm sub 0 → boss-ready sub 1
      g.onButton(press(Button::A));                 // sub 1 → OPEN sub 2
      g.onButton(press(Button::B));                 // arm explore on sub 2 (OPEN)
      CHECK(g.nav() == Game::Nav::Idle);
      CHECK(g.exploreWalk().active && g.exploreWalk().sector == 0 && g.exploreWalk().sub == 2); }

    // A cleared sub-area is re-armable to FARM. All 5 cleared → drilling in
    // lands on the boss-ready header; A steps to cleared sub 0, B arms it to FARM.
    { Game g{StartMode::Hatched, "bruinforce"};
      for (int s = 0; s < kExplSubAreas; ++s) g.liveOperator().world.subCleared[0][s] = true;
      enterStoryLadder(g);
      g.onButton(press(Button::B));                 // drill in (cursor -> boss-ready header)
      g.onButton(press(Button::A));                 // AREA BOSS header → cleared sub 0
      g.onButton(press(Button::B));                 // arm explore to FARM sub 0
      CHECK(g.nav() == Game::Nav::Idle);
      CHECK(g.exploreWalk().active && g.exploreWalk().sector == 0 && g.exploreWalk().sub == 0); }

    // B on a boss-ready frontier launches the SUB-AREA boss (Combat, not arm-explore).
    { Game g{StartMode::Hatched, "bruinforce"};
      g.liveOperator().world.subBossUnlocked[0][0] = true;
      enterStoryLadder(g);
      g.onButton(press(Button::B));                 // drill into area 0 (cursor -> sub 0)
      g.onButton(press(Button::B));                 // FIGHT BOSS (sub 0)
      CHECK(g.nav() == Game::Nav::Combat); }

    // All 5 sub-areas cleared → drilling in lands on the boss-ready header; B launches it.
    { Game g{StartMode::Hatched, "bruinforce"};
      markEveryStoryRead(g);                       // the gauntlet's own chapter, skipped
      for (int s = 0; s < kExplSubAreas; ++s) g.liveOperator().world.subCleared[0][s] = true;
      CHECK(g.operatorRecord().world.areaBossReady(0));
      enterStoryLadder(g);
      g.onButton(press(Button::B));                 // drill into area 0
      g.onButton(press(Button::B));                 // AREA BOSS
      CHECK(g.nav() == Game::Nav::Combat); }

    // TOP level cycles whole AREAS (not subs): clear area 0 so area 1 opens; A steps from
    // the area-0 header to the area-1 header (a whole area), and drilling+arming lands in
    // area 1. Proving A skipped area 0's five sub-rows.
    { Game g{StartMode::Hatched, "bruinforce"};
      g.liveOperator().world.sectorCleared[0] = true;  // area 0 cleared → area 1 now open
      enterStoryLadder(g);
      g.onButton(press(Button::A));                 // STORY: area-0 header → area-1 header
      g.onButton(press(Button::B));                 // drill into area 1
      g.onButton(press(Button::B));                 // arm area 1's first sub
      CHECK(g.exploreWalk().active && g.exploreWalk().sector == 1 && g.exploreWalk().sub == 0); }

    // C walks back out ONE LEVEL at a time, and there are three: inside an area it pops
    // to STORY's area list, then to the ACTIVITY PICKER, and only then out of EXPL. It
    // lands back on the category it left, so the way out is the way in reversed.
    { Game g{StartMode::Hatched, "bruinforce"};
      enterStoryLadder(g);
      g.onButton(press(Button::B));                 // drill into area 0
      tapC(g);                 // C → back to STORY's area list
      CHECK(g.nav() == Game::Nav::Submenu);         // still in EXPL, not the carousel
      tapC(g);                 // C → the activity picker, parked on STORY
      CHECK(g.nav() == Game::Nav::Submenu);
      CHECK(g.explScreen().row() == explCatRow(ExplCat::Story));
      tapC(g);                 // C at the picker → leave EXPL
      CHECK(g.nav() == Game::Nav::Cursor); }

    // Opening EXPL while explore-mode is RUNNING RESUMES where the pet is: already
    // drilled into the armed area, cursor already on the armed sub-area. Checking or
    // changing the current walk is why the list gets opened mid-run, so it costs no
    // presses: a single B acts on that sub (re-arms it) rather than drilling anywhere.
    { Game g{StartMode::Hatched, "bruinforce"};
      g.startExplore(0, 3);
      enterSubmenuId(g, SubmenuId::Expl);
      g.onButton(press(Button::B));
      CHECK(g.nav() == Game::Nav::Idle);            // acted, not drilled
      CHECK(g.exploreWalk().active && g.exploreWalk().sector == 0 && g.exploreWalk().sub == 3); }

    // A CLEARED area's gauntlet stays re-runnable, the way a cleared sub-area stays
    // re-farmable: inside the area, B on its boss row starts the 5-round gauntlet again.
    { Game g{StartMode::Hatched, "bruinforce"};
      markEveryStoryRead(g);
      for (int s = 0; s < kExplSubAreas; ++s) g.liveOperator().world.subCleared[0][s] = true;
      g.liveOperator().world.sectorCleared[0] = true;
      enterStoryLadder(g);
      g.onButton(press(Button::B));                 // drill into the cleared area 0
      g.onButton(press(Button::B));                 // B on its boss row → RERUN
      CHECK(g.nav() == Game::Nav::Combat); }

    // The explore-control overlay is a CURSOR LIST: the A+C chord opens it, and from
    // there plain A/B/C drive it. The chord is the way in and never a navigation key
    // inside the screen it opened. It opens on the first action, A walks the rows, B
    // does the focused one, C backs out with the walk still running.
    { Game g{StartMode::Hatched, "bruinforce"};
      g.startExplore(0, 0);
      CHECK(g.operatorRecord().autoProgress);                      // defaults ON
      g.onButton(chordAC());                        // habitat → the overlay, on PING
      CHECK(g.nav() == Game::Nav::ExploreControl);
      g.onButton(press(Button::A));                 // → WARP
      g.onButton(press(Button::A));                 // → AUTO-PROGRESS
      g.onButton(press(Button::B));                 // opt out
      CHECK(!g.operatorRecord().autoProgress);
      CHECK(g.nav() == Game::Nav::ExploreControl);  // a MODE leaves the list open
      g.onButton(press(Button::B));
      CHECK(g.operatorRecord().autoProgress);                      // and toggles back on
      tapC(g);                 // C backs out, walk untouched
      CHECK(g.nav() == Game::Nav::Idle && g.exploreWalk().active); }

    // AUTO is the player's preference, so it outlives the walk and the session.
    { MemSaveStore store;
      Game g{StartMode::Hatched, "bruinforce", &store};
      setAutoProgress(g, false);
      g.saveNow();
      Game r{StartMode::FreshHatch, "bruinforce", &store};
      CHECK(!r.operatorRecord().autoProgress); }

    // STOP EXPLORE is a row and C only backs out, so leaving the overlay never cancels
    // the walk by accident.
    { Game g{StartMode::Hatched, "bruinforce"};
      g.startExplore(0, 0);
      stopExplore(g);
      CHECK(!g.exploreWalk().active && g.nav() == Game::Nav::Idle); }

    // The DeepWeb dive resumes inside ENDLESS instead (its row lives in that category,
    // not in any area), so a running dive opens straight onto its own row and one B
    // re-arms it.
    { Game g{StartMode::Hatched, "bruinforce"};
      for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
      g.startEndlessZone(kDeepWebZone);
      enterSubmenuId(g, SubmenuId::Expl);
      g.onButton(press(Button::B));
      CHECK(g.nav() == Game::Nav::GearPrep);
      tapB(g);                                    // DIVE NOW
      CHECK(g.nav() == Game::Nav::Idle);
      CHECK(g.exploreWalk().active && g.exploreWalk().sector == kDeepWebSector); }
}

// the DEEPWEB DIVE endless zone: unlocked only by clearing every area,
// arms an endless explore mode on kDeepWebSector, and scales the wild enemy to the
// PET's level (parity → full base XP forever; no boss ladder).
// THE DARKWEB CRAWL: the terminal endless zone, reached through the portal at THE SILK
// LODE's ZERO DAY SHRINE. It shares the dive's walk and differs in the two things that
// make it the end of the map rather than a second farm: a harsher curve, and every fight
// running with the A+C picker scrambled.
void test_darkweb_crawl() {
    // (1) Its curve has NO foothold, which is the whole difference from the dive's at the
    //     shallow end: the pet that gets here cleared the ladder, and a flat stretch to
    //     stand on is what a farm gives you.
    {
        CombatEnemy d = wildMalbeast(3, 0), c = wildMalbeast(3, 0);
        applyEndlessScale(d, kDeepWebDive, 20, kDeepWebRampFreeDepth);
        applyEndlessScale(c, kDarkWebCrawl, 20, kDeepWebRampFreeDepth);
        CHECK(d.level == 20);                       // still inside the dive's foothold...
        CHECK(c.level > 20);                        // ...and the crawl never had one
        CHECK(wildWinXp(kWildWinXpReward, c.level, 20) > kWildWinXpReward);
        // ...and its kit is two picks from the dive's deep pool, the zone's own pair and
        // the creature's signature: a handful drawn from the pool, not the pool itself,
        // and inside the cap every wild kit is held to.
        CHECK(static_cast<int>(c.moveIds.size()) == 2 + 2 + 1);
        CHECK(static_cast<int>(c.moveIds.size()) <= kWildKitMax);
        CHECK(std::strcmp(c.moveIds.back(), c.signatureMoveId) == 0);
    }
    // (2) Unlock: CLEARING the area whose shrine holds the portal, and not one rung less.
    //     Keyed by id, so a spliced area cannot slide the gate onto its neighbour.
    {
        const int gate = areaIndexById(kDarkWebCrawl.unlockAreaId);
        CHECK(gate > 0);
        Game g{StartMode::Hatched, "bruinforce"};
        g.startEndlessZone(kDarkWebZone);
        CHECK(g.exploreWalk().zone() != &kDarkWebCrawl);                 // inert on a fresh save
        // REACHING it is not enough: the portal is behind that area's own boss.
        g.liveOperator().world.sectorCleared[gate - 1] = true;
        g.startEndlessZone(kDarkWebZone);
        CHECK(g.exploreWalk().zone() != &kDarkWebCrawl);
        g.liveOperator().world.sectorCleared[gate] = true;
        CHECK(g.operatorRecord().world.zoneOpen(kDarkWebZone));
        g.startEndlessZone(kDarkWebZone);
        CHECK(g.exploreWalk().zone() == &kDarkWebCrawl);
        CHECK(g.exploreWalk().active && g.exploreWalk().sector == kDarkWebSector);
        // its own zone, not the dive's
        CHECK(!g.exploreWalk().inDive() && g.exploreWalk().zone());
        // Its fights scramble the picker from the first turn to the last.
        for (int i = 0; i < 400 && g.nav() != Game::Nav::Combat; ++i) {
            if (g.nav() == Game::Nav::Idle) pingExplore(g);
            else g.onButton(press(Button::B));
        }
        CHECK(g.nav() == Game::Nav::Combat);
        CHECK(g.combat().player().scrambleTurns == kScrambleWholeFight);
        // How much of it reads is the letters this device has learned.
        const auto readable = [&](SigilSet known) {
            g.liveOperator().cant.sigils = known;
            g.onButton({Button::A, true, true});
            const ExploitPicker& p = g.combat().picker();
            int n = 0;
            for (int i = 0; i < p.rowCount(); ++i) n += p.legible(i);
            CHECK(p.isOpen() && (n == 0 || n == p.rowCount()));
            g.onButton(press(Button::C));
            return n;
        };
        CHECK(readable(0) == 0 && readable(~SigilSet{0}) > 0);
    }
    // (3) The two virtual sectors are distinct and both sit past every real area, so the
    //     `0 <= idx < kAreaCount` test that guards every ladder-indexed array still
    //     excludes them by construction.
    {
        CHECK(kDarkWebSector != kDeepWebSector);
        CHECK(kDeepWebSector >= kAreaCount && kDarkWebSector > kDeepWebSector);
        const AreaLootTable dw = areaWildLootTable(kDarkWebSector);
        CHECK(dw.rows && dw.count > 0);
        // The five unbuyable USBs sit here, off the dive's table: only the end of the map
        // sells the ability to overrule how a pet was raised.
        auto holds = [](AreaLootTable t, const char* id) {
            for (int i = 0; i < t.count; ++i)
                if (std::strcmp(t.rows[i].id, id) == 0) return true;
            return false;
        };
        CHECK(holds(dw, "sandbox_usb"));
        CHECK(!holds(areaWildLootTable(kDeepWebSector), "sandbox_usb"));
    }
    // (4) Its depth record is its OWN, survives a save round-trip, and does not borrow
    //     the dive's: one figure covering both would let the easier zone speak for the
    //     harder one.
    {
        Game g{StartMode::Hatched, "bruinforce"};
        CHECK(g.livePet().bestDepth[kDarkWebZone] == 0);
        g.livePet().bestDepth[kDeepWebZone] = 40;
        CHECK(g.livePet().bestDepth[kDarkWebZone] == 0);  // the dive's record is not the crawl's
    }
    // (5) What it PAYS, which is the other half of being the end of the map. The crawl
    //     opens four areas past the dive to a pet whose next level costs the most it ever
    //     will, and its runs are a third as long, so a payout merely EQUAL to the dive's
    //     is a payout the zone loses on, and neither ledger may be that.
    {
        // XP: one shared level-difference curve, and the BASE it scales is the zone's own
        // (kDarkWebXpPct). Every other sector pays the flat base.
        CHECK(Game::wildWinXpBase(0) == kWildWinXpReward);
        CHECK(Game::wildWinXpBase(kDeepWebSector) == kWildWinXpReward);
        CHECK(Game::wildWinXpBase(kDarkWebSector) == kWildWinXpReward * kDarkWebXpPct / 100);
        // The lead is a MULTIPLE and not a nudge: the pet down here is paying a geometric
        // level cost the dive's arrival never sees, so a crawl win that merely edged a dive
        // win would be the bug this figure answers.
        CHECK(Game::wildWinXpBase(kDarkWebSector) > 4 * kWildWinXpReward);
        // ...so the same win at the same depth is worth strictly more down here, at the
        // shallow end where the dive's foothold still holds it at parity and at the deep
        // end where both curves have long since flattened.
        for (const int depth : {0, 8, 64}) {
            CombatEnemy d = wildMalbeast(3, 0), c = wildMalbeast(3, 0);
            applyEndlessScale(d, kDeepWebDive, 45, depth);
            applyEndlessScale(c, kDarkWebCrawl, 45, depth);
            CHECK(wildWinXp(Game::wildWinXpBase(kDarkWebSector), c.level, 45) >
                  wildWinXp(Game::wildWinXpBase(kDeepWebSector), d.level, 45));
        }
        // Bits: the same curve shape the dive's depth ramp has, on the crawl's own
        // steeper rate and higher ceiling, and actually applied, which is what a zone
        // whose constants exist but reach no payout would look identical to.
        CHECK(endlessBitsPct(kDarkWebCrawl, 0) == 100);               // a fresh crawl: unchanged
        CHECK(endlessBitsPct(kDarkWebCrawl, -9) == 100);              // clamps at 0
        // log2(8)=3
        CHECK(endlessBitsPct(kDarkWebCrawl, 7) == 100 + 3 * kDarkWebDepthBitsPctPerLog2);
        CHECK(endlessBitsPct(kDarkWebCrawl, 1 << 30) == kDarkWebDepthBitsMaxPct);   // ceiling holds
        CHECK(endlessBitsPct(kDarkWebCrawl, 7) > endlessBitsPct(kDeepWebDive, 7));
    }
}

void test_deepweb_dive() {
    // (1) The pure scaler: enemy level = pet level (parity, so wildWinXp pays the FULL
    //     base forever), and a BUDGET of points spent at random across the same four
    //     stats a pet levels, not the old fixed Health+speed split. The budget is what
    //     is pinned here; where any one roll puts it is the feature.
    {
        CombatEnemy e = wildMalbeast(3, 0);
        applyEndlessScale(e, kDeepWebDive, 10);
        CHECK(e.level == 10 + kDeepWebEnemyLevelOffset);
        CHECK(wildWinXp(kWildWinXpReward, e.level, 10) == kWildWinXpReward);   // parity
        CombatEnemy e2 = wildMalbeast(3, 0);
        applyEndlessScale(e2, kDeepWebDive, -5);                    // petLevel clamps at 0
        CHECK(e2.level == 0 + kDeepWebEnemyLevelOffset);
    }
    // (1a) The spread spends the whole budget and no more, and POWER is in the hat:
    //      the flat-offence hole that let a stacked wall chip a depth-500 enemy forever.
    {
        const CombatEnemy base = wildMalbeast(3, 0);
        int sawPower = 0, sawDef = 0, sawSpeed = 0, sawHealth = 0;
        for (uint32_t seed = 1; seed <= 40; ++seed) {
            CombatEnemy e = wildMalbeast(3, 0);
            // budget = 12: the pet's SURPLUS over kEndlessParLevel, at depth 0.
            applyEndlessScale(e, kDeepWebDive, kEndlessParLevel + 12, 0, seed);
            const int pPts = (e.powerMultPct - base.powerMultPct) / kLevelPowerPctPerPoint;
            const int sPts = (e.speed - base.speed) / kLevelSpeedPerPoint;
            const int hPts = (e.maxHealth - base.maxHealth) / kDeepWebHealthPerLevel;
            CHECK(pPts >= 0 && sPts >= 0 && hPts >= 0);
            CHECK(pPts + sPts + hPts <= 12);          // the rest went to Defence
            CHECK(e.defense - base.defense ==
                  levelDefenseRating(12 - pPts - sPts - hPts));   // at the pet's own rate
            if (pPts > 0) ++sawPower;
            if (e.defense > 0) ++sawDef;
            if (sPts > 0) ++sawSpeed;
            if (hPts > 0) ++sawHealth;
        }
        // Every stat is reachable: a spread that never rolls Power would be the old bug
        // wearing a new shape, and one that never rolls Defence is a claim the dive makes
        // to the player that it doesn't keep.
        CHECK(sawPower > 0 && sawDef > 0 && sawSpeed > 0 && sawHealth > 0);
    }
    // (1a2) PAR: the budget answers the pet's surplus over kEndlessParLevel and nothing
    //       below it, which is what stops the arriving pet meeting an endgame body with a
    //       full level of points on top of it. At or under par, depth 0 is the bare roll.
    {
        const CombatEnemy base = wildMalbeast(3, 0);
        for (int lv : {0, kEndlessParLevel / 2, kEndlessParLevel}) {
            CombatEnemy e = wildMalbeast(3, 0);
            applyEndlessScale(e, kDeepWebDive, lv, 0, 99u);
            CHECK(e.maxHealth == base.maxHealth && e.powerMultPct == base.powerMultPct);
            CHECK(e.speed == base.speed && e.defense == base.defense);
        }
        CombatEnemy over = wildMalbeast(3, 0);
        applyEndlessScale(over, kDeepWebDive, kEndlessParLevel + 20, 0, 99u);
        CHECK(over.maxHealth + over.powerMultPct + over.speed + over.defense >
              base.maxHealth + base.powerMultPct + base.speed + base.defense);
    }
    // (1b) Same seed, same enemy: the dive rolls like every other roll in the engine.
    {
        CombatEnemy a = wildMalbeast(3, 0), b = wildMalbeast(3, 0);
        applyEndlessScale(a, kDeepWebDive, 9, 40, 12345u);
        applyEndlessScale(b, kDeepWebDive, 9, 40, 12345u);
        CHECK(a.powerMultPct == b.powerMultPct && a.maxHealth == b.maxHealth);
        CHECK(a.speed == b.speed && a.defense == b.defense);
        CHECK(a.moveIds.size() == b.moveIds.size());
    }
    // (1c) DEPTH keeps paying after the log ramp flattens. The linear term is the one
    //      that ends a run: a dive is meant to become unwinnable, not merely slow.
    {
        auto spend = [](int depth) {
            const CombatEnemy base = wildMalbeast(3, 0);
            long long total = 0;
            for (uint32_t seed = 1; seed <= 16; ++seed) {
                CombatEnemy e = wildMalbeast(3, 0);
                applyEndlessScale(e, kDeepWebDive, 10, depth, seed);
                total += (e.powerMultPct - base.powerMultPct) / kLevelPowerPctPerPoint;
                total += (e.speed - base.speed) / kLevelSpeedPerPoint;
                total += (e.maxHealth - base.maxHealth) / kDeepWebHealthPerLevel;
            }
            return total;
        };
        // 1024 and 2048 sit in the SAME log bracket pair but differ by 128 linear points,
        // so this fails the moment the budget goes back to being purely logarithmic.
        CHECK(spend(2048) > spend(1024));
        CHECK(spend(1024) > spend(64));
    }
    // (1b) Depth ramp: past the FOOTHOLD a deep win-streak folds in as a logarithmic
    //      bonus effective level, so the enemy outlevels the pet and wildWinXp pays a
    //      bonus. Inside the foothold the fight stays flat parity however deep it is,
    //      which is what makes a shallow dive somewhere an arriving pet can stand.
    {
        CombatEnemy e = wildMalbeast(3, 0);
        applyEndlessScale(e, kDeepWebDive, 10, 0);
        CHECK(e.level == 10);                          // depth=0 -> unchanged parity
        // Anywhere inside the foothold is the SAME fight as depth 0: the property the
        // whole window exists for, so it is asserted at its far edge rather than near it.
        CombatEnemy eF = wildMalbeast(3, 0);
        applyEndlessScale(eF, kDeepWebDive, 10, kDeepWebRampFreeDepth);
        CHECK(eF.level == 10);
        CHECK(wildWinXp(kWildWinXpReward, eF.level, 10) == kWildWinXpReward);
        // ...and the same fight in its STATS too, not only in its level: the linear
        // points term rides rampDepth like everything else, so the foothold covers the
        // whole ramp rather than quietly spending points inside it.
        CombatEnemy e0 = wildMalbeast(3, 0), eEdge = wildMalbeast(3, 0);
        applyEndlessScale(e0, kDeepWebDive, kEndlessParLevel + 20, 0, 4242u);
        applyEndlessScale(eEdge, kDeepWebDive, kEndlessParLevel + 20, kDeepWebRampFreeDepth, 4242u);
        CHECK(e0.maxHealth == eEdge.maxHealth && e0.powerMultPct == eEdge.powerMultPct);
        CHECK(e0.speed == eEdge.speed && e0.defense == eEdge.defense);
        // ...and one win past it the ramp is running again, on rampDepth rather than on
        // raw depth: depth = free + 7 means floorLog2(7 - 0 + 1) = 3.
        CombatEnemy e3 = wildMalbeast(3, 0);
        applyEndlessScale(e3, kDeepWebDive, 10, kDeepWebRampFreeDepth + 7);
        CHECK(e3.level == 10 + 3 * kDeepWebDepthLevelPerLog2);
        CHECK(wildWinXp(kWildWinXpReward, e3.level, 10) > kWildWinXpReward);  // punches up
        CombatEnemy e4 = wildMalbeast(3, 0);
        applyEndlessScale(e4, kDeepWebDive, 10, -3);                  // depth clamps at 0
        CHECK(e4.level == 10);
    }
    // (1d) The KIT by depth, and the gate that keeps a boss the first place its move is
    //      ever seen. Below kDeepWebBossMoveDepth the dive may only hand back the shared
    //      pool; at and past it, the deep pool takes over.
    {
        ContentRegistry reg = ContentRegistry::embedded();
        auto isBossMove = [&](const char* id) {
            for (int a = 0; a < kExplSectors; ++a) {
                if (area(a).areaBossMoveId &&
                    std::strcmp(area(a).areaBossMoveId, id) == 0) return true;
                for (int s = 0; s < kExplSubAreas; ++s)
                    for (const char* t : area(a).subBosses[s].teaches)
                        if (t && std::strcmp(t, id) == 0) return true;
            }
            return false;
        };
        int deepBossHits = 0;
        for (uint32_t seed = 1; seed <= 30; ++seed) {
            for (int depth : {0, 1, 15, 63, 200, kDeepWebBossMoveDepth - 1}) {
                for (const char* id : deepWebMoveIds(depth, seed)) {
                    CHECK(reg.move(id) != nullptr);   // every rung id must resolve
                    CHECK(!isBossMove(id));           // ...and none may be a boss's
                }
            }
            for (const char* id : deepWebMoveIds(kDeepWebBossMoveDepth + 40, seed)) {
                CHECK(reg.move(id) != nullptr);
                if (isBossMove(id)) ++deepBossHits;
            }
        }
        CHECK(deepBossHits > 0);                      // the deep pool really is the bosses'
        // Two distinct moves, never the same one twice wearing two hats.
        for (uint32_t seed = 1; seed <= 20; ++seed) {
            const std::vector<const char*> k = deepWebMoveIds(500, seed);
            CHECK(k.size() == 2);
            CHECK(std::strcmp(k[0], k[1]) != 0);
        }
    }
    // (1c) Depth ramp, Bits half: mirrors the same logarithmic curve onto the Bits
    //      payout pct, since diffPips-keyed Bits don't move with the level bonus above.
    {
        CHECK(endlessBitsPct(kDeepWebDive, 0) == 100);              // fresh dive: unchanged
        CHECK(endlessBitsPct(kDeepWebDive, -9) == 100);              // clamps at 0
        // log2(8)=3
        CHECK(endlessBitsPct(kDeepWebDive, 7) == 100 + 3 * kDeepWebDepthBitsPctPerLog2);
        CHECK(endlessBitsPct(kDeepWebDive, 1 << 30) == kDeepWebDepthBitsMaxPct);  // ceiling holds
    }
    // (2) Unlock gating: the dive opens when the ladder REACHES kDeepWebDive.unlockAreaId, and
    //     startEndlessZone is inert before that. The point of the named rung is that the
    //     answer does not move when the ladder grows, so the interesting assertions are
    //     the two boundaries either side of it rather than the "all cleared" end state.
    {
        const int gate = areaIndexById(kDeepWebDive.unlockAreaId);
        CHECK(gate > 0);            // a gate at rung 0 would mean "always open"
        Game g{StartMode::Hatched, "bruinforce"};
        g.startEndlessZone(kDeepWebZone);
        CHECK(!g.exploreWalk().inDive());  // inert on a fresh save
        // One rung SHORT of the gate: still locked. This is what fails if the gate ever
        // silently slides, including by an area being spliced in above it.
        for (int a = 0; a + 2 < gate; ++a) g.liveOperator().world.sectorCleared[a] = true;
        g.startEndlessZone(kDeepWebZone);
        CHECK(!g.exploreWalk().inDive());
        // Clearing the rung BEFORE the gate opens the gate's area, and with it the dive.
        g.liveOperator().world.sectorCleared[gate - 1] = true;
        CHECK(g.operatorRecord().world.zoneOpen(kDeepWebZone));
        // ...and emphatically without beating the game: the rung past the gate is still
        // unbeaten, which under the old gate was the whole of what kept the zone shut.
        CHECK(!g.operatorRecord().world.areaCleared(kExplSectors - 1));
        g.startEndlessZone(kDeepWebZone);
        CHECK(g.exploreWalk().inDive());
        CHECK(g.exploreWalk().active && g.exploreWalk().sector == kDeepWebSector);
    }
    // (2a) ...and it STAYS open as the ladder grows. The old gate walked every rung, so
    //      each area added re-locked the zone for every save that had it; this is the
    //      regression test for that, expressed as "a deeper area being unbeaten is not an
    //      answer to whether the dive is open".
    {
        Game g{StartMode::Hatched, "bruinforce"};
        const int gate = areaIndexById(kDeepWebDive.unlockAreaId);
        g.liveOperator().world.sectorCleared[gate - 1] = true;
        CHECK(g.operatorRecord().world.zoneOpen(kDeepWebZone));
        for (int a = gate; a < kExplSectors; ++a) {
            g.liveOperator().world.sectorCleared[a] = false;
            CHECK(g.operatorRecord().world.zoneOpen(kDeepWebZone));
        }
    }
    // (3) In-game scaling: a dive encounter stamps the enemy at the pet's level (parity),
    //     so a high-level pet still meets a level-matched foe (full-XP endless grind).
    {
        Game g{StartMode::Hatched, "bruinforce"};
        for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
        g.addCombatXp(600000);                  // level the pet up high
        const int L = g.petRecord().level;
        CHECK(L > 3);
        g.startEndlessZone(kDeepWebZone);
        uint32_t t = 0; int guard = 0;
        while (g.nav() != Game::Nav::Combat && guard++ < 400) {
            switch (g.nav()) {
                case Game::Nav::Idle:
                    if (g.exploreWalk().inDive()) pingExplore(g); else guard = 400; break;
                case Game::Nav::Wifi: g.onButton(press(Button::B)); break;
                case Game::Nav::Shop: tapC(g); break;
                case Game::Nav::ModShop: tapC(g); break;
                default: tapC(g); break;
            }
            (void)t;
        }
        CHECK(g.nav() == Game::Nav::Combat);          // a wild dive fight started
        CHECK(g.combat().enemy().level == L + kDeepWebEnemyLevelOffset);  // scaled to pet
    }
    // (4) The Deep-Learning buff is armed on the pet for the dive AFTER it, and the dive
    //     takes it over as it starts: resetting it on the way in would mean it never
    //     once applied. The dive's arming ends with the dive.
    {
        Game g{StartMode::Hatched, "bruinforce"};
        for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
        CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 1);  // nothing armed

        g.inventory().add("deep_learning_core", 1);
        useItem(g, "deep_learning_core");
        // armed, before the dive
        CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 4);

        g.startEndlessZone(kDeepWebZone);
        CHECK(g.exploreWalk().inDive());
        CHECK(g.exploreWalk().arming.depthMultiplier == 4);                    // the dive has it
        // ...and the pet doesn't
        CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 1);

        // Stopping the dive ends it.
        stopExplore(g);
        CHECK(!g.exploreWalk().inDive());
        CHECK(g.exploreWalk().arming.depthMultiplier == 1);
        CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 1);
    }
    // (4b) A Module used MID-dive applies to that dive at once, and is gone with it.
    {
        Game g{StartMode::Hatched, "bruinforce"};
        for (int a = 0; a < kExplSectors; ++a) g.liveOperator().world.sectorCleared[a] = true;
        g.startEndlessZone(kDeepWebZone);
        g.inventory().add("deep_learning_module", 1);
        useItem(g, "deep_learning_module");
        CHECK(g.exploreWalk().arming.depthMultiplier == 2);
        CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 1);
        stopExplore(g);
        CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 1);
    }
    // (5) A SECTOR walk is not a dive: arming the buff and then taking an ordinary
    //     walk must not eat it, because the multiplier only ever applies on
    //     kDeepWebSector (ExploreWalk::win).
    {
        Game g{StartMode::Hatched, "bruinforce"};
        g.inventory().add("deep_learning_module", 1);
        useItem(g, "deep_learning_module");
        CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 2);

        g.startExplore(0, 0);
        CHECK(g.exploreWalk().active && !g.exploreWalk().inDive());
        // survives entering a walk
        CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 2);
        stopExplore(g);
        // ...and leaving one
        CHECK(g.petRecord().armed.gear[kDeepWebZone].next.depthMultiplier == 2);
    }
}

// Combat::begin's Opener::Enemy override:
// even a much faster player is forced to act second, independent of speed.
void test_combat_force_enemy_first() {
    ContentRegistry r = ContentRegistry::embedded();
    MoveLoadout mv = MoveLoadout::starting();
    ModSlots md = ModSlots::starting();
    const CreatureDef* pet = r.creature("paypup");
    CHECK(pet != nullptr);
    Combatant p = makePlayerCombatant(r, *pet, mv, md);
    p.speed = 999;                                        // would normally act first
    Combatant e = makeEnemyCombatant(r, wildMalbeast(1));
    Combat c;
    c.begin(p, e, {Combat::Stakes::Live, 4242, Combat::Opener::Enemy});
    CHECK(!c.playerActsFirst());
    CHECK(!c.playerTurnNext());
}

// A held Sinkhole Trap auto-bypasses a wild encounter in the hands-off auto mode
// the wild is converted into an XP lump and the trap consumed: no fight,
// straight back to the idle habitat. A bounded search steps
// explore until a wild is typed (observed as the trap being spent), dismissing any
// other event along the way. (An awakened-guardian Wi-Fi fight still fights: the
// sinkhole only bypasses the explore-table wild.)
void test_encounter_sinkhole_bypass() {
    Game g{StartMode::Hatched};
    g.inventory().add("sinkhole_trap", 1);
    const int xp0 = g.petRecord().xp;
    enterWalk(g);
    uint32_t t = 0;
    bool bypassed = false;
    for (int i = 0; i < 400 && !bypassed; ++i) {
        switch (g.nav()) {
            case Game::Nav::Idle:
                if (g.exploreWalk().active) pingExplore(g); else enterWalk(g);
                break;
            case Game::Nav::Wifi: g.onButton(press(Button::B)); break;
            case Game::Nav::Shop: tapC(g); break;
            case Game::Nav::ModShop: tapC(g); break;
            case Game::Nav::Combat:
                for (int j = 0; j < 400 &&
                        g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
                    g.tick(t += kHeartbeatMs);
                g.onButton(press(Button::B));
                break;
            default: g.onButton(press(Button::B)); break;
        }
        if (g.inventory().count("sinkhole_trap") == 0) bypassed = true;
    }
    CHECK(bypassed);                                      // the wild auto-bypassed
    CHECK(g.nav() == Game::Nav::Idle);                    // no fight, back to the habitat
    CHECK(g.petRecord().xp ==                                 // converted to an XP lump
          xp0 + ContentRegistry::embedded().item("sinkhole_trap")->preEncounterXp);
    CHECK(g.inventory().count("sinkhole_trap") == 0);     // trap consumed
    CHECK(std::strstr(g.exploreWalk().flavor, "Sinkhole Trap +"));  // named by the item spent
}

// SINKHOLES on the explore overlay decides whether a held trap is spent. Switched off,
// the walk fights its wilds and the trap stays in the bag for a wild worth skipping;
// the switch is the player's, so it outlives the session like AUTO.
void test_sinkhole_switch_keeps_traps() {
    MemSaveStore store;
    {
        Game g{StartMode::Hatched, "bruinforce", &store};
        g.inventory().add("sinkhole_trap", 1);
        CHECK(g.operatorRecord().useEncounterBypass);  // defaults ON: earlier builds spent it
        g.startExplore(0, 0);
        g.onButton(chordAC());                            // habitat -> the overlay, on PING
        for (int i = 0; i < static_cast<int>(ExploreControlRow::Sinkhole); ++i) {
            g.onButton(press(Button::A));
            g.onButton(lift(Button::A));
        }
        g.onButton(press(Button::B));                     // switch it off
        CHECK(!g.operatorRecord().useEncounterBypass);
        CHECK(g.nav() == Game::Nav::ExploreControl);      // a mode leaves the list open
        tapC(g);
        uint32_t t = 0;
        bool fought = false;
        for (int i = 0; i < 400 && !fought; ++i) {
            switch (g.nav()) {
                case Game::Nav::Idle:
                    if (g.exploreWalk().active) pingExplore(g); else g.startExplore(0, 0);
                    break;
                case Game::Nav::Combat:
                    fought = true;
                    for (int j = 0; j < 400 &&
                            g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
                        g.tick(t += kHeartbeatMs);
                    g.onButton(press(Button::B));
                    break;
                case Game::Nav::Shop:
                case Game::Nav::ModShop: tapC(g); break;
                default: g.onButton(press(Button::B)); break;
            }
        }
        CHECK(fought);                                    // the wild was fought...
        CHECK(g.inventory().count("sinkhole_trap") == 1); // ...and the trap kept
        g.saveNow();
    }
    Game r{StartMode::FreshHatch, "bruinforce", &store};
    CHECK(!r.operatorRecord().useEncounterBypass);  // the switch survives a reboot
}

// Regression: resolveSinkhole() persists immediately, like every other XP grant
// (finishCombat/finishBossRound). It's the one XP source that bypasses combat
// entirely, so nothing else forces a flush. Before the fix it only markSaveDirty()'d,
// so an XP/level gain (and the trap's consumption) could vanish on a reboot that lands
// before the next debounced autosave.
void test_sinkhole_xp_persists_immediately() {
    MemSaveStore store;
    int xp = 0, lvl = 0;
    {
        Game g{StartMode::Hatched, "paypup", &store};
        g.inventory().add("sinkhole_trap", 1);
        enterWalk(g);
        uint32_t t = 0;
        bool bypassed = false;
        for (int i = 0; i < 400 && !bypassed; ++i) {
            switch (g.nav()) {
                case Game::Nav::Idle:
                    if (g.exploreWalk().active) pingExplore(g); else enterWalk(g);
                    break;
                case Game::Nav::Wifi: g.onButton(press(Button::B)); break;
                case Game::Nav::Shop: tapC(g); break;
                case Game::Nav::ModShop: tapC(g); break;
                case Game::Nav::Combat:
                    for (int j = 0; j < 400 &&
                            g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
                        g.tick(t += kHeartbeatMs);
                    g.onButton(press(Button::B));
                    break;
                default: g.onButton(press(Button::B)); break;
            }
            if (g.inventory().count("sinkhole_trap") == 0) bypassed = true;
        }
        CHECK(bypassed);
        xp = g.petRecord().xp;
        lvl = g.petRecord().level;
        // No tick() here: a real reboot moments after the item resolves would land
        // well inside the kSaveAutosaveMs debounce window, so nothing else must be
        // relied on to flush this XP grant to the store.
    }
    Game g{StartMode::Hatched, "paypup", &store};
    CHECK(g.petRecord().xp == xp);
    CHECK(g.petRecord().level == lvl);
}

// ===========================================================================
// The Wi-Fi network explore event: a self-contained
// typed event alongside Quiet/Loot/Wild that rolls one of 4 sub-outcomes
// (sleeping guardian -> loot, awakened guardian -> wild combat, open cache ->
// loot, friendly visit -> a v1 generic ally-buff substitute for the doc-07
// Met-Pets Roster) and a lifetime networks-seen counter (dedup'd,.
// The seed for Hacker Rank, not yet consumed this milestone).
// ===========================================================================

// A walk goes on under a FAILING pet, so the plate counting it down has to land below the
// readout the walk keeps in the same corner.
void test_failing_plate_clears_the_explore_readout() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    g.setWalkFlavor("FOUND DYNO NUGGETS");
    g.model().setCareMistakes(kCareDying);
    CHECK(g.petRecord().failingLeftMs() >= 0);
    CHECK(g.exploreStatusLines() == 3);
    Framebuffer fb(kActiveW, kActiveH);
    g.render(fb);
    // The plate's head is the one line in HOT, so its rows say where the plate landed.
    int top = -1;
    for (int y = kLivingTop; y < kLivingBottom && top < 0; ++y) {
        int hot = 0;
        for (int x = 0; x < kActiveW; ++x) hot += fb.get(x, y) == palColor(Pal::HOT);
        if (hot >= 10) top = y;
    }
    CHECK(top >= g.habitatStatusTop());
}

// The explore-mode flavor line is the walk's only running commentary: what the last
// step gave you and, when that matters, where it went. It sits in a fixed column in the
// idle habitat's top-left corner (game_render.cpp's kExploreStatusW), and it is the one
// piece of copy on the device composed from an ITEM NAME at runtime: "Uncommon Cache"
// is four characters wider than "Rare Cache", and that was the difference between a
// line that fit and a line whose tail (the half naming the screen to go to) was gone.
//
// It wraps to two lines now, so the ceiling is two, not one. Held here rather than left
// to the renderer because the third line would run into the achievement plate, and the
// buffer would truncate before the wrap ever saw the string.
void test_explore_flavor_lines_fit() {
    // game_render.cpp's own column, and the buffer the resolvers compose into.
    constexpr int kCol = kActiveW - 16;
    constexpr int kMaxLines = 2;
    constexpr size_t kBuf = 48;      // ExploreWalk::flavor
    const ContentRegistry reg = ContentRegistry::embedded();

    char line[kBuf];
    auto fits = [&]() {
        // A composed line that filled the buffer was cut before it was ever measured.
        return std::strlen(line) < kBuf - 1 && textWrapLines(line, kCol) <= kMaxLines;
    };

    // The resolvers that name an item: a Sealed Cache find, a warp-key find and an
    // encounter bypass. Swept over every row that can actually drop or be spent, so a
    // new one is measured by adding the row rather than by remembering to come back here.
    for (const ItemDef* d : reg.allItems()) {
        if (d->use == ItemDef::Use::OpenContainer && d->cache.findWeight > 0) {
            std::snprintf(line, sizeof(line), "%s - OPEN IN VAULT (A+C)", d->displayName);
            CHECK(fits());
        }
        if (d->walkWarp != ItemDef::WalkWarp::None) {
            std::snprintf(line, sizeof(line), "%s - SHORTCUT (A+C)", d->displayName);
            CHECK(fits());
        }
        if (d->preEncounterXp > 0) {
            std::snprintf(line, sizeof(line), "%s +%d XP", d->displayName, 99999);
            CHECK(fits());
        }
    }

    // The rest are format strings over numbers. Each is given the widest number it can
    // carry rather than a typical one: a three-digit Frag shed or Bits payout is the
    // case that overruns, and the one nobody reproduces by hand.
    std::snprintf(line, sizeof(line), "RESTED & RESTORED (-%d FRAG)", 100);
    CHECK(fits());
    std::snprintf(line, sizeof(line), "+%d BITS + ITEM", 99999);
    CHECK(fits());
    std::snprintf(line, sizeof(line), "+%d BITS", 99999);
    CHECK(fits());
    std::snprintf(line, sizeof(line), "RANK UP R%d +%dB", 999, 99999);
    CHECK(fits());
    std::snprintf(line, sizeof(line), "ALLY BUFF X%d", 99);
    CHECK(fits());
    for (const char* s : {"GOT AWAY", "LEFT THE SHOP", "TOO FRAGMENTED - DEFRAG"}) {
        std::snprintf(line, sizeof(line), "%s", s);
        CHECK(fits());
    }
}

// Back to the idle habitat from whatever full-screen event a step landed on, the same
// way test_explore_every_step_is_an_event clears one. BOUNDED: a gate that cannot get
// back to Idle must fail saying so, not spin.
static void clearExploreEvent(Game& g, uint32_t& t) {
    for (int i = 0; i < 200 && g.nav() != Game::Nav::Idle; ++i) {
        switch (g.nav()) {
            case Game::Nav::Shop:      tapC(g); break;
            case Game::Nav::ModShop:   tapC(g); break;
            case Game::Nav::Combat:
                for (int j = 0; j < 400 &&
                        g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
                    g.tick(t += kHeartbeatMs);
                g.onButton(press(Button::B));
                break;
            default: g.onButton(press(Button::B)); break;
        }
    }
}

// Steps are tallied for the LIFETIME of the device as well as for the run. The two
// counters answer different questions; ExploreWalk::steps is "how far into this walk",
// Operator::lifetimeSteps is what the STEPS ladder is scored against, so the run counter
// resetting at the top of a walk must not take the lifetime one with it.
void test_lifetime_steps_accumulate() {
    Game g{StartMode::Hatched};
    enterWalk(g);
    const uint32_t start = g.operatorRecord().lifetimeSteps;
    uint32_t t = 0;
    int stepped = 0;
    for (int i = 0; i < 12; ++i) {
        clearExploreEvent(g, t);
        CHECK(g.nav() == Game::Nav::Idle);
        const uint32_t before = g.operatorRecord().lifetimeSteps;
        pingExplore(g);
        ++stepped;
        CHECK(g.operatorRecord().lifetimeSteps == before + 1);          // one step, one tally
    }
    CHECK(g.operatorRecord().lifetimeSteps == start + static_cast<uint32_t>(stepped));

    // Arming a fresh sub-area zeroes the RUN counter and leaves the lifetime tally
    // where it was: the whole reason the two are separate fields.
    clearExploreEvent(g, t);
    CHECK(g.nav() == Game::Nav::Idle);
    const uint32_t lifetime = g.operatorRecord().lifetimeSteps;
    CHECK(g.exploreWalk().steps > 0);
    enterWalk(g);
    CHECK(g.exploreWalk().steps == 0);
    CHECK(g.operatorRecord().lifetimeSteps == lifetime);
}

// The STEPS ladder reads that lifetime tally (AchSeries::StepsWalked), which is what
// makes its rungs reachable at all and what the 'Pedia's progress rail draws.
void test_steps_achievement_tracks_the_walk() {
    Game g{StartMode::Hatched};
    const AchievementDef* legwork = achievementById("STEPS_1K");
    CHECK(legwork != nullptr);
    CHECK(legwork->goal == 1000);
    CHECK(g.achValue(*legwork) == 0);                    // nothing walked yet

    enterWalk(g);
    uint32_t t = 0;
    for (int i = 0; i < 12; ++i) {
        clearExploreEvent(g, t);
        if (g.nav() != Game::Nav::Idle) break;
        pingExplore(g);
    }
    // The series reads the counter directly, so the rail a player sees is the walk.
    CHECK(g.achValue(*legwork) > 0);
    CHECK(g.achValue(*legwork) == static_cast<int>(g.operatorRecord().lifetimeSteps));
}

// The walk is a run: arming replaces the last one whole, and ending keeps where it was
// (EXPL's cursor and the just-ended walk's screens read it) while its streak goes.
void test_explore_walk_starts_whole_and_ends_with_its_streak() {
    ExploreWalk w = ExploreWalk::started(2, 3, 7);
    CHECK(w.active && w.sector == 2 && w.sub == 3 && w.streak == 7);
    CHECK(w.steps == 0 && w.stepBeat == 0 && w.eventBeat == 0 && w.flavor[0] == '\0');
    w.steps = 5;
    std::snprintf(w.flavor, sizeof(w.flavor), "GOT AWAY");
    w.end();
    CHECK(!w.active && w.streak == 0);
    CHECK(w.sector == 2 && w.sub == 3 && w.steps == 5);

    Game g{StartMode::Hatched, "paypup"};
    g.startExplore(0, 1);
    g.setWalkStreak(4);
    CHECK(g.exploreWalk().active && g.exploreWalk().streak == 4);
    g.startExplore(0, 2);
    CHECK(g.exploreWalk().active && g.exploreWalk().sector == 0 && g.exploreWalk().sub == 2);
    CHECK(g.exploreWalk().streak == 0 && g.exploreWalk().steps == 0 &&
          g.exploreWalk().flavor[0] == '\0');
}

// Only an endless run's gear moves the streak by more than one, and only a lost endless run
// asks for the next one. An ended walk is in no zone, wherever it was aimed.
void test_explore_walk_counts_its_own_wins() {
    ExploreWalk ladder = ExploreWalk::started(0, 0, 0);
    ladder.arming.depthMultiplier = 4;
    ladder.win();
    CHECK(ladder.streak == 1 && ladder.winsToBoss() == kExploreStreakToBoss - 1);
    CHECK(!ladder.zone() && !ladder.inDive());
    ladder.streak = kExploreStreakToBoss + 5;
    CHECK(ladder.winsToBoss() == 0);
    ladder.lose(/*autoRestart=*/true);
    CHECK(!ladder.active && !ladder.restart);

    ExploreWalk crawl = ExploreWalk::started(kDarkWebSector, 0, 3);
    crawl.arming.depthMultiplier = 4;
    crawl.win();
    CHECK(crawl.streak == 7 && crawl.zone() == &kDarkWebCrawl && !crawl.inDive());

    ExploreWalk dive = ExploreWalk::started(kDeepWebSector, 0, 3);
    dive.arming.depthMultiplier = 4;
    dive.win();
    CHECK(dive.streak == 7 && dive.inDive());
    ExploreWalk again = dive;
    dive.lose(/*autoRestart=*/false);
    CHECK(!dive.active && !dive.restart && !dive.zone());
    again.lose(/*autoRestart=*/true);
    CHECK(!again.active && again.restart);
}

// Where auto-progress goes next, off the operator's record alone.
void test_ladder_names_the_next_step() {
    using To = LadderStep::To;
    const auto is = [](LadderStep s, To to, int a, int sub) {
        return s.to == to && s.area == a && s.sub == sub;
    };
    const int last = kSubAreasPerArea - 1;
    OperatorWorld w;
    CHECK(w.areaOpen(0) && !w.areaOpen(1) && w.nextOpenArea(0) == 0);
    CHECK(is(w.nextStep(0, 0), To::Walk, 0, 1));
    w.openSubBoss(0, 0);
    CHECK(is(w.nextStep(0, 0), To::SubBoss, 0, 0));
    w.subCleared[0][0] = true;
    CHECK(is(w.nextStep(0, 0), To::Walk, 0, 1));
    CHECK(is(w.nextStep(0, last), To::Walk, 0, 0));   // some still unbeaten: back round to them
    w.subBossUnlocked[0][0] = false;
    w.openSubBoss(0, 0);
    CHECK(!w.subBossReady(0, 0));                     // a cleared one never re-arms
    w.openSubBoss(kAreaCount, 0);                     // an endless zone has no boss to open
    for (int s = 0; s < kSubAreasPerArea; ++s) w.subCleared[0][s] = true;
    CHECK(w.areaBossReady(0) && is(w.nextStep(0, last), To::AreaBoss, 0, last));
    w.sectorCleared[0] = true;
    CHECK(!w.areaBossReady(0) && is(w.nextStep(0, last), To::AreaBoss, 0, last));   // a re-run
    CHECK(w.areaOpen(1) && w.nextOpenArea(0) == 1 && w.nextOpenArea(1) == 0);
}

// A wild LOSS ends the walk before the readout opens, and the readout still has the
// fight's result to draw. The next fight starts whole: it inherits neither the caller
// nor the result nor any clock of the one before. A Phishlet fresh from the egg in the
// deepest sub-area is the deterministic loss.
void test_fight_result_outlives_the_walk_and_the_next_start_replaces_it() {
    Game g{StartMode::Hatched, "phishlet"};
    g.seedRng(1);
    markEveryStoryRead(g);
    g.startExplore(kAreaCount - 1, kSubAreasPerArea - 1);
    setAutoProgress(g, false);
    for (int i = 0; i < 400 && g.nav() != Game::Nav::Combat; ++i) {
        if (g.nav() == Game::Nav::Idle) pingExplore(g);
        else if (g.nav() == Game::Nav::Shop || g.nav() == Game::Nav::ModShop) tapC(g);
        else g.onButton(press(Button::B));
    }
    CHECK(g.nav() == Game::Nav::Combat);
    CHECK(g.fight().caller == FightCaller::Wild);
    uint32_t t = 0;
    resolveWildFightToPostEncounter(g, t);
    CHECK(g.combat().outcome() == Combat::Outcome::Lose);
    CHECK(!g.exploreWalk().active);                    // the loss ended the walk...
    CHECK(g.nav() == Game::Nav::PostEncounter);   // ...and the readout still opened
    CHECK(g.fight().result.fragAfter > g.fight().result.fragBefore);
    CHECK(g.fight().result.readout.isSet());

    g.startDummyFight(Combat::Stakes::Safe);
    CHECK(g.fight().caller == FightCaller::Sim);
    CHECK(g.combat().outcome() == Combat::Outcome::Ongoing);
    CHECK(g.fight().turnBeat == 0 && g.fight().resultBeat == 0 && g.fight().hitBeat == 0);
    CHECK(g.fight().result.fragAfter == 0 && !g.fight().result.readout.isSet());
}

// A gauntlet is a run that is gone when it ends. Round one's win carries into round two
// (the round count and the banked Bits), and the first loss drops the whole run along
// with the walk. A fresh Phishlet against area 4's gauntlet at this seed wins its first
// rounds and then loses one.
void test_gauntlet_carries_its_rounds_and_is_dropped_when_it_ends() {
    GauntletRun r =
        GauntletRun::started(2, -1, BossGauntlet{"G", 3, {CombatEnemy{}, CombatEnemy{}}});
    CHECK(r.sector == 2 && r.clearsArea() && r.round == 0 && r.bitsAccrued == 0);
    CHECK(r.foe() == &r.gauntlet.rounds[0] && !r.cleared());
    r.round = 2;
    CHECK(r.cleared() && r.foe() == nullptr);

    const int area = 4;
    Game g{StartMode::Hatched, "phishlet"};
    g.seedRng(12);
    markEveryStoryRead(g);
    for (int a = 0; a < area; ++a) g.liveOperator().world.sectorCleared[a] = true;
    for (int sub = 0; sub < kExplSubAreas; ++sub) g.liveOperator().world.subCleared[area][sub] = true;
    g.startExplore(area, kExplSubAreas - 1);
    setAutoProgress(g, false);
    CHECK(g.gauntlet() == nullptr);
    enterSubmenuId(g, SubmenuId::Expl);           // a running walk resumes INSIDE the area
    g.onButton(press(Button::A));                 // armed sub -> boss-ready header
    g.onButton(press(Button::B));                 // AREA BOSS
    CHECK(g.nav() == Game::Nav::Combat && g.fight().caller == FightCaller::Boss);
    CHECK(g.gauntlet() && g.gauntlet()->sector == area && g.gauntlet()->clearsArea());
    CHECK(g.gauntlet()->round == 0 && g.gauntlet()->bitsAccrued == 0);

    uint32_t t = 0;
    auto ride = [&] {
        for (int j = 0; j < 2000 && g.combat().outcome() == Combat::Outcome::Ongoing; ++j)
            g.tick(t += kHeartbeatMs);
    };
    ride();
    CHECK(g.combat().outcome() == Combat::Outcome::Win);
    g.onButton(press(Button::B));                 // round two, no heal
    CHECK(g.nav() == Game::Nav::Combat);
    CHECK(g.gauntlet() && g.gauntlet()->round == 1 && g.gauntlet()->bitsAccrued > 0);
    ride();
    for (int r = 0; r < kSubAreasPerArea && g.combat().outcome() == Combat::Outcome::Win; ++r) {
        g.onButton(press(Button::B));
        ride();
    }
    CHECK(g.combat().lostOrDrawn());
    g.onButton(press(Button::B));
    CHECK(g.gauntlet() == nullptr);
    CHECK(!g.exploreWalk().active && !g.operatorRecord().world.areaCleared(area));
}

// The walk's XP readout and the enemy a fight builds read one level per endless zone.
void test_endless_enemy_level_is_the_one_fought() {
    for (int depth : {0, 1, kDeepWebRampFreeDepth, kDeepWebRampFreeDepth + 7, 200}) {
        CombatEnemy dive = wildMalbeast(3, 0), crawl = wildMalbeast(3, 0);
        applyEndlessScale(dive, kDeepWebDive, 30, depth);
        applyEndlessScale(crawl, kDarkWebCrawl, 30, depth);
        CHECK(dive.level == endlessEnemyLevel(kDeepWebDive, 30, depth));
        CHECK(crawl.level == endlessEnemyLevel(kDarkWebCrawl, 30, depth));
    }
    CHECK(endlessEnemyLevel(kDeepWebDive, 30, kDeepWebRampFreeDepth) == endlessEnemyLevel(kDeepWebDive, 30, 0));
    CHECK(endlessEnemyLevel(kDarkWebCrawl, 30, 1) > endlessEnemyLevel(kDarkWebCrawl, 30, 0));
}

// The one weighted draw: a weightless row never comes up, every weighted one does in its
// proportion, and a pool with nothing to draw leaves the seed where it was.
void test_weighted_pick_draws_by_weight() {
    const int weights[] = {0, 30, 0, 10, 0};
    int hits[5] = {};
    uint32_t rng = 7;
    for (int i = 0; i < 4000; ++i) {
        const int at = weightedPick(rng, 5, [&](int r) { return weights[r]; });
        CHECK(at >= 0 && at < 5);
        ++hits[at];
    }
    CHECK(hits[0] == 0 && hits[2] == 0 && hits[4] == 0);
    CHECK(hits[1] > 2800 && hits[1] < 3200);
    const uint32_t before = rng;
    CHECK(weightedPick(rng, 5, [](int) { return 0; }) == -1);
    CHECK(weightedPick(rng, 0, [](int) { return 1; }) == -1);
    CHECK(rng == before);
}

void test_there_is_always_a_cache_to_find() {
    int weight = 0;
    for (const ItemDef* d : ContentRegistry::embedded().allItems())
        if (d->use == ItemDef::Use::OpenContainer) weight += d->cache.findWeight;
    CHECK(weight > 0);
}
