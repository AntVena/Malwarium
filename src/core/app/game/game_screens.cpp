// game_screens.cpp: the per-screen table (Game::ScreenRow). A row says only where its screen
// differs from most. The menu tree's two levels answer by the entered slot (onSubmenu, onDetail).
#include "core/app/game.h"
#include "core/app/game_internal.h"

#include <iterator>

namespace mal {

template <auto Screen>
void Game::pressScreen(Game& g, const ButtonEvent& ev) {
    (g.*Screen).onButton(g, ev);
}

template <auto Screen>
void Game::drawScreen(const Game& g, Framebuffer& fb) {
    (g.*Screen).draw(fb, g);
}

template <auto Screen>
Game::ListTarget Game::screenListOf(const Game&) {
    return screenList<Screen>();
}

template <auto Screen>
constexpr Game::ScreenRow Game::page(Nav nav) {
    return ScreenRow{nav, pressScreen<Screen>, drawScreen<Screen>};
}

namespace {

// Rows in Nav's order, so the row for a Nav is found by its value. Checked below.
template <typename Row, size_t N>
constexpr bool inNavOrder(const Row (&rows)[N]) {
    for (size_t i = 0; i < N; ++i)
        if (static_cast<size_t>(rows[i].nav) != i) return false;
    return true;
}

}  // namespace

const Game::ScreenRow& Game::screenRow(Nav n) {
    using G = Game;
    using Ev = ButtonEvent;
    using Fb = Framebuffer;
    // A played board spends all three buttons on itself, so its RULES page is on the chord.
    static constexpr auto rulesChord = [](G& g, const Ev&) { g.toggleGameBrief(); };
    static constexpr auto homeChord = [](G& g, const Ev&) { g.onHomeChord(); };
    static constexpr ScreenRow kScreens[] = {
        ScreenRow{Nav::Idle, [](G& g, const Ev& e) { g.onIdle(e); },
                  [](const G& g, Fb& fb) { g.drawHome(fb, -1); }}
            .steps([](G& g) { g.stepHomeBeat(); })
            .onChord(homeChord),
        ScreenRow{Nav::Cursor, [](G& g, const Ev& e) { g.onCursor(e); },
                  [](const G& g, Fb& fb) { g.drawHome(fb, g.cursor_); }}
            .onChord(homeChord)
            .idles(MenuIdle::Collapses),
        ScreenRow{Nav::Submenu, [](G& g, const Ev& e) { g.onSubmenu(e); },
                  [](const G& g, Fb& fb) { g.drawSubmenu(fb); }}
            .idles(MenuIdle::BySlot)
            .walksList([](const G& g) { return g.submenuListTarget(); })
            .holdsB([](const G& g) { return g.submenuHoldTarget(); }),
        ScreenRow{Nav::Detail, [](G& g, const Ev& e) { g.onDetail(e); },
                  [](const G& g, Fb& fb) { g.drawDetail(fb); }}
            .idles(MenuIdle::BySlot)
            .walksList([](const G& g) { return g.detailListTarget(); })
            .holdsB([](const G& g) { return g.detailHoldTarget(); }),
        ScreenRow{Nav::Process, [](G& g, const Ev& e) { g.maintScreen_.onProcess(g, e); },
                  [](const G& g, Fb& fb) { g.maintScreen_.drawProcess(fb, g); }}
            .steps([](G& g) { g.stepProcessBeat(); }),
        page<&G::feedingScreen_>(Nav::ModalFeeding)
            .steps([](G& g) { g.stepFeedingBeat(); })
            .sweeps(FxSweep::Dissolve),
        page<&G::lockoutScreen_>(Nav::ModalLockout).keepsChaserOut(),
        page<&G::lineSelect_>(Nav::ModalLineSelect)
            .walksList(screenListOf<&G::lineSelect_>)
            .keepsChaserOut(),
        page<&G::eggPickScreen_>(Nav::ModalEggPick).onChord(rulesChord).keepsChaserOut(),
        // It can open with seconds left on the egg, which would hatch in the middle of it.
        page<&G::hatchReveal_>(Nav::ModalHatchReveal)
            .steps([](G& g) { g.hatchReveal_.tick(g); })
            .holdsEgg()
            .keepsChaserOut(),
        page<&G::evolve_>(Nav::ModalEvolve)
            .steps([](G& g) { g.evolve_.tick(); })
            .keepsLockoutOut()
            .keepsChaserOut(),
        page<&G::csf_>(Nav::ModalCSF)
            .steps([](G& g) { g.csf_.tick(); })
            .keepsLockoutOut()
            .keepsChaserOut(),
        // The chord opens the Exploit picker.
        page<&G::fightScreen_>(Nav::Combat)
            .steps([](G& g) { g.fightScreen_.beat(g); })
            .onChord(pressScreen<&G::fightScreen_>)
            .sweeps(FxSweep::FightOutro),
        page<&G::exploreControl_>(Nav::ExploreControl)
            .walksList(screenListOf<&G::exploreControl_>),
        page<&G::wifiScreen_>(Nav::Wifi)
            .steps([](G& g) { g.stepEventHold(kExploreRevealHoldBeats, &G::resolveWifiOutcome); })
            .sweeps(FxSweep::Dissolve),
        page<&G::shop_>(Nav::Shop)
            .steps([](G& g) { g.stepEventHold(kExploreDecisionHoldBeats, &G::leaveShop); })
            .walksList(screenListOf<&G::shop_>),
        page<&G::shop_>(Nav::ModShop)
            .steps([](G& g) { g.stepEventHold(kExploreDecisionHoldBeats, &G::leaveShop); })
            .walksList(screenListOf<&G::shop_>),
        page<&G::warpPicker_>(Nav::WarpPicker)
            .idles(MenuIdle::Collapses)
            .walksList(screenListOf<&G::warpPicker_>),
        ScreenRow{Nav::RollbackPicker,
                  [](G& g, const Ev& e) { g.statPicker_.onRollback(g, e); },
                  [](const G& g, Fb& fb) { g.statPicker_.drawRollback(fb, g); }}
            .idles(MenuIdle::Collapses)
            .walksList([](const G&) -> ListTarget {
                return {[](G& g, int dir) { g.statPicker_.stepRollback(g, dir); },
                        [](G& g) { g.statPicker_.onRollback(g, kTapC); }};
            }),
        ScreenRow{Nav::RepartitionPicker,
                  [](G& g, const Ev& e) { g.statPicker_.onRepartition(g, e); },
                  [](const G& g, Fb& fb) { g.statPicker_.drawRepartition(fb, g); }}
            .idles(MenuIdle::Collapses)
            .walksList([](const G&) -> ListTarget {
                return {[](G& g, int dir) { g.statPicker_.stepRepartition(g, dir); },
                        [](G& g) { g.statPicker_.onRepartition(g, kTapC); }};
            }),
        ScreenRow{Nav::CacheYield, [](G& g, const Ev& e) { g.vault_.onReveal(g, e); },
                  [](const G& g, Fb& fb) { g.vault_.drawReveal(fb, g); }},
        ScreenRow{Nav::BulkYield, [](G& g, const Ev& e) { g.vault_.onBulkReveal(g, e); },
                  [](const G& g, Fb& fb) { g.vault_.drawBulkReveal(fb, g); }}
            .walksList([](const G&) -> ListTarget {
                return {[](G& g, int dir) { g.vault_.stepBulkReveal(dir); },
                        [](G& g) { g.vault_.onBulkReveal(g, kTapC); }};
            }),
        page<&G::postEncounter_>(Nav::PostEncounter),
        // The played boards step on faster clocks of their own (tickAnimClocks).
        page<&G::stackerScreen_>(Nav::Stacker).onChord(rulesChord),
        page<&G::fraggerScreen_>(Nav::Fragger).onChord(rulesChord),
        // The three hatch boards are priced or paid in the egg's clock, so it stands still.
        page<&G::isolationScreen_>(Nav::Isolation)
            .onChord(rulesChord)
            .holdsEgg()
            .keepsChaserOut(),
        page<&G::chromaScreen_>(Nav::Chroma).onChord(rulesChord).holdsEgg().keepsChaserOut(),
        page<&G::decryptionScreen_>(Nav::Decryption)
            .onChord(rulesChord)
            .holdsEgg()
            .keepsChaserOut(),
        // Its ticket is spent and it cannot be left, so a Lockout here would destroy a found
        // item. The chord drops a letter being carried, and otherwise opens the rules.
        page<&G::cryptogramScreen_>(Nav::Cryptogram)
            .onChord(pressScreen<&G::cryptogramScreen_>)
            .keepsLockoutOut(),
        ScreenRow{Nav::ArcadeResult, [](G& g, const Ev& e) { g.arcadeScreen_.onResult(g, e); },
                  [](const G& g, Fb& fb) { g.arcadeScreen_.drawResult(fb, g); }},
        // The chord opens the BRIEFING.
        page<&G::arena_>(Nav::Tourney)
            .onChord(pressScreen<&G::arena_>)
            .walksList([](const G& g) {
                return g.arena_.bracketIsList(g) ? screenList<&G::arena_>() : ListTarget{};
            })
            .holdsB([](const G&) { return screenHold<&G::arena_>(); }),
        ScreenRow{Nav::ShiboleetHail, [](G& g, const Ev& e) { g.shiboleet_.onHail(g, e); },
                  [](const G& g, Fb& fb) { g.shiboleet_.drawHail(fb, g); }}
            .steps([](G& g) { g.stepEventHold(kShiboleetHailHoldBeats, &G::openShiboleetWelcome); })
            .sweeps(FxSweep::Swarm),
        // Silence is an answer, the wrong one. A starts the hold over, so nobody still reading
        // is timed out.
        ScreenRow{Nav::Shiboleet, [](G& g, const Ev& e) { g.shiboleet_.onRiddle(g, e); },
                  [](const G& g, Fb& fb) { g.shiboleet_.drawRiddle(fb, g); }}
            .steps([](G& g) {
                g.stepEventHold(kShiboleetReplyHoldBeats, &G::leaveShiboleetUnanswered);
            }),
        ScreenRow{Nav::ShiboleetVerdict, [](G& g, const Ev& e) { g.shiboleet_.onVerdict(g, e); },
                  [](const G& g, Fb& fb) { g.shiboleet_.drawVerdict(fb, g); }}
            .steps([](G& g) { g.stepEventHold(kShiboleetVerdictHoldBeats, &G::finishShiboleet); })
            .sweeps(FxSweep::Swarm),
        page<&G::storyReader_>(Nav::Story),
        page<&G::chapters_>(Nav::StoryArchive).walksList(screenListOf<&G::chapters_>),
        page<&G::tipCardScreen_>(Nav::TipCard).idles(MenuIdle::Collapses),
        page<&G::awayDigest_>(Nav::AwayDigest).idles(MenuIdle::Collapses),
        page<&G::itemOffer_>(Nav::ItemOffer).idles(MenuIdle::Collapses),
        page<&G::gearPrep_>(Nav::GearPrep)
            .idles(MenuIdle::Collapses)
            .walksList(screenListOf<&G::gearPrep_>),
        page<&G::portKnockScreen_>(Nav::PortKnock).onChord(rulesChord),
    };
    static_assert(std::size(kScreens) == static_cast<size_t>(Nav::PortKnock) + 1,
                  "one row per Nav");
    static_assert(inNavOrder(kScreens), "rows in Nav's order");
    return kScreens[static_cast<size_t>(n)];
}

}  // namespace mal
