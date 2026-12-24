#include "scenes.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/app/game_internal.h"
#include "core/render/font.h"      // textWidth: picking the widest of a table

namespace mal::dump {

namespace {

// Bounds on a search, so a roll that never comes up ends the dump rather than hanging it.
constexpr int kWalkMaxSteps = 600;
constexpr int kFightMaxBeats = 800;
constexpr int kGuardianMaxTries = 200;

// The longest flavor line the walk composes: a Sealed Cache find naming the widest findable
// cache and the screen it opens on. Which event a step rolls is not something a scene can
// ask for, so this states the line rather than walking until one turns up.
void stateWidestCacheFind(Game& game) {
    const ItemDef* widest = nullptr;
    for (const ItemDef* it : game.content().allItems()) {
        if (it->use != ItemDef::Use::OpenContainer || it->cache.findWeight <= 0) continue;
        if (!widest || textWidth(it->displayName) > textWidth(widest->displayName))
            widest = it;
    }
    if (!widest) return;
    char flavor[48];
    std::snprintf(flavor, sizeof(flavor), "%s - OPEN IN VAULT (A+C)", widest->displayName);
    game.setWalkFlavor(flavor);
}

// Arms a sub-area, which drops the game back to the IDLE habitat with the explore badge
// live. There is no walk screen: a step is driven from there (ping).
//
// "sector:<n>" arms that area with every one before it beaten, and "deep" is area 2: area
// 0's wild roster fields nothing but the innate Quick Jab, so anything that depends on the
// rival's KIT (the combat outro's two dissolves) has nothing to show there. "sector:dive"
// arms the DeepWeb Dive instead, which is what a fight in the shaft needs to stand on it.
void armWalk(Session& session) {
    Game& game = session.game;
    markEveryStoryRead(game);
    if (session.on("refarm")) game.liveOperator().world.subCleared[0][0] = true;
    if (session.on("sector:dive")) {
        clearAreas(game, kAreaCount);
        game.startDeepWebDive();
    } else {
        int sector = session.num("sector:", session.on("deep") ? 2 : 0);
        if (sector >= kAreaCount) sector = kAreaCount - 1;
        clearAreas(game, sector);
        // The ladder is nested: the first B expands the focused sector, the second arms the
        // sub-area the cursor lands on.
        session.enterExplCat(ExplCat::Story);
        session.tap(Button::A, sector);
        session.press(Button::B);
        session.press(Button::B);
    }
    // "refarm" arms a sub-area that is already CLEARED, which is the badge's other hands-off
    // read: there is no boss left to unlock, so the right field counts down to the rung
    // auto-progress steps to next.
    if (session.on("refarm")) game.setWalkStreak(kExploreStreakToBoss - 3);
    // After arming, which clears the line the way a fresh walk does.
    if (session.on("cachefind")) stateWidestCacheFind(game);
}

// A deterministic single step: the control chord opens on PING, which fires the next
// guaranteed event NOW.
void ping(Session& session) {
    session.chord();
    session.press(Button::B);
}

// AUTO-PROGRESS is two rows below PING on the same overlay.
void armAutoProgress(Session& session) {
    session.chord();
    session.tap(Button::A, 2);
    session.press(Button::B);
}

// What the walk does with a wild that stops it. A Sinkhole Trap is the third choice on the
// encounter screen, and costs nothing but the trap.
enum class MeetWild : uint8_t { Fight, Sinkhole };

// One step of the walk: settles whatever screen it has stopped on, or pings for the next
// event when it is on none.
//
// Every screen an event can land on is answered here, because the fallback is `ping`, and
// the A+C chord on anything but the armed habitat opens the Hacker face instead of stepping:
// one unhandled screen and the walk stops for good.
void stepWalk(Session& session, MeetWild meet) {
    switch (session.game.nav()) {
        case Game::Nav::Encounter:
            if (meet == MeetWild::Sinkhole) session.tap(Button::A, 2);
            session.press(Button::B);
            break;
        case Game::Nav::Wifi:
        case Game::Nav::PostEncounter:
            session.press(Button::B);
            break;
        case Game::Nav::Shop:
        case Game::Nav::ModShop:
            session.tap(Button::C);
            break;
        case Game::Nav::Combat:
            session.runFight(kFightMaxBeats);
            session.press(Button::B);
            break;
        default:
            ping(session);
            break;
    }
}

// Walks on until `arrived`.
template <typename Arrived>
void walkUntil(Session& session, MeetWild meet, Arrived arrived) {
    for (int i = 0; i < kWalkMaxSteps && !arrived(); ++i) stepWalk(session, meet);
}

// An armed walk with traps to spare, so every wild on the way is bypassed.
void armTrappedWalk(Session& session) {
    armWalk(session);
    session.game.inventory().add("sinkhole_trap", 20);
}

// Ticks a screen's own animation clock `beats` times, stopping if a hands-off hold resolves
// the event off the screen underneath the scene.
template <typename StillUp>
void animate(Session& session, uint32_t stepMs, StillUp stillUp) {
    for (int i = 0; i < session.beats && stillUp(); ++i) session.run(1, stepMs);
}

void walkToStorefront(Session& session, Game::Nav storefront) {
    armTrappedWalk(session);
    walkUntil(session, MeetWild::Sinkhole, [&] { return session.game.nav() == storefront; });
}

} // namespace

// The armed habitat. "auto" runs auto-progress on it, which turns the EXPL globe on the
// shelf: pass a `beats` count to land on a particular frame of the spin.
void exploreScene(Session& session) {
    armWalk(session);
    if (!session.on("auto")) return;
    armAutoProgress(session);
    session.tap(Button::C);              // back to the habitat
}

// The A+C control overlay, resting on its first row, or with AUTO-PROGRESS armed ("auto").
void exploreCtlScene(Session& session) {
    armWalk(session);
    session.game.inventory().add("access_token", 1);   // so WARP shows enabled
    if (session.on("auto")) armAutoProgress(session);
    else session.chord();
}

// The warp-key picker, holding both keys. "tokenonly" holds just the Access Token, so the
// rest row draws dimmed.
void warpScene(Session& session) {
    armWalk(session);
    session.game.inventory().add("access_token", 1);
    if (!session.on("tokenonly")) session.game.inventory().add("safe_mode_key", 1);
    session.chord();
    session.tap(Button::A);              // PING -> WARP
    session.press(Button::B);
}

void encounterScene(Session& session) {
    armWalk(session);
    walkUntil(session, MeetWild::Fight,
              [&] { return session.game.nav() == Game::Nav::Encounter; });
}

// A REAL wild fight, which is the only one whose KIT page can mark a prize. BOTH navs end
// the walk, because `ping`'s second press doubles as the Encounter's own Fight key: a step
// that rolls an encounter often arrives already IN the fight.
void wildCombatScene(Session& session) {
    armWalk(session);
    walkUntil(session, MeetWild::Fight, [&] {
        return session.game.nav() == Game::Nav::Encounter ||
               session.game.nav() == Game::Nav::Combat;
    });
    if (session.game.nav() == Game::Nav::Encounter) session.press(Button::B);
    session.run(4);
    // B cycles the mid-fight panel, as in the `combat` scene.
    if (session.on("stats") || session.on("kit")) session.press(Button::B);
    if (session.on("kit")) session.press(Button::B);
}

// The Wi-Fi network event. Which discovery it resolves is the thing the pet does to the
// network glyph (FX_ABSORB): the bare word queues nothing, which is the empty-queue beat;
// "new"/"fond"/"hometurf" seed the ledger so the sighting lands that way.
void wifiScene(Session& session) {
    Game& game = session.game;
    armTrappedWalk(session);
    const bool home = session.on("hometurf");
    const bool known = home || session.on("fond");
    if (known) {
        // inTopN is a RANK, so "fond" needs a crowd above it to be outside the favourites
        // and "hometurf" needs to sit at the head of one.
        const uint64_t seen = 0x02'00'00'00'00'01ull;
        game.airwaves().rememberNetwork(seen, "THE_PROMISED_LAN", home ? 99 : 1);
        for (int i = 0; i < kNetDiscoveryTopFavoritesCount + 2; ++i) {
            char name[24];
            std::snprintf(name, sizeof(name), "NEIGHBOUR_%d", i);
            game.airwaves().rememberNetwork(seen + 0x100ull * (i + 1), name, 20 + i);
        }
    }
    if (known || session.on("new")) {
        const uint8_t bssid[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
        game.registerNetwork(bssid, "THE_PROMISED_LAN");
    }
    const auto atWifi = [&] { return game.nav() == Game::Nav::Wifi; };
    walkUntil(session, MeetWild::Sinkhole, atWifi);
    // The event opens at its own beat 0, so `beats` is spent again inside it to land on a
    // frame of the absorb, on the dissolve's clock.
    animate(session, kFxAnimMs, atWifi);
}

namespace {

// Summons guardians until one opens on the screen the scene wants. The welcome is ROLLED
// (game_shiboleet.cpp), so a band is reached by asking until it comes up rather than by
// forcing it. The HAIL is where every band opens, so a scene that only wants that one stops
// at the first.
//
// "refused" and "boon" are the two bands that never ask anything: the refusal's verdict,
// which has to make a boss out of nowhere legible, and the boon's, which is what fluency is
// FOR (pair it with a high `sigils:` or the search will not find one).
void summonGuardian(Session& session) {
    Game& game = session.game;
    const bool silent = session.on("refused") || session.on("boon");
    const auto want = session.on("refused") ? Game::ShiboleetWelcome::Affront
                                          : Game::ShiboleetWelcome::Boon;
    for (int i = 0; i < kGuardianMaxTries && game.nav() != Game::Nav::Shiboleet; ++i) {
        game.startShiboleet();
        if (session.on("hail")) return;
        if (silent) {
            if (game.shiboleetMeeting().welcome != want) continue;
            session.press(Button::B);
            return;
        }
        session.press(Button::B);        // hail -> the band's screen
        if (game.nav() == Game::Nav::ShiboleetVerdict) session.press(Button::B);
        if (game.nav() == Game::Nav::Combat) {
            session.runFight(kFightMaxBeats);
            session.press(Button::B);
        }
        if (game.nav() == Game::Nav::PostEncounter) session.press(Button::B);
        if (!game.exploreWalk().active) game.startExplore(0, 0);
    }
}

// The VERDICT is what the focused reply earns. "wrong" steps the cursor OFF the true row
// first, which is the half of the pair worth looking at hardest: a displeased guardian is
// drawn in WARN and leads to a fight, so it is the screen the dual-coding gate has to hold.
void answerRiddle(Session& session) {
    const Game& game = session.game;
    if (session.on("wrong"))
        for (int i = 0; i < kRiddleReplies &&
                        game.shiboleetScreen().row() == game.shiboleetMeeting().trueRow();
             ++i)
            session.tap(Button::A);
    session.press(Button::B);
}

} // namespace

// The guardian's riddle, drawn in the CANT. "sigils:<n>" sets how much of it reads: at 0 the
// panel is a wall of nonsense, and every sigil turns one more letter of it into itself.
void shiboleetScene(Session& session) {
    Game& game = session.game;
    armTrappedWalk(session);
    for (int s = session.num("sigils:"); s > 0; --s) game.liveOperator().cant.learnNextSigil();
    summonGuardian(session);
    if (session.on("verdict") && game.nav() == Game::Nav::Shiboleet) answerRiddle(session);
    // "fight" carries on into the guardian's own COMBAT, the other screen its swarm is drawn
    // on. The stage runs on kCombatAnimMs, which is also the clock the swarm steps on there.
    if (session.on("fight")) {
        for (int i = 0; i < 8 && game.nav() != Game::Nav::Combat; ++i) session.press(Button::B);
        animate(session, kCombatAnimMs, [&] { return game.nav() == Game::Nav::Combat; });
    }
    // `beats` steps the guardian's SWARM, which is what actually moves on these screens, on
    // the FX clock. Four of those per heartbeat also means a scene can run the flock well
    // into its shape before the screen's own hands-off hold resolves out from under it.
    animate(session, kFxAnimMs, [&] {
        return game.nav() == Game::Nav::Shiboleet || game.nav() == Game::Nav::ShiboleetHail ||
               game.nav() == Game::Nav::ShiboleetVerdict;
    });
}

// The rank-up celebration on the idle badge. The operator starts one network short of the
// first rank with one sighting queued, which the walk's next Wi-Fi event resolves. The walk
// stops at the hand-back that shows the line, because the next event's own line replaces it.
void rankScene(Session& session) {
    setNetworksSeen(session.game, kHackerRankXpPerRank / kHackerRankXpPerNetwork - 1);
    const uint8_t bssid[6] = {0xAB, 0xCD, 0xEF, 0x00, 0x00, 0x01};
    session.game.registerNetwork(bssid, "TestNet");
    armTrappedWalk(session);
    walkUntil(session, MeetWild::Sinkhole,
              [&] { return wordAfter(session.game.exploreWalk().flavor, "RANK UP") != nullptr; });
}

void shopScene(Session& session) { walkToStorefront(session, Game::Nav::Shop); }

// "full" fills the mod pool to modStorageCap(), which is the state the HAVE n/cap column and
// the STORAGE FULL buy reason exist for.
void modShopScene(Session& session) {
    Game& game = session.game;
    walkToStorefront(session, Game::Nav::ModShop);
    if (!session.on("full")) return;
    for (int i = 0; i < game.shop()->listingCount(); ++i)
        for (int k = 0; k < game.modStorageCap(); ++k)
            game.grantMod(game.shop()->listing(i)->id);
}

// A wild fight ridden to a WIN and held ON the combat screen for `beats`, so the frame lands
// inside the beaten rival's dissolve rather than past it. Which dissolve plays is the pet's
// own kit against the rival's (Game::rivalFieldsUnknownMove): "known" grants the rival's
// moves first, which is what turns the absorb back into a shred.
void outroScene(Session& session) {
    Game& game = session.game;
    armWalk(session);
    const auto inFight = [&] { return game.nav() == Game::Nav::Combat; };
    for (int i = 0; i < kWalkMaxSteps; ++i) {
        if (!inFight()) {
            stepWalk(session, MeetWild::Fight);
            continue;
        }
        if (session.on("known"))
            for (const MoveDef* m : game.combat().enemy().moves)
                if (m && m->id) game.livePet().moves.grant(m->id);
        session.runFight(kFightMaxBeats);
        if (game.combat().outcome() == Combat::Outcome::Win) break;
        // A loss has no outro: keep walking until one is won.
        for (int k = 0; k < kExploreRevealHoldBeats + 2 && inFight(); ++k) session.run(1);
    }
    animate(session, kFxAnimMs, inFight);
}

// A wild fight ridden to resolution and left to its own hands-off auto-dismiss, which lands
// the frame on the post-encounter STATUS overlay: the captured frame IS the readout.
void postEncounterScene(Session& session) {
    armWalk(session);
    const auto inFight = [&] { return session.game.nav() == Game::Nav::Combat; };
    walkUntil(session, MeetWild::Fight, inFight);
    session.runFight(kFightMaxBeats);
    for (int k = 0; k < kExploreRevealHoldBeats + 4 && inFight(); ++k) session.run(1);
}

} // namespace mal::dump
