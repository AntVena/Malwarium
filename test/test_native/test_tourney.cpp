// test_tourney.cpp: ROCK THE DOCK, the derivation, the headless bracket, and the run. A bracket is
// a SEED: the same one builds the same eight operators, the matches nobody watches are really
// fought, and a run reloads identical. Each is asserted on its own, since a played tournament
// cannot say which half went wrong.
#include "test_gates.h"

#include <set>

#include "core/app/loot.h"
#include "core/content/areas/area_defs.h"
#include "core/content/content_backgrounds.h"
#include "core/content/content_crews.h"
#include "core/content/content_tournament.h"
#include "core/model/tournament.h"
#include "core/model/combat_enemy.h"
#include "core/model/combat_factory.h"
#include "core/ui/layout.h"
#include "core/ui/prose_page.h"
#include "core/ui/tourney_screen.h"
#include "core/render/sprite.h"

using namespace mal;

namespace {

// The shipped content, built once: every entrant roll below walks the whole roster,
// so a per-gate registry would be the slowest thing in the suite.
const ContentRegistry& reg() {
    static ContentRegistry r = ContentRegistry::embedded();
    return r;
}

}  // namespace

// Every entrant handle has to survive being copied into a PvpFighter::tag, which is
// kHackerTagMax cells plus the terminator. A pool row that overflowed would be
// silently truncated into a different operator's name, so this is the one property of
// the table a reader cannot check by eye.
void test_tourney_handles_fit_an_operator_tag() {
    CHECK(kTourneyHandleCount >= kTourneySlots);   // eight names, drawn without replacement
    for (int i = 0; i < kTourneyHandleCount; ++i) {
        const char* h = tourneyHandleName(i);
        CHECK(h && h[0]);
        CHECK(static_cast<int>(std::strlen(h)) <= kHackerTagMax);
    }
    CHECK(tourneyHandleName(-1)[0] == '\0');
    CHECK(tourneyHandleName(kTourneyHandleCount)[0] == '\0');
}

// THE SEED IS THE RUN. The same seed rebuilds the identical field (that is what makes
// four persisted bytes enough), and eight slots of one bracket are eight DISTINCT
// operators rather than the same roll wearing different numbers.
void test_tourney_entrants_are_derived_from_the_seed() {
    const uint32_t seed = 0xC0FFEEu;
    for (int slot = 0; slot < kTourneySlots; ++slot) {
        const TourneyCard a = tourneyCard(seed, slot);
        const TourneyCard b = tourneyCard(seed, slot);
        CHECK(std::strcmp(a.handle, b.handle) == 0 && a.level == b.level);
        // ...and the full build agrees with the cheap card, which is the whole reason
        // the builder reads its level off the same stream instead of re-rolling it.
        const TourneyFighter f = tourneyEntrant(reg(), seed, slot);
        CHECK(static_cast<int>(f.spec.level) == a.level);
        CHECK(std::strcmp(f.spec.tag, a.handle) == 0);
    }
    // Handles are drawn WITHOUT replacement across a bracket.
    for (int i = 0; i < kTourneySlots; ++i)
        for (int j = i + 1; j < kTourneySlots; ++j)
            CHECK(std::strcmp(tourneyCard(seed, i).handle,
                              tourneyCard(seed, j).handle) != 0);
    // A different seed is a different draw (the whole field matching would mean the
    // seed reached nothing).
    bool anyDifferent = false;
    for (int slot = 0; slot < kTourneySlots; ++slot)
        if (std::strcmp(tourneyCard(seed, slot).handle,
                        tourneyCard(seed ^ 0x5A5A5A5Au, slot).handle) != 0)
            anyDifferent = true;
    CHECK(anyDifferent);
    // Out-of-range slots are inert rather than reading off the end of the pool.
    CHECK(tourneyCard(seed, -1).handle[0] == '\0');
    CHECK(tourneyCard(seed, kTourneySlots).handle[0] == '\0');
}

// An entrant is PETWARE, held to every rule a raised pet is: a level inside the
// arena's band, a stage that band actually fields, a kit that matches its own slot
// typing and never crosses a line, and mods it is high enough to equip. This is what
// stops the arena becoming a place where impossible pets exist.
void test_tourney_entrants_are_legal_petware() {
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        for (int slot = 0; slot < kTourneySlots; ++slot) {
            const TourneyFighter f = tourneyEntrant(reg(), seed * 2654435761u, slot);
            const int level = static_cast<int>(f.spec.level);
            const WeightClassDef& cls = kWeightClasses[tourneyClass(seed * 2654435761u)];
            CHECK(level >= cls.minLevel && level <= cls.maxLevel);

            const CreatureDef* pet = reg().creature(f.spec.creatureId);
            CHECK(pet != nullptr);
            CHECK(pet->line != nullptr);            // real petware, never a bare frame
            CHECK(pet->stage != Stage::BootSector); // an egg is not an entrant
            // The stage bands, restated as the assertion rather than re-derived.
            if (level < kTourneyScriptLevel) CHECK(pet->stage == Stage::Process);
            else if (level < kTourneyDaemonLevel) CHECK(pet->stage == Stage::Script);
            else CHECK(pet->stage == Stage::Daemon);

            // Stat points are the level, spent one at a time: the same grant a raise
            // makes, so an entrant's stat line is one a real pet could have reached.
            int sum = 0;
            for (int i = 0; i < 4; ++i) sum += f.spec.statPoints[i];
            CHECK(sum == level);

            // Moves: only the slots this stage unlocked, each matching that slot's
            // stamped kind, unlocked at the stage, and inside the creature's own line.
            const int slots = MoveLoadout::slotsForStage(pet->stage);
            for (int i = 0; i < kMaxMoveSlots; ++i) {
                if (i >= slots) { CHECK(f.spec.moveIds[i][0] == '\0'); continue; }
                const MoveDef* m = reg().move(f.spec.moveIds[i]);
                CHECK(m != nullptr);
                CHECK(m->kind == pet->slotKinds[i]);
                CHECK(moveUnlockedAtStage(*m, pet->stage));
                CHECK(moveAllowedForLine(*m, pet->line));
                for (int j = 0; j < i; ++j)         // no slot repeats another's move
                    CHECK(std::strcmp(f.spec.moveIds[i], f.spec.moveIds[j]) != 0);
            }

            // Mods: distinct, and each one this level could actually equip.
            for (int i = 0; i < kModSlots; ++i) {
                if (!f.spec.modIds[i][0]) continue;
                const ModDef* d = reg().mod(f.spec.modIds[i]);
                CHECK(d != nullptr);
                CHECK(modEquipLevel(*d) <= level);
                CHECK(!d->requiresLine || std::strcmp(d->requiresLine, pet->line) == 0);
                for (int j = 0; j < i; ++j)
                    CHECK(std::strcmp(f.spec.modIds[i], f.spec.modIds[j]) != 0);
            }

            // And an Exploit off the crew roster, with a trigger off the arena's table.
            CHECK(f.exploit.kind != CrewExploitKind::None);
            bool known = false;
            for (int c = 0; c < kCrewCount; ++c)
                if (crew(c)->exploit.kind == f.exploit.kind &&
                    crew(c)->exploit.magnitude == f.exploit.magnitude)
                    known = true;
            CHECK(known);
            CHECK(f.cue == exploitCue(f.exploit.kind));
            // It has to be a fightable combatant.
            const Combatant c = makeTourneyCombatant(reg(), f);
            CHECK(c.maxHealth > 0 && !c.moves.empty());
            CHECK(c.autoExploit.kind == f.exploit.kind);
        }
    }
}

// An opponent fires its OWN Exploit: nobody is at the picker for it. A 100% trigger
// means "opens with it", and firing SPENDS the turn, which is the cost that keeps it
// from being free. Asserted at the engine, on a fight with no tournament in it, so the
// mechanic stands on its own.
void test_a_fighter_can_fire_its_own_exploit() {
    const ContentRegistry& r = reg();
    CombatEnemy spec{"Sparring", "SPR_PET_CACHEMUTT", 1, 200, 6, {"quick_jab"}};
    Combatant a = makeEnemyCombatant(r, spec);
    Combatant b = makeEnemyCombatant(r, spec);
    // The enemy seat opens with three negation charges.
    b.autoExploit = {"DENIAL OF SERVICE", CrewExploitKind::NegateNextHits, 3};
    Combat c;
    c.begin(a, b, {Combat::Stakes::Safe, 12345u, Combat::Opener::Enemy,
            /*carryPlayerHealth=*/-1, /*exploitUses=*/0});
    CHECK(c.enemy().crewExploit.kind == CrewExploitKind::None);   // not yet armed
    c.step();                                                     // the enemy's opener
    CHECK(c.enemy().crewExploit.armed(CrewExploitKind::NegateNextHits));
    CHECK(c.enemy().crewExploit.charges == 3);
    CHECK(std::strstr(c.lastMoveName(), "3") && !c.lastByPlayer());   // announced as the rival's
    CHECK(c.player().health == c.player().maxHealth);   // the turn was SPENT arming
    // ...and it only ever fires once, however long the fight runs.
    for (int i = 0; i < 200 && c.outcome() == Combat::Outcome::Ongoing; ++i) c.step();
    CHECK(c.enemy().crewExploit.charges <= 3);

    // A LOW trigger waits. A fighter at full Health with a 20% trigger must not arm on
    // its opening turn: the tell is the whole reason a trigger exists.
    Combatant d = makeEnemyCombatant(r, spec);
    d.autoExploit = {"DENIAL OF SERVICE", CrewExploitKind::NegateNextHits, 3};
    d.autoExploitCue = {20};
    Combat c2;
    c2.begin(a, d, {Combat::Stakes::Safe, 999u, Combat::Opener::Enemy,
             /*carryPlayerHealth=*/-1, /*exploitUses=*/0});
    c2.step();
    CHECK(c2.enemy().crewExploit.kind == CrewExploitKind::None);
}

// The matches nobody watches. They have to TERMINATE (two brace-heavy kits can
// stalemate, and the bracket owes an opponent either way) and they have to be
// DETERMINISTIC, or a resumed run would climb a different tournament.
void test_tourney_headless_matches_terminate_and_repeat() {
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        const uint32_t s = seed * 2246822519u;
        const TourneyFighter a = tourneyEntrant(reg(), s, 0);
        const TourneyFighter b = tourneyEntrant(reg(), s, 1);
        const uint32_t ms = tourneyMatchSeed(s, 0, 0);
        const bool first = tourneyResolveMatch(reg(), a, b, ms);
        CHECK(first == tourneyResolveMatch(reg(), a, b, ms));
    }
}

// The bracket tree: each round halves every block, the operator's own block is left
// for the screen, and the pairing a block names is always the other survivor in it.
void test_tourney_rounds_halve_the_field() {
    const uint32_t seed = 0xBADC0DEu;
    const int me = tourneyPlayerSlot(seed);
    CHECK(me >= 0 && me < kTourneySlots);
    uint8_t alive = static_cast<uint8_t>((1u << kTourneySlots) - 1);
    CHECK(tourneyAliveCount(alive) == kTourneySlots);

    for (int round = 0; round < kTourneyRounds; ++round) {
        const int before = tourneyAliveCount(alive);
        tourneyResolveRound(reg(), seed, round, me, alive);
        // Every block but the operator's has resolved: half the field is out, except
        // for the one pairing still waiting to be played on the screen.
        CHECK(tourneyAliveCount(alive) == before / 2 + 1);
        CHECK(alive & (1u << me));                    // never resolved out from under us
        // The operator's opponent is the other survivor of their own block.
        const int opp = tourneyOpponentSlot(alive, me, round);
        CHECK(opp >= 0 && opp != me);
        CHECK(tourneyBlockStart(opp, round) == tourneyBlockStart(me, round));
        CHECK(alive & (1u << opp));
        alive &= static_cast<uint8_t>(~(1u << opp));   // the operator wins their match
    }
    CHECK(tourneyAliveCount(alive) == 1 && (alive & (1u << me)));
}

// The run, end to end, through the real screens: the EXPL row is locked until the
// arena's water is reached, entering draws a bracket, and a won match advances it.
void test_tourney_run_from_the_expl_row() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);                  // a pet that can actually win a match
    // Reaching The Pirate Bayou (clearing the area before it) is the invitation.
    bool areas[kExplSectors] = {};
    ExplPickerView picker;
    picker.areaCleared = areas;
    CHECK(!explCatOpen(ExplCat::Arena, picker));
    areas[0] = true;
    CHECK(explCatOpen(ExplCat::Arena, picker));
    g.liveOperator().world.sectorCleared[0] = true;

    // Walk to it and enter. The arena is a CATEGORY on EXPL's activity picker, not a
    // row at the foot of the ladder, so it is two presses from the submenu however many
    // areas the ladder grows to.
    enterSubmenuId(g, SubmenuId::Expl);
    explPickCategory(g, ExplCat::Arena);
    CHECK(g.explScreen().row() == explCatRow(ExplCat::Arena));
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Tourney);
    CHECK(g.tourneyRun());
    CHECK(g.tourneyRun()->round == 0);
    // Round 1 resolved itself around the operator: eight entrants, five still standing
    // (the operator, their opponent, and the three winners of the other pairings).
    CHECK(tourneyAliveCount(g.tourneyRun()->alive) == kTourneySlots / 2 + 1);
    const int opp = g.tourneyRun()->opponentSlot();
    CHECK(opp >= 0 && opp != g.tourneyRun()->playerSlot());
    CHECK(g.tourneyRun()->opponent.spec.creatureId[0]);    // the match card has a species

    // A TAPPED B starts the bout: B is a tap/hold pair here, so the press edge only
    // arms it and the tap resolves on the release. There is no running from a bracket,
    // so C is inert mid-bout.
    tapB(g);
    CHECK(g.nav() == Game::Nav::Combat);
    tapC(g);
    CHECK(g.combat().outcome() == Combat::Outcome::Ongoing);   // C did not forfeit
    // An opponent that stacks an Obfuscation pool can take tens of thousands of beats, and still
    // RESOLVES.
    fightOut(g);
    CHECK(g.combat().outcome() != Combat::Outcome::Ongoing);
    const bool won = g.combat().outcome() == Combat::Outcome::Win;
    tapB(g);                                                   // dismiss the verdict
    CHECK(g.nav() == Game::Nav::Tourney);
    if (won) {
        CHECK(g.tourneyRun()->round == 1);
        CHECK(!(g.tourneyRun()->alive & (1u << opp)));              // the beaten one is out
        CHECK(g.tourneyRun()->phase == TourneyPhase::Ready);
    } else {
        CHECK(g.tourneyRun()->phase == TourneyPhase::Eliminated);
        // A dismissed verdict forgets the run and hands the operator back to EXPL.
        tapB(g);
        CHECK(!g.tourneyRun() && g.nav() == Game::Nav::Submenu);
    }
}

// --- What the arena is recognised for ----------------------------------------
// Taking a bracket is COUNTED, the count feeds the ladder, and the two shape rows read the final
// and not the tally.

// Walk the OPEN EXPL list to the arena row and enter it. Split from openBracket below
// because a dismissed run hands the operator straight back to this list: re-entering
// the submenu from there would be navigating somewhere it already is.
static void armBracket(Game& g) {
    explPickCategory(g, ExplCat::Arena);
    tapB(g);
    CHECK(g.tourneyRun());
}

// Drive a game from the carousel to a bracket, ready to be ended. Shared by the two
// gates below, which differ only in the pet they bring to it.
static void openBracket(Game& g) {
    g.liveOperator().world.sectorCleared[0] = true;          // reach the Bayou -> the arena opens
    enterSubmenuId(g, SubmenuId::Expl);
    armBracket(g);
}

// A bracket is told as it is entered and as it is taken, and a bout opens on its sound.
void test_dock_run_is_told_and_heard() {
    RecordingSound out;
    Game g{StartMode::Hatched, "bruinforce"};
    g.setSoundOut(&out);
    g.setSoundMode(SoundMode::All);
    openBracket(g);
    CHECK(std::string("ENTERED ") + kTourneyName == g.log().at(0).text);
    tapB(g);
    CHECK(g.nav() == Game::Nav::Combat && out.count(Sound::CombatStart) == 1);

    Game taken{StartMode::Hatched, "bruinforce"};
    openBracket(taken);
    taken.crownTourneyChampion();
    CHECK(std::string("TOOK ") + kTourneyName == taken.log().at(0).text);
}

// A rival of the pet's own species is a mirror, met in the arena as in a duel.
void test_dock_mirror_bout_counts() {
    int mirrors = 0;
    for (uint32_t seed = 1; seed <= 400 && mirrors == 0; ++seed) {
        Game g{StartMode::Hatched, "paypup"};
        g.seedRng(seed * 2654435761u);
        openBracket(g);
        const bool mirror =
            std::strcmp(g.tourneyRun()->opponent.spec.creatureId, g.pet()->id) == 0;
        if (!mirror && seed > 1) continue;
        tapB(g);
        CHECK(earned(g, ach::kHashCollision) == mirror);
        mirrors += mirror;
    }
    CHECK(mirrors == 1);
}

void test_dock_ladder_counts_brackets_and_pays() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);
    CHECK(g.operatorRecord().tallies.tourneyWins == 0);
    CHECK(!earned(g, "DOCK_FIRST"));

    const int before = g.operatorRecord().bits;
    uint32_t t = 0;
    openBracket(g);
    g.crownTourneyChampion();
    CHECK(g.operatorRecord().tallies.tourneyWins == 1);
    // The purse is immediate; the LADDER row is not. DOCK_FIRST is a counted row, so it
    // is the achievement SWEEP that notices the tally moved: one tick, exactly as the
    // boss and arcade ladders are earned.
    CHECK(!earned(g, "DOCK_FIRST"));
    g.tick(t += kHeartbeatMs);
    CHECK(earned(g, "DOCK_FIRST"));
    // The purse AND the achievement's own Bits both landed, so the row is paying on top
    // of the arena rather than instead of it.
    CHECK(g.operatorRecord().bits > before + kTourneyWinBits);
    // ...and the next rung is not handed over with the first.
    CHECK(!earned(g, "DOCK_5"));

    // An eliminated run is not a bracket taken. This is the whole reason the tally
    // counts brackets rather than matches. The champion banner has to be DISMISSED
    // first: a finished run still occupies the seed until the operator reads it.
    tapB(g);
    CHECK(!g.tourneyRun());
    armBracket(g);                    // the dismissal already parked us on the list
    g.eliminateFromTourney();
    g.tick(t += kHeartbeatMs);
    CHECK(g.operatorRecord().tallies.tourneyWins == 1);
}

// The XP a pet has banked in all, its levels included.
static int everEarned(const Game& g) {
    int xp = g.petRecord().xp;
    for (int level = 0; level < g.petRecord().level; ++level) xp += xpForLevel(level);
    return xp;
}

static bool logHas(const Game& g, const char* text) {
    for (int i = 0; i < g.log().size(); ++i)
        if (std::strcmp(g.log().at(i).text, text) == 0) return true;
    return false;
}

// The title's purse beside its Bits: the XP, and the arena's own places, one per rung and
// announced on the bracket that earns each.
void test_dock_title_pays_xp_and_a_place() {
    Game g{StartMode::Hatched, "paypup"};
    const int before = everEarned(g);
    openBracket(g);
    g.crownTourneyChampion();
    CHECK(everEarned(g) >= before + kTourneyWinXp);

    int places = 0;
    for (int wins = 1; wins <= 3; ++wins) {
        Game h{StartMode::Hatched, "bruinforce"};
        h.liveOperator().tallies.tourneyWins = wins - 1;
        openBracket(h);
        h.crownTourneyChampion();
        for (const BackgroundDef& b : kBackgrounds) {
            char line[28];
            std::snprintf(line, sizeof(line), "BG: %s", b.name);
            const bool due = b.source == BackgroundSource::Bracket && b.rung == wins;
            if (b.source == BackgroundSource::Bracket) CHECK(logHas(h, line) == due);
            places += due;
        }
    }
    CHECK(places == 2);
}

// A bout costs nothing and is on flash the moment it is read: an armed Backup Drive sits it
// out, the rival met is one the MALPEDIA has seen, and it fires its Exploit when the match
// card said it would.
void test_dock_bout_spends_nothing_and_is_saved() {
    MemSaveStore store;
    Game g(StartMode::Hatched, "bruinforce", &store);
    g.addCombatXp(600000);
    g.livePet().armed.backupShield = Deadline::in(g.lifetimeUptimeMs(), Deadline::kMaxMs);
    CHECK(g.backupShieldArmed());
    openBracket(g);
    g.onButton(lift(Button::A));
    const TourneyFighter rival = g.tourneyRun()->opponent;
    const uint8_t field = g.tourneyRun()->alive;
    tapA(g);                                       // read down the field, off the own row
    tapB(g);
    CHECK(g.nav() == Game::Nav::Combat);
    CHECK(!g.combat().player().itemShield);
    CHECK(g.combat().enemy().autoExploitCue == rival.cue);
    CHECK(facedInCombat(g, rival.spec.creatureId));
    uint32_t t = g.nowMs();
    fightOut(g); t = g.nowMs();
    CHECK(g.combat().outcome() != Combat::Outcome::Ongoing);
    tapB(g);
    CHECK(g.nav() == Game::Nav::Tourney);
    CHECK(g.arenaScreen().cursor() == g.tourneyRun()->playerSlot());   // back on the own row
    CHECK(g.backupShieldArmed());

    // Pulled with no save of its own: what the bout decided is already there.
    Game after(StartMode::Hatched, "bruinforce", &store);
    CHECK(after.tourneyRun() && after.tourneyRun()->alive != field);
    CHECK(after.tourneyRun()->alive == g.tourneyRun()->alive);
    CHECK(after.tourneyRun()->phase == g.tourneyRun()->phase);
}

// B on the bracket is a bout on the release and a sheet past the hold, never both; and a
// reader opens at its own top each time.
void test_dock_tap_fights_and_hold_reads() {
    Game g{StartMode::Hatched, "bruinforce"};
    openBracket(g);
    g.onButton(lift(Button::A));
    const int own = g.arenaScreen().cursor();
    CHECK(g.arenaScreen().bracketIsList(g));

    uint32_t t = g.nowMs();
    const auto hold = [&](uint32_t ms) {
        g.onButton(press(Button::B));
        g.tick(t += ms);
    };
    hold(kScreenHoldMs + kHeartbeatMs);
    CHECK(g.arenaScreen().view() == TourneyView::Scout);
    CHECK(!g.arenaScreen().bracketIsList(g));
    g.onButton(lift(Button::B));                    // the release of a hold is not a tap
    CHECK(g.nav() == Game::Nav::Tourney && g.arenaScreen().view() == TourneyView::Scout);

    tapB(g);                                        // a reader's B scrolls
    CHECK(g.arenaScreen().scroll() > 0);
    CHECK(g.arenaScreen().view() == TourneyView::Scout && g.nav() == Game::Nav::Tourney);
    tapC(g);
    CHECK(g.arenaScreen().cursor() == own);
    g.onButton(chordAC());
    CHECK(g.arenaScreen().scroll() == 0);
    tapB(g);
    CHECK(g.arenaScreen().view() == TourneyView::Brief && g.arenaScreen().scroll() > 0);
    tapC(g);
    hold(kScreenHoldMs + kHeartbeatMs);
    g.onButton(lift(Button::B));
    CHECK(g.arenaScreen().view() == TourneyView::Scout && g.arenaScreen().scroll() == 0);
    g.onButton(chordAC());                          // the chord closes a reader too
    CHECK(g.arenaScreen().view() == TourneyView::Bracket);

    // B still down as the chord opens the briefing belongs to the briefing: no sheet on the
    // hold, no bout on the release.
    g.onButton(press(Button::B));
    g.onButton(chordAC());
    g.tick(t += kScreenHoldMs + kHeartbeatMs);
    g.onButton(lift(Button::B));
    CHECK(g.nav() == Game::Nav::Tourney && g.arenaScreen().view() == TourneyView::Brief);
    tapC(g);

    CHECK(kScreenHoldMs > 2);
    hold(kScreenHoldMs / 2);                  // short of the hold: nothing yet
    CHECK(g.nav() == Game::Nav::Tourney && g.arenaScreen().view() == TourneyView::Bracket);
    g.onButton(lift(Button::B));
    CHECK(g.nav() == Game::Nav::Combat);
}

// The two rows that ask what the bracket was taken WITH. Both are read at the purse off
// the final's own opponent, so what is asserted here is the MAPPING (which condition
// lights which row), not that any particular seed rolls a particular rival.
void test_dock_shape_rows_read_the_final() {
    // A Process-stage pet: "bruinforce" is a Daemon, so it is the wrong one to ask with.
    Game low{StartMode::Hatched, "paypup"};
    CHECK(low.pet() && low.pet()->stage != Stage::Daemon);
    openBracket(low);
    TourneyRun toFinal = *low.tourneyRun();
    while (toFinal.round < kTourneyRounds - 1) toFinal.settleBout(low.content(), true);
    const int oppLevel = toFinal.opponent.spec.level;
    const int ownLevel = low.petRecord().level;
    low.crownTourneyChampion();
    // A hatchling's own class fields no Daemon, so there is nobody to punch up at...
    CHECK(!earned(low, "DOCK_PUNCHING_UP"));
    // ...until it stands in the heaviest, where everyone is one.
    Game up{StartMode::Hatched, "paypup"};
    up.livePet().level = kWeightClasses[kWeightClassCount - 1].minLevel;
    openBracket(up);
    up.crownTourneyChampion();
    CHECK(earned(up, "DOCK_PUNCHING_UP"));
    // UNDERDOG follows the levels the seed actually rolled, asserted both ways so the
    // gate reads the condition rather than assuming the draw.
    CHECK(earned(low, "DOCK_UNDERDOG") == (oppLevel > ownLevel));

    // A final between equals is no upset.
    Game even{StartMode::Hatched, "paypup"};
    openBracket(even);
    TourneyRun ahead = *even.tourneyRun();
    while (ahead.round < kTourneyRounds - 1) ahead.settleBout(even.content(), true);
    even.livePet().level = ahead.opponent.spec.level;
    even.crownTourneyChampion();
    CHECK(!earned(even, "DOCK_UNDERDOG"));

    // ...and the other side of PUNCHING UP: a pet that IS a Daemon takes the same
    // bracket and does not earn the row for arriving underqualified.
    Game high{StartMode::Hatched, "bruinforce"};
    high.addCombatXp(600000);
    if (high.pet() && high.pet()->stage == Stage::Daemon) {
        openBracket(high);
        high.crownTourneyChampion();
        CHECK(high.operatorRecord().tallies.tourneyWins == 1);  // it still counts as taken
        CHECK(!earned(high, "DOCK_PUNCHING_UP"));
    }
}

void test_tourney_screen_grayscale() {
    auto renderRun = [](bool eliminate, Framebuffer& fb) {
        Game g{StartMode::Hatched, "bruinforce"};
        g.addCombatXp(600000);
        g.liveOperator().world.sectorCleared[0] = true;  // reach the Bayou → the arena opens
        enterSubmenuId(g, SubmenuId::Expl);
        explPickCategory(g, ExplCat::Arena);
        tapB(g);              // draw a bracket
        if (eliminate) g.eliminateFromTourney();
        g.render(fb);
    };
    Framebuffer live(kActiveW, kActiveH), out(kActiveW, kActiveH);
    renderRun(false, live);
    renderRun(true, out);
    int diff = 0;
    for (int y = 0; y < kActiveH; ++y)
        for (int x = 0; x < kActiveW; ++x)
            if (luminance(live.get(x, y)) != luminance(out.get(x, y))) ++diff;
    CHECK(diff > 0);
}

// The bracket screen's fixed copy has to fit the column it is drawn in, and that
// column is NOT the panel: the opponent's drawing takes the right of the foot, so the
// card gets whatever is left beside the widest creature the arena can field. Everything
// variable (a species name) travels rather than fits; these lines do not, so a rewrite
// that overflowed would simply be cut, and the cut is invisible to every other gate.
void test_tourney_screen_copy_fits_its_panel() {
    int narrowest = kActiveW - 2 * kMargin;
    for (const CreatureDef* c : reg().allCreatures()) {
        const SpriteData* s = reg().creatureSprite(*c);
        if (!s) continue;
        for (const Mirror mirror : {Mirror::None, Mirror::Flipped}) {
            const int w = dockCardW(s, mirror);
            if (w < narrowest) narrowest = w;
        }
    }
    char purse[40];
    std::snprintf(purse, sizeof(purse), "+%d XP", kTourneyWinXp);
    char bits[40];
    std::snprintf(bits, sizeof(bits), "+%d BITS", kTourneyWinBits);
    // Both Exploit tells, at the two-digit thresholds exploitCue hands out.
    char tell[40], either[40];
    std::snprintf(tell, sizeof(tell), "AT %d%% HEALTH", kExploitLastStandPct);
    std::snprintf(either, sizeof(either), "ANYONE AT %d%%", kExploitMidFightPct);
    const char* beside[] = {"TITLE TAKEN", bits, purse, "MOD: NO ROOM", "FROM TURN 1", tell, either};
    for (const char* l : beside) CHECK(textWidth(l) <= narrowest);
    // An operator handle is the card's first line as well as a field row, so it has to
    // clear the same column.
    for (int i = 0; i < kTourneyHandleCount; ++i)
        CHECK(textWidth(tourneyHandleName(i)) <= narrowest);
    // The two verdicts draw with nobody on the dock, so they get the whole width.
    const char* full[] = {"KNOCKED OUT OF THE DRAW", "THE BRACKET GOES ON",
                          "A NEXT   B BOUT   C BACK", "HOLD B SCOUT  A+C BRIEF"};
    for (const char* l : full) CHECK(textWidth(l) <= kActiveW - 2 * kMargin);
    // A field row is a handle, then the fixed level + status columns on the right. The
    // longest handle in the pool must clear the widest thing those two ever hold.
    int widest = 0;
    for (int i = 0; i < kTourneyHandleCount; ++i)
        if (textWidth(tourneyHandleName(i)) > widest)
            widest = textWidth(tourneyHandleName(i));
    CHECK(kDockTextX + widest < kActiveW - kMargin - textWidth("NEXT") -
                                    textWidth("L60") - 6);
}

// The field COLLAPSES to give the opponent a face. At most five entrants stand when the player
// reaches the bracket, so every state they can look at leaves room for a fighter: under the tallest
// cell that may ship, and with the cursor on a struck-out row, which stands it back up.
void test_dock_field_always_leaves_room_for_the_opponent() {
    for (int mask = 0; mask < (1 << kTourneySlots); ++mask) {
        if (tourneyAliveCount(static_cast<uint8_t>(mask)) > 5) continue;
        CHECK(dockFaceoffFits(static_cast<uint8_t>(mask)));
    }
    // And the fallback is real rather than theoretical: a field nobody has gone out of
    // has no room, and must still clear the text card it falls back to.
    CHECK(!dockFaceoffFits(0xFF));
    CHECK(dockFieldBottomMax(0xFF) + 6 <= kDockTextCardTop);
}

// Every bracket tie has to attach INSIDE the field it describes. The anchors are
// derived from row positions that move as rows collapse and as the cursor stands one
// back up, so this is the one property of the drawn tree that cannot be read off the
// source: an arm that landed under the last row would point at the harbour.
void test_dock_ties_land_inside_the_field() {
    for (int mask = 0; mask < (1 << kTourneySlots); ++mask) {
        const uint8_t alive = static_cast<uint8_t>(mask);
        for (int cursor = -1; cursor < kTourneySlots; ++cursor) {
            const int bottom = dockFieldBottom(alive, cursor);
            for (int round = 0; round < kTourneyRounds; ++round) {
                const int n = tourneyBlockSize(round);
                for (int start = 0; start < kTourneySlots; start += n) {
                    const int a = dockBlockAnchorY(alive, start, n / 2, cursor);
                    const int b = dockBlockAnchorY(alive, start + n / 2, n / 2, cursor);
                    CHECK(a >= kDockSlotTop && a < bottom);
                    CHECK(b >= kDockSlotTop && b < bottom);
                    CHECK(a < b);        // the tree never draws a tie upside down
                }
            }
        }
    }
}

// The title's receipt is what landed: a fight bonus counts, and a mod there was no room for is
// not claimed. A verdict read again after a reboot says only that the purse was paid.
void test_dock_receipt_is_what_landed() {
    {
        Game g{StartMode::Hatched, "paypup"};
        openBracket(g);
        const int xp = everEarned(g);
        g.crownTourneyChampion();
        CHECK(says(g, "TITLE TAKEN", Pal::INK));
        CHECK(says(g, fmt("+%d BITS", kTourneyWinBits).c_str(), Pal::INK_DIM));
        CHECK(says(g, fmt("+%d XP", everEarned(g) - xp).c_str(), Pal::INK_DIM));
        // The mod by name: it was not in the pool before, so it is the one that is now.
        int kept = 0;
        for (int i = 0; i < kTourneyModCount; ++i) {
            if (!g.operatorRecord().modPool.countOf(kTourneyModPool[i])) continue;
            ++kept;
            CHECK(g.tourneyRun()->purse->mod == g.content().mod(kTourneyModPool[i]));
        }
        CHECK(kept == 1);
        CHECK(hints(g, "ANY BUTTON", Pal::INK));
    }
    MemSaveStore store;
    Game g(StartMode::Hatched, "paypup", &store);
    g.liveOperator().rig.level[kRigRowScraping] = 3;
    g.livePet().usb = UsbPatch::soak(2);
    for (const ModDef* m : g.content().allMods())
        while (g.liveOperator().modPool.grant(m->id, g.rig().modStorageCap())) {}
    openBracket(g);
    const int xp = everEarned(g);
    g.crownTourneyChampion();
    const int paid = g.rig().applyCombatBitsBonus(kTourneyWinBits);
    CHECK(paid > kTourneyWinBits && everEarned(g) - xp >= 2 * kTourneyWinXp);
    CHECK(says(g, fmt("+%d BITS", paid).c_str(), Pal::INK_DIM));
    CHECK(says(g, fmt("+%d XP", everEarned(g) - xp).c_str(), Pal::INK_DIM));
    CHECK(says(g, "MOD: NO ROOM", Pal::INK_DIM));
    CHECK(g.saveNow());

    Game after(StartMode::Hatched, "paypup", &store);
    enterSubmenuId(after, SubmenuId::Expl);
    armBracket(after);
    CHECK(says(after, "TITLE TAKEN", Pal::INK));
    CHECK(says(after, "PURSE PAID", Pal::INK_DIM));

    Game lost{StartMode::Hatched, "paypup"};
    openBracket(lost);
    lost.eliminateFromTourney();
    CHECK(says(lost, "KNOCKED OUT OF THE DRAW", Pal::INK));
    CHECK(says(lost, "THE BRACKET GOES ON", Pal::INK_DIM));
}

// The sheet's caption says whose it is to the operator: theirs, the one they fight next, one
// still in, or one out of the draw; and its level. Its first words are read, because a wide
// portrait leaves the rest to scroll.
void test_dock_sheet_says_where_an_entrant_stands() {
    Game g{StartMode::Hatched, "bruinforce"};
    openBracket(g);
    g.onButton(lift(Button::A));
    const TourneyRun& run = *g.tourneyRun();
    int read = 0;
    for (int i = 0; i < kTourneySlots; ++i, tapA(g)) {
        const int slot = g.arenaScreen().cursor();
        g.onButton(press(Button::B));
        g.tick(g.nowMs() + kScreenHoldMs + kHeartbeatMs);
        g.onButton(lift(Button::B));
        const bool own = slot == run.playerSlot();
        const char* stands = !(run.alive & (1u << slot)) ? "OUT OF"
                             : own                        ? "THIS IS"
                             : slot == run.opponentSlot() ? "YOU FACE"
                                                          : "STILL IN";
        CHECK(says(g, stands, Pal::INK_DIM));
        const int level = own ? g.petRecord().level : tourneyCard(run.seed, slot).level;
        CHECK(says(g, fmt("LEVEL %d", level).c_str(), Pal::INK_DIM));
        read |= 1 << slot;
        tapC(g);
    }
    CHECK(read == 0xFF);
}

// An entrant fires its Exploit when its card says it will, on the screen and in the matches
// nobody watches: both are built here.
void test_tourney_fighters_keep_their_exploit_moment() {
    int moments = 0;
    for (int slot = 0; slot < kTourneySlots; ++slot)
        for (uint32_t seed = 1; seed <= 4; ++seed) {
            const TourneyFighter f = tourneyEntrant(reg(), seed * 2246822519u, slot);
            const Combatant c = makeTourneyCombatant(reg(), f);
            CHECK(c.autoExploit.kind == f.exploit.kind);
            CHECK(c.autoExploitCue == f.cue);
            moments |= f.cue.atHealthPct == 100 ? 1 : f.cue.watch == ExploitWatch::Either ? 2 : 4;
        }
    CHECK(moments == 7);
}

// The better fighter goes through whichever side of the pairing it is on.
void test_tourney_unwatched_match_goes_to_the_winner() {
    const uint32_t seed = 2246822519u;
    TourneyFighter strong = tourneyEntrant(reg(), seed, 0);
    TourneyFighter weak = strong;
    for (int i = 0; i < 4; ++i) {
        strong.spec.statPoints[i] = 200;
        weak.spec.statPoints[i] = 0;
    }
    CHECK(tourneyResolveMatch(reg(), strong, weak, 7));
    CHECK(!tourneyResolveMatch(reg(), weak, strong, 7));
}

// The bracket is a screen you STUDY: the field, the levels, and what the next
// opponent is carrying. The 5s menu-idle collapse would take it away mid-decision, so
// it is held open the way the other wait-in-front-of-it screens are.
void test_tourney_screen_outlives_the_menu_idle_timer() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.liveOperator().world.sectorCleared[0] = true;
    enterSubmenuId(g, SubmenuId::Expl);
    explPickCategory(g, ExplCat::Arena);
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Tourney);
    uint32_t t = 0;
    for (int i = 0; i < 40; ++i) g.tick(t += kAutoDefocusMs);   // far past the collapse
    CHECK(g.nav() == Game::Nav::Tourney);
}

// THE BRIEFING is the only thing that tells an operator what an arena bout is, so it
// has to actually fit the page it is drawn on: prose past EffectText's cap is silently
// lost, and a heading that overflows the panel is cut mid-word.
void test_tourney_brief_fits_its_page() {
    CHECK(kTourneyBriefCount > 0);
    for (int i = 0; i < kTourneyBriefCount; ++i) {
        const TourneyBriefDef& b = kTourneyBrief[i];
        CHECK(b.heading && b.heading[0] && b.text && b.text[0]);
        CHECK(textWidth(b.heading) <= kProseW);
        CHECK(static_cast<int>(std::strlen(b.text)) <= EffectText::kMaxProse);
    }
    // ...and the built rows are the table, in order, with the prose intact.
    Game g{StartMode::Hatched, "bruinforce"};
    const auto rows = ArenaScreen::briefRows();
    CHECK(static_cast<int>(rows.size()) == kTourneyBriefCount);
    for (int i = 0; i < kTourneyBriefCount; ++i) {
        CHECK(std::strcmp(rows[i].label, kTourneyBrief[i].heading) == 0);
        CHECK(std::strcmp(rows[i].body.c_str(), kTourneyBrief[i].text) == 0);
        CHECK(!rows[i].body.atCap());        // nothing was clipped on the way in
    }
    // Every section fits a screen on its own: a section taller than the whole page
    // would draw clipped and never scroll past.
    for (int top = 0; top < kTourneyBriefCount; ++top)
        CHECK(proseRowsFitting(rows, top, 46) >= 1);
}

// A bracket is held in the class of the pet that opened it, and stays there while that pet
// levels. Every class is one level after the last, and wide.
void test_tourney_class_is_the_pets_and_holds() {
    for (int c = 0; c < kWeightClassCount; ++c) {
        const WeightClassDef& w = kWeightClasses[c];
        CHECK(w.minLevel == (c ? kWeightClasses[c - 1].maxLevel + 1 : 1));
        CHECK(w.maxLevel - w.minLevel >= 12);
        CHECK(weightClassFor(w.minLevel) == c && weightClassFor(w.maxLevel) == c);
        for (uint32_t seed : {0u, 1u, 2u, 3u, 77u, 0x80000000u, 0xFFFFFFFEu, 0xFFFFFFFFu}) {
            const uint32_t held = tourneySeedFor(seed, c);
            CHECK(held != 0 && tourneyClass(held) == c);
        }
        Game g{StartMode::Hatched, "paypup"};
        g.livePet().level = w.minLevel;
        openBracket(g);
        CHECK(tourneyClass(g.tourneyRun()->seed) == c);
        CHECK(says(g, (std::string(w.name) + " 1/3").c_str(), Pal::INK_DIM));
        g.livePet().level = kTourneyMaxLevel + 40;
        CHECK(tourneyClass(g.tourneyRun()->seed) == c);
    }
    CHECK(weightClassFor(0) == 0 && weightClassFor(kTourneyMaxLevel + 1) == kWeightClassCount - 1);
}

// Reaching the final teaches one of the dock's moves, once each and not before, and says so on the
// bracket and on the verdict after it.
void test_tourney_final_teaches_a_dock_move() {
    Game g{StartMode::Hatched, "paypup"};
    const auto known = [&] {
        int n = 0;
        for (int i = 0; i < kTourneyMoveCount; ++i)
            n += g.petRecord().moves.owns(kTourneyMovePool[i]);
        return n;
    };
    openBracket(g);
    for (int run = 1; run <= kTourneyMoveCount + 1; ++run) {
        if (run > 1) armBracket(g);   // the last verdict was dismissed onto the list
        const int before = known();
        const bool due = before < kTourneyMoveCount;
        for (int bout = 1; bout < kTourneyRounds; ++bout) {
            CHECK(known() == before && !g.tourneyRun()->learnt);
            g.settleTourneyBout(true);
        }
        CHECK(known() == before + due && (g.tourneyRun()->learnt != nullptr) == due);
        const std::string told =
            due ? std::string("LEARNT ") + g.tourneyRun()->learnt->displayName : "";
        if (due) CHECK(says(g, told.c_str(), Pal::INK));
        g.eliminateFromTourney();
        CHECK(known() == before + due);
        if (due) CHECK(says(g, told.c_str(), Pal::INK_DIM));
        tapB(g);
    }
}

// The dock's mods are won there and nowhere else: no area, dive or cache draws one, and the arena
// draws nothing else.
void test_arena_prizes_come_from_the_arena_alone() {
    uint32_t rng = 9;
    std::set<std::string> won;
    for (int i = 0; i < 4000; ++i) {
        CHECK(!arenaOnlyMod(drawAnyMod(reg(), rng)));
        const char* prize = drawArenaMod(reg(), rng);
        CHECK(arenaOnlyMod(prize));
        won.insert(prize);
    }
    CHECK(static_cast<int>(won.size()) == kTourneyModCount);
    for (int a = 0; a < kExplSectors; ++a)
        for (int k = 0; k < area(a).modPoolCount; ++k)
            CHECK(!arenaOnlyMod(area(a).modPoolIds[k]));
    for (const EndlessZoneDef* z : kEndlessZones)
        for (int k = 0; k < z->modPoolCount; ++k) CHECK(!arenaOnlyMod(z->modPoolIds[k]));
}

// SCOUTING a rival names every move and mod they carry, their stat spread and their Exploit, in the
// move's OWN words: it is the builder STAT's LOADOUT uses.
void test_tourney_scout_shows_the_rivals_whole_kit() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.liveOperator().world.sectorCleared[0] = true;
    enterSubmenuId(g, SubmenuId::Expl);
    explPickCategory(g, ExplCat::Arena);
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Tourney);

    // Park on a rival, then HOLD B: the tap starts a bout, the hold opens the sheet.
    // Each step is a full tap: the bracket is a list, so an A never released would
    // repeat under the B hold below and move off the rival.
    while (g.arenaScreen().cursor() == g.tourneyRun()->playerSlot()) {
        g.onButton(press(Button::A));
        g.onButton(lift(Button::A));
    }
    const int scouted = g.arenaScreen().cursor();
    uint32_t t = 0;
    g.onButton(press(Button::B));
    g.tick(t += kScreenHoldMs + kHeartbeatMs);
    g.onButton(lift(Button::B));
    CHECK(g.arenaScreen().view() == TourneyView::Scout);
    CHECK(g.nav() == Game::Nav::Tourney);          // a reader, not a bout

    const TourneyFighter f = tourneyEntrant(g.content(), g.tourneyRun()->seed, scouted);
    const auto rows = g.arenaScreen().scoutRows(g);
    auto namesRow = [&](const char* label) {
        for (const auto& r : rows)
            if (std::strcmp(r.label, label) == 0) return true;
        return false;
    };
    // Every equipped move and mod, by its own displayName.
    for (int i = 0; i < kMaxMoveSlots; ++i)
        if (f.spec.moveIds[i][0])
            CHECK(namesRow(g.content().move(f.spec.moveIds[i])->displayName));
    for (int i = 0; i < kModSlots; ++i)
        if (f.spec.modIds[i][0])
            CHECK(namesRow(g.content().mod(f.spec.modIds[i])->displayName));
    // The stat spread: invisible in a move list, and half of what an opponent is.
    for (int i = 0; i < kLevelStatCount; ++i)
        for (const auto& r : rows)
            if (std::strcmp(r.label, levelStatName(i)) == 0)
                CHECK(fmt("+%d", f.spec.statPoints[i]) == r.tag);
    for (int i = 0; i < kLevelStatCount; ++i) CHECK(namesRow(levelStatName(i)));
    // Each under its own heading.
    for (const char* heading : {"STATS", "EXPLOIT"}) {
        int found = 0;
        for (const auto& r : rows)
            found += r.kind == RowKind::Header && std::strcmp(r.label, heading) == 0;
        CHECK(found == 1);
    }
    // The Exploit it holds, by name. When it fires is the match card's to say.
    CHECK(f.exploit.label && namesRow(f.exploit.label));
    // ...and the trigger is absent from the EXPLOIT row, the only one that could state it. Every
    // other row is a move or mod, and may quote the same number about itself.
    char pct[8];
    std::snprintf(pct, sizeof(pct), "%d%%", f.cue.atHealthPct);
    for (const auto& r : rows)
        if (r.label && f.exploit.label && std::strcmp(r.label, f.exploit.label) == 0)
            CHECK(std::strstr(r.body.c_str(), pct) == nullptr);
    // C returns to the bracket, and the run is untouched by having been read.
    tapC(g);
    CHECK(g.arenaScreen().view() == TourneyView::Bracket && g.tourneyRun());

    // The chord opens the BRIEFING from the same screen, and C closes that too.
    g.onButton(chordAC());
    CHECK(g.arenaScreen().view() == TourneyView::Brief);
    tapC(g);
    CHECK(g.arenaScreen().view() == TourneyView::Bracket);
}

// The bracket opens on the operator's own row, and the sheet a hold opens there is their own
// pet: the kit, level and points it fights with, and the crew's Exploit if there is one.
void test_tourney_scout_of_the_own_row_is_the_own_pet() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.liveOperator().world.sectorCleared[0] = true;
    g.livePet().level = 7;
    openBracket(g);
    g.onButton(lift(Button::A));   // openBracket walks the list with A and leaves it down

    const auto scoutSelf = [&g] {
        g.onButton(press(Button::B));
        g.tick(g.nowMs() + kScreenHoldMs + kHeartbeatMs);
        g.onButton(lift(Button::B));
        CHECK(g.arenaScreen().view() == TourneyView::Scout);
        CHECK(g.arenaScreen().cursor() == g.tourneyRun()->playerSlot());
    };
    scoutSelf();
    CHECK(g.arenaScreen().scouted().spec.level == 7);
    CHECK(std::strcmp(g.arenaScreen().scouted().spec.creatureId, "bruinforce") == 0);
    const auto rows = g.arenaScreen().scoutRows(g);
    auto own = buildLoadoutRows(g.content(), g.petRecord().moves, g.petRecord().mods,
                                g.petRecord().creature->stage);
    addLineTrait(own, g.petRecord().creature->line);
    CHECK(!own.empty() && rows.size() == own.size() + 1 + kLevelStatCount);   // no crew
    for (size_t i = 0; i < own.size() && i < rows.size(); ++i)
        CHECK(std::strcmp(rows[i].label, own[i].label) == 0);
    tapC(g);

    g.liveOperator().crewIndex = 0;
    scoutSelf();
    CHECK(g.arenaScreen().scouted().exploit.kind == crew(0)->exploit.kind);
    // The sheet's last row is that Exploit, described in the crew's own words.
    const ProseRow last = g.arenaScreen().scoutRows(g).back();
    CHECK(std::strcmp(last.label, crew(0)->exploit.name) == 0);
    CHECK(std::strcmp(last.tag, crewExploitTag(crew(0)->exploit.kind)) == 0);
    CHECK(std::strcmp(last.body.c_str(), effectText(crew(0)->exploit).c_str()) == 0);
}

// A bracket is four bytes plus a bitmask, so it has to survive a reboot exactly,
// otherwise a run resumed after a power cycle would be a different tournament.
void test_tourney_run_survives_a_reboot() {
    SaveData d;
    d.tourney.seed = 0xABCD1234u;
    d.tourney.alive = 0x5A;
    d.tourney.round = 2;
    d.tourney.phase = static_cast<uint8_t>(TourneyPhase::Champion);
    SaveData back;
    CHECK(deserializeSave(serializeSave(d), back));
    CHECK(back.tourney.seed == d.tourney.seed);
    CHECK(back.tourney.alive == d.tourney.alive);
    CHECK(back.tourney.round == d.tourney.round);
    CHECK(back.tourney.phase == d.tourney.phase);
}

// A bracket is fought by the pet that entered it. Deploying another one ends the run as laying
// an egg does, and either confirm says so first, but only while there is a run to lose.
void test_tourney_run_ends_when_the_pet_changes() {
    const auto confirmText = [](Game& g) {
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        return finds(fb, "ENDS YOUR ARENA RUN.", palColor(Pal::WARN));
    };
    const auto enterRun = [](Game& g) {
        openBracket(g);
        CHECK(g.tourneyRun() && g.tourneyRun()->phase == TourneyPhase::Ready);
        tapC(g);                                     // leaving the arena keeps the run
        tapC(g);
        CHECK(g.nav() == Game::Nav::Cursor);
    };
    for (const bool egg : {false, true})
        for (const bool running : {false, true}) {
            Game g{StartMode::Hatched, "paypup"};
            g.stockRack("tadpoll");
            if (running) enterRun(g);
            if (egg) {
                enterSubmenuId(g, SubmenuId::Arch);
                g.onButton(press(Button::B));        // NEW EGG
            } else {
                enterArchStoredPet(g, "tadpoll");
            }
            CHECK(!confirmText(g));
            g.onButton(press(Button::B));            // the confirm, on CANCEL
            CHECK(confirmText(g) == running);
            g.onButton(press(Button::B));            // cancelled: the run stands
            CHECK((g.tourneyRun() != nullptr) == running);
            g.onButton(press(Button::B));
            g.onButton(press(Button::A));
            g.onButton(press(Button::B));
            CHECK(!g.tourneyRun());
            if (!egg) CHECK(std::strcmp(g.pet()->id, "tadpoll") == 0);
        }

    // RELEASE lets a shelf pet go and leaves the entrant alone. A verdict is no run to lose.
    Game g{StartMode::Hatched, "paypup"};
    g.stockRack("tadpoll");
    enterRun(g);
    enterArchStoredPet(g, "tadpoll");
    g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    CHECK(!confirmText(g));
    g.onButton(press(Button::A));
    g.onButton(press(Button::B));
    CHECK(g.rackCount() == 0 && g.tourneyRun());
    g.stockRack("tadpoll");
    g.eliminateFromTourney();
    enterArchStoredPet(g, "tadpoll");
    g.onButton(press(Button::B));
    CHECK(!confirmText(g));
}

// The bracket settles the operator's own bout: a win puts the rival out, halves the field and
// seats the next one, up to the title; anything else ends the run where it stood.
void test_tourney_bracket_settles_its_own_bouts() {
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        TourneyRun won = TourneyRun::drawn(reg(), seed);
        won.seatOpponent(reg());
        const int me = won.playerSlot();
        for (int round = 0; round < kTourneyRounds; ++round) {
            CHECK(won.phase == TourneyPhase::Ready && won.round == round);
            CHECK(tourneyAliveCount(won.alive) == (kTourneySlots >> (round + 1)) + 1);
            const int rival = won.opponentSlot();
            CHECK(rival >= 0 && won.opponent.spec.creatureId[0]);
            TourneyRun lost = won;
            lost.settleBout(reg(), false);
            CHECK(lost.phase == TourneyPhase::Eliminated && lost.round == round);
            CHECK(!(lost.alive & (1u << me)) && (lost.alive & (1u << rival)));
            CHECK(lost.opponentSlot() < 0 && !lost.opponent.spec.creatureId[0]);
            won.settleBout(reg(), true);
            CHECK(!(won.alive & (1u << rival)) && (won.alive & (1u << me)));
        }
        CHECK(won.phase == TourneyPhase::Champion && tourneyAliveCount(won.alive) == 1);
        CHECK(won.opponentSlot() < 0);
    }
}

// The run maps itself to the save: a zero seed is no run, a stale round or phase byte
// loads as a run that can still be played, and a fresh draw is one waiting on round one. In a
// game, a verdict survives a reboot and dismissing it drops the run.
void test_tourney_run_maps_itself_and_is_dropped_on_dismissal() {
    CHECK(!TourneyRun::loaded(SaveTourney{}));
    const TourneyRun fresh = TourneyRun::drawn(reg(), 0);
    CHECK(fresh.seed != 0 && fresh.round == 0 && fresh.phase == TourneyPhase::Ready);
    SaveTourney stale;
    stale.seed = 77;
    stale.alive = 0xFF;
    stale.round = 9;
    stale.phase = 9;
    const std::optional<TourneyRun> r = TourneyRun::loaded(stale);
    CHECK(r && r->seed == 77 && r->round == kTourneyRounds - 1);
    CHECK(r->phase == TourneyPhase::Ready);
    const SaveTourney back = r->saved();
    CHECK(back.seed == 77 && back.round == kTourneyRounds - 1 && back.phase == 0);
    stale.round = kTourneyRounds;                 // the first round there is not
    CHECK(TourneyRun::loaded(stale)->round == kTourneyRounds - 1);
    // Nobody left to face and no verdict: a run that could never be finished is not one.
    stale.alive = static_cast<uint8_t>(1u << tourneyPlayerSlot(stale.seed));
    CHECK(!TourneyRun::loaded(stale));
    // Everything a run holds comes back, and each verdict as itself.
    for (const TourneyPhase phase :
         {TourneyPhase::Ready, TourneyPhase::Eliminated, TourneyPhase::Champion}) {
        TourneyRun was;
        was.seed = 77;
        was.alive = 0xFE;
        was.round = 1;
        was.phase = phase;
        const std::optional<TourneyRun> is = TourneyRun::loaded(was.saved());
        CHECK(is && is->seed == 77 && is->alive == 0xFE && is->round == 1 && is->phase == phase);
    }

    MemSaveStore store;
    {
        Game g(StartMode::Hatched, "bruinforce", &store);
        openBracket(g);
        g.eliminateFromTourney();
        CHECK(g.saveNow());
    }
    Game g(StartMode::Hatched, "bruinforce", &store);
    CHECK(g.tourneyRun() && g.tourneyRun()->phase == TourneyPhase::Eliminated);
    CHECK(g.tourneyRun()->opponentSlot() < 0);
    enterSubmenuId(g, SubmenuId::Expl);
    armBracket(g);                                // resumes on the verdict
    CHECK(g.nav() == Game::Nav::Tourney);
    tapB(g);                                      // dismissed
    CHECK(!g.tourneyRun());
}

// The bracket belongs to the pet that entered it: neither RESET PET nor losing the pet
// hands it to the next one.
void test_bracket_ends_with_its_pet() {
    {
        Game g{StartMode::Hatched, "bruinforce"};
        openBracket(g);
        g.resetToHatch();
        CHECK(!g.tourneyRun());
    }
    Game g{StartMode::Hatched, "bruinforce"};
    openBracket(g);
    tapC(g);
    g.model().setCareMistakes(kCareDying);
    uint32_t t = 0;
    g.tick(t += 1000);
    g.tick(t += kCsfDyingGraceMs);
    CHECK(g.nav() == Game::Nav::ModalCSF);
    for (int i = 0; i < kCsfHoldBeats; ++i) g.tick(t += kHeartbeatMs);
    tapB(g);
    CHECK(g.nav() != Game::Nav::ModalCSF && !g.tourneyRun());
}
