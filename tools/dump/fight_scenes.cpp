#include "scenes.h"

#include "core/app/game_internal.h"

namespace mal::dump {

void simBattleScene(Session& session) {
    session.enterSlot(SubmenuId::Mods);
    // Hub -> PRACTISE (row 2), which opens straight into the dummy-tier pick.
    session.tap(Button::A, 2);
    session.press(Button::B);
    // "fight" takes the tier and runs the real fight: unlike the `combat` flag's
    // dev hook, this enters through Game::buildPlayerCombatant, so buffs carried
    // in from outside (a Backup Drive shield, the ally buff) are on the combatant.
    if (session.on("fight")) {
        session.press(Button::B);
        session.run(4);
        session.run(session.num("anim:"), kCombatAnimMs);
        if (session.on("stats"))
            session.press(Button::B);
    }
}

void combatScene(Session& session) {
    Game& game = session.game;
    if (session.on("crew")) {           // enlist so the picker grows a crew row
        game.setHomeNetwork(0x001122334455ull, "HOME_ROUTER");
        game.joinCrew(0);
    }
    game.startDummyFight(Combat::Stakes::Safe);
    session.run(4);
    if (session.on("override")) {       // open the A+C override picker
        session.chord();
        // The picker is two levels: it opens on the bands this fight has, and
        // "band:<n>" walks A to the n-th of them and B into its rows.
        if (const int band = session.num("band:", -1); band >= 0) {
            session.tap(Button::A, band);
            session.press(Button::B);
        }
    }
    // B CYCLES the mid-combat panel (closed -> VS -> KIT -> closed), so "stats"
    // lands on page 1 and "kit" presses through to page 2.
    if (session.on("stats") || session.on("kit"))
        session.press(Button::B);
    if (session.on("kit")) session.press(Button::B);
}

// A duel: its opening card, or the verdict it closes on. The rival is a second Game across
// a radio made of two function calls.
void versusScene(Session& session) {
    Game& game = session.game;
    session.clock += kHeartbeatMs;
    const uint8_t macs[2][6] = {{2, 0, 0, 0, 0, 1}, {2, 0, 0, 0, 0, 2}};
    const uint8_t ap[6] = {2, 1, 1, 1, 1, 1};
    static Game rival{StartMode::Hatched,
                      session.on("apex") ? "goliauth" : "pingcub"};
    const bool caught = session.on("caught");
    if (session.on("win"))
        for (int& p : game.livePet().statPoints) p = 60;
    Game* const both[2] = {&game, &rival};
    for (int i = 0; i < 2; ++i) {
        Game& g = *both[i];
        g.setLocalRadioMac(macs[i]);
        g.setLinkMode(LinkMode::On);
        g.setHomeNetwork(packPeerKey(ap), "HOMENET");
        g.joinCrew(i);
        g.tick(session.clock);
        for (int n = 0; n < 40 && !g.linkScreenOpen(); ++n) {
            if (n == 0) g.onButton({Button::A, true, true});
            g.onButton({hackerCarouselSlots()[g.cursor()].id == HackerSlotId::Link &&
                                g.nav() == Game::Nav::Cursor
                            ? Button::B
                            : Button::A,
                        true, false});
        }
    }
    rival.setHackerTag("NETRUNNER_99");
    if (caught || session.on("chase")) {
        Game& holder = caught ? game : rival;
        holder.setAuditCaptureEnabled(true);
        holder.registerHandshake(ap);
    }
    for (int i = 0; i < 2; ++i) {
        PeerHello h;
        both[1 - i]->buildPeerHello(&h);
        both[i]->meetPeer(packPeerKey(macs[1 - i]), h);
    }
    Game& challenger = caught ? rival : game;
    challenger.linkPlay().challenge(challenger, packPeerKey(macs[caught ? 0 : 1]));
    for (int round = 0; round < 6 && !game.linkPlay().fighting(); ++round)
        for (int i = 0; i < 2; ++i) {
            uint8_t to[6], buf[kPvpFrameCap];
            size_t len = 0;
            while (both[i]->linkPlay().takeOut(to, buf, sizeof(buf), &len))
                both[1 - i]->linkPlay().onFrame(*both[1 - i], macs[i], buf, len);
            both[1 - i]->linkPlay().accept(*both[1 - i]);
        }
    if (session.on("verdict")) {
        while (game.fight().introLeft > 0) session.run(1, kCombatAnimMs);
        while (game.combat().outcome() == Combat::Outcome::Ongoing)
            session.press(Button::A);
        session.press(Button::B);
    }
    session.run(session.beats, kCombatAnimMs);
}

} // namespace mal::dump
