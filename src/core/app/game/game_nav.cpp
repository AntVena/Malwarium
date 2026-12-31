// game_nav.cpp: where a button press lands, and the carousel and menu tree it moves through. A
// screen joins the dispatcher by a row in the per-screen table (game_screens.cpp). Holds are
// resolved on their dwell, by Game::tickHeldGestures.
#include "core/app/game.h"

#include "core/ui/carousel.h"     // carouselSlots: the slot table the cursor walks

namespace mal {

// B, and C on a list, wait for the release to say whether they were a tap or a hold. A's hold
// repeats what its press already did, so letting go only stops it.
void Game::onRelease(Button button) {
    if (button == Button::B) {
        if (held_.held(Button::B)) releaseHoldB();
        held_.disarm(Button::B);
    } else if (button == Button::A) {
        held_.disarm(Button::A);
    } else if (button == Button::C) {
        listBackRelease();
        held_.disarm(Button::C);
    }
}

void Game::onButton(const ButtonEvent& ev) {
    if (!ev.pressed) {
        onRelease(ev.button);
        return;
    }
    const uint32_t quietMs = nowMs_ - lastInputMs_;
    lastInputMs_ = nowMs_;
    dirty_ = true;
    playSound(ev.chordAC                ? Sound::KeyChord
              : ev.button == Button::A ? Sound::KeyNext
              : ev.button == Button::B ? Sound::KeyAccept
                                       : Sound::KeyBack);
    // The home flag alert names this chord, and its window is too short to spend a press on
    // anything below. A device left on guard has usually been quiet long enough to owe a digest.
    if (ev.chordAC && homeFlagBannerUp() && face_ != Face::Hacker &&
        (nav_ == Nav::Idle || nav_ == Nav::Cursor)) {
        openLinkScreen(linkPlay_.homeFlag()->holder);
        return;
    }
    // The pet may have changed since the player last looked, and the press was aimed at the old
    // state, so it is spent on the report.
    if (nav_ != Nav::AwayDigest && openAwayDigestIfDue(quietMs)) return;
    // The press that clears a held banner is the acknowledgement, the chord included. Passed on,
    // it would act on something the player was not looking at.
    if (nav_ == Nav::Idle && achBannerHeld()) {
        dismissAchievementBanner();
        return;
    }
    if (ev.chordAC) {
        if (const auto chord = screenRow(nav_).chord) chord(*this, ev);
        return;
    }

    // The list contract (game_listnav.cpp). A is armed only where it can repeat: anywhere else a
    // lost release would leave it armed for good.
    if (listTarget()) {
        if (ev.button == Button::A) {
            held_.arm(Button::A, nowMs_);
        } else if (listBackStep(ev)) {
            return;
        }
    }

    screenRow(nav_).press(*this, ev);
}

// --- The carousel's own presses ----------------------------------------------
// The home screen, the cursor and the menu tree's two levels: the screens Game itself
// draws, reached through the per-screen table like every other (game_screens.cpp).

void Game::onIdle(const ButtonEvent& ev) {
    if (ev.button == Button::B && hatchRevealReady()) openHatchReveal();
    else if (ev.button == Button::B && yubiWouldSave()) feedYubiToSave();
    else if (ev.button == Button::B) petIt();
    else if (ev.button == Button::A) summonCursor(0);
    else if (ev.button == Button::C) summonCursor(kCarouselSlots - 1);
}

void Game::onCursor(const ButtonEvent& ev) {
    if (ev.button == Button::A) cursor_ = (cursor_ + 1) % kCarouselSlots;
    else if (ev.button == Button::C) cursor_ = (cursor_ + kCarouselSlots - 1) % kCarouselSlots;
    else if (ev.button == Button::B) {
        if (face_ == Face::Hacker) enterHackerSubmenu();
        else if (!slotLocked(enteredId())) enterSubmenu();
    }
}

// The home screen's chord, highest precedence first.
void Game::onHomeChord() {
    if (face_ == Face::Hacker) toggleFace();
    else if (walk_.active) {
        show(Nav::ExploreControl);
        exploreControl_.open();
    }
    else if (hatchRevealReady()) openHatchReveal();
    // The operator face belongs to a raised pet, so an egg's chord is only ever the hatch.
    else if (!player_.pet.inEggPhase()) toggleFace();
}

void Game::onSubmenu(const ButtonEvent& ev) {
    if (face_ == Face::Hacker) { onHackerSubmenu(ev); return; }
    switch (enteredId()) {
        case SubmenuId::Stat: stat_.onButton(*this, ev); break;
        case SubmenuId::Items: items_.onButton(*this, ev); break;
        case SubmenuId::Maint: maintScreen_.onButton(*this, ev); break;
        case SubmenuId::Cfg: cfg_.onButton(*this, ev); break;
        case SubmenuId::Arch: arch_.onButton(*this, ev); break;
        case SubmenuId::Mods: loadout_.onButton(*this, ev); break;
        case SubmenuId::Games: arcadeScreen_.onList(*this, ev); break;
        case SubmenuId::Expl: expl_.onButton(*this, ev); break;
    }
}

void Game::onDetail(const ButtonEvent& ev) {
    switch (enteredId()) {
        case SubmenuId::Items: items_.onDetail(*this, ev); break;
        case SubmenuId::Maint: maintScreen_.onDetail(*this, ev); break;
        case SubmenuId::Cfg: cfg_.onDetail(*this, ev); break;
        case SubmenuId::Arch: arch_.onDetail(*this, ev); break;
        case SubmenuId::Mods: loadout_.onDetail(*this, ev); break;
        case SubmenuId::Games: arcadeScreen_.onCabinet(*this, ev); break;
        default: if (ev.button == Button::C) show(Nav::Cursor); break;
    }
}

// --- Navigation ------------------------------------------------------------

void Game::show(Nav to) {
    nav_ = to;
    walk_.eventBeat = 0;   // its hands-off hold
    fx_.restart();         // its dissolve
    dirty_ = true;
}

void Game::openBoard(Nav board) {
    gameBrief_.close();   // one left open on an earlier board must not start this one paused
    show(board);
}

SubmenuId Game::enteredId() const { return carouselSlots()[cursor_].id; }

void Game::summonCursor(int slot) {
    cursor_ = slot;
    show(Nav::Cursor);
    markTipSeen(Tip::MenuOpened);   // the idle menu nudge has done its job
    // They are looking at the menu now: the moment to say why a slot is marked.
    if (face_ == Face::Pet) openCareTipIfDue();
}

void Game::enterSubmenu() {
    show(Nav::Submenu);
    switch (enteredId()) {
        case SubmenuId::Items: items_.enter(*this, ItemUseFrom::Bag); break;
        case SubmenuId::Maint: maintScreen_.enter(); break;
        case SubmenuId::Cfg: cfg_.enter(); held_.disarm(Button::B); break;
        case SubmenuId::Arch: arch_.enter(); break;
        case SubmenuId::Mods: loadout_.enter(); break;
        case SubmenuId::Games: arcadeScreen_.enter(); break;
        case SubmenuId::Expl: openExplList(); break;
        case SubmenuId::Stat: stat_.reset(); break;
    }
}

bool Game::slotLocked(SubmenuId id) const {
#ifdef MALWARIUM_DEMO
    // CFG is Wi-Fi join / update install / SD mount / Factory Reset: a browser
    // can do none of them, and a reset would wipe the demo.
    if (id == SubmenuId::Cfg) return true;
#endif
    if (!player_.pet.inEggPhase()) return false;
    switch (id) {
        case SubmenuId::Games:
        case SubmenuId::Maint:
        case SubmenuId::Mods:
        case SubmenuId::Expl:
            return true;
        default:
            return false;
    }
}

int Game::carouselSlotOf(SubmenuId id) const {
    for (int i = 0; i < kCarouselSlots; ++i)
        if (carouselSlots()[i].id == id) return i;
    return 0;
}

} // namespace mal
