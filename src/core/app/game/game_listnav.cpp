// game_listnav.cpp: how a cursor walks its rows, on every list on the device: A steps forward, C
// back, and holding either keeps going. A screen owns what its rows mean and what B does.
//
// Game::listTarget() is the list under the cursor, as how it steps and what C's tap does there. It
// is empty on a confirm, a page, a modal or a game, where C stays an instant cancel. A screen joins
// through its ScreenRow's list column (game_screens.cpp), or the menu tree's answers below.

#include "core/app/game.h"
#include "core/app/game_internal.h"

#include "core/ui/stat_pages.h"   // StatSources: what the STAT index steps over

namespace mal {

Game::ListTarget Game::listTarget() const {
    const auto list = screenRow(nav_).list;
    return list ? list(*this) : ListTarget{};
}

// The menu tree's L2. The Hacker face first: it shares Nav::Submenu and has slots of its own.
Game::ListTarget Game::submenuListTarget() const {
    if (face_ == Face::Hacker) {
        switch (enteredHackerId()) {
            case HackerSlotId::Shop:
                if (rigShop_.view() == ShopView::ServiceInfo) return {};
                return screenList<&Game::rigShop_>();
            case HackerSlotId::Vault: return screenList<&Game::vault_>();
            case HackerSlotId::Peers: return screenList<&Game::peers_>();
            case HackerSlotId::Merge: return screenList<&Game::merge_>();
            case HackerSlotId::Link:
                if (!link_.listUp(*this)) return {};
                return screenList<&Game::link_>();
            case HackerSlotId::Crew:
                if (crew_.view() == CrewView::Detail) return {};
                return screenList<&Game::crew_>();
            default: return {};
        }
    }
    switch (enteredId()) {
        // Only the INDEX is a list, over six readers.
        case SubmenuId::Stat:
            if (stat_.screen() != StatScreen::Index) return {};
            return {[](Game& g, int dir) { g.stat_.stepIndex(g.statSources(), dir); },
                    [](Game& g) { g.stat_.onButton(g, kTapC); }};
        case SubmenuId::Items: return screenList<&Game::items_>();
        case SubmenuId::Arch: return screenList<&Game::arch_>();
        case SubmenuId::Cfg: return screenList<&Game::cfg_>();
        case SubmenuId::Maint: return screenList<&Game::maintScreen_>();
        case SubmenuId::Expl: return screenList<&Game::expl_>();
        case SubmenuId::Games:
            return {[](Game& g, int dir) { g.arcadeScreen_.stepList(g, dir); },
                    [](Game& g) { g.arcadeScreen_.onList(g, kTapC); }};
        case SubmenuId::Mods: return screenList<&Game::loadout_>();
        default: return {};
    }
}

Game::ListTarget Game::detailListTarget() const {
    switch (enteredId()) {
        // DEVICE and RADIO are lists; any other CFG detail is one setting, whose value A cycles.
        case SubmenuId::Cfg:
            if (!cfg_.detailIsList()) return {};
            return {[](Game& g, int dir) { g.cfg_.stepGroup(dir); },
                    [](Game& g) { g.cfg_.onDetail(g, kTapC); }};
        case SubmenuId::Mods:
            if (!loadout_.detailIsList()) return {};
            return {[](Game& g, int dir) { g.loadout_.stepDetail(g, dir); },
                    [](Game& g) { g.loadout_.onDetail(g, kTapC); }};
        default: return {};
    }
}

bool Game::listBackStep(const ButtonEvent& ev) {
    if (ev.button != Button::C) return false;
    // A tap cancels and a hold walks back, so the press itself does nothing yet.
    held_.armListBack(nowMs_);
    return true;
}

void Game::listBackRelease() {
    if (!held_.held(Button::C)) return;
    held_.disarm(Button::C);
    if (held_.takeBackStepped()) return;
    if (const ListTarget t = listTarget()) {
        t.leave(*this);
        dirty_ = true;
    }
    lastInputMs_ = nowMs_;
}

bool Game::tickListNav() {
    bool changed = false;
    const auto repeat = [&](Button held, int dir) {
        // Asked each time: a step may have left the list.
        const ListTarget list = listTarget();
        if (!list || !held_.listRepeatDue(held, nowMs_)) return;
        list.step(*this, dir);
        lastInputMs_ = nowMs_;   // a held step is activity
        changed = true;
    };
    repeat(Button::A, +1);
    repeat(Button::C, -1);
    return changed;
}

}  // namespace mal
