#include "core/app/game.h"

#include <cstdio>

#include "core/ui/carousel.h"

// game_hacker.cpp: the Hacker face, which A+C at the top level flips to and from. It shares the pet
// side's carousel and submenu states, so what is here is its own roster of slots, which of them
// open, and the way to each one's screen.

namespace mal {

void Game::toggleFace() {
    face_ = (face_ == Face::Pet) ? Face::Hacker : Face::Pet;
    show(Nav::Idle);
    // Never on a slot where B does nothing.
    cursor_ = 0;
    if (face_ == Face::Hacker) {
        const HackerCarouselSlot* slots = hackerCarouselSlots();
        for (int i = 0; i < kCarouselSlots; ++i)
            if (slots[i].accessible) { cursor_ = i; break; }
    }
    rigShop_.enter(*this);
}

HackerSlotId Game::enteredHackerId() const {
    return hackerCarouselSlots()[cursor_].id;
}

bool Game::hackerSlotAccessible(int slot) const {
    if (slot < 0 || slot >= kCarouselSlots) return false;
    const HackerCarouselSlot& s = hackerCarouselSlots()[slot];
    if (s.id == HackerSlotId::Merge) return mergeHubUnlocked();
#ifdef MALWARIUM_DEMO
    // The radio, which a browser has not got (demo_config.h).
    if (s.id == HackerSlotId::Scan || s.id == HackerSlotId::Link ||
        s.id == HackerSlotId::Peers)
        return false;
#endif
    return s.accessible;
}

void Game::enterHackerSubmenu() {
    if (!hackerSlotAccessible(cursor_)) return;
    show(Nav::Submenu);
    rigShop_.enter(*this);
    vault_.enter();
    merge_.enter();
    crew_.enter();
    peers_.enter();
    link_.enter();
    // A flag challenge is matched against this device's own scan, which in capture mode is rarely
    // fresh, so it sweeps once before LINK holds the radio.
    if (enteredHackerId() == HackerSlotId::Link && air_.capture().enabled())
        air_.networks().askSweep();
}

void Game::onHackerSubmenu(const ButtonEvent& ev) {
    switch (enteredHackerId()) {
        case HackerSlotId::Crew: crew_.onButton(*this, ev); break;
        case HackerSlotId::Shop: rigShop_.onButton(*this, ev); break;
        case HackerSlotId::Vault: vault_.onButton(*this, ev); break;
        case HackerSlotId::Merge: merge_.onButton(*this, ev); break;
        case HackerSlotId::Peers: peers_.onButton(*this, ev); break;
        case HackerSlotId::Link: link_.onButton(*this, ev); break;
        case HackerSlotId::Scan:   // never entered (hackerSlotAccessible)
        case HackerSlotId::Profile: hacker_.onProfile(*this, ev); break;
    }
}

void Game::cashVaultRow(const ItemDef& d) {
    if (d.use != ItemDef::Use::PlayCryptogram) { openSealedCache(d); return; }
    if (player_.bag.count(d.id) <= 0) return;
    // With every quote won, the board replays one for Bits, as the arcade cabinet does.
    const int quote = pickQuote(quotesLeftToWin() ? QuotePick::Unsolved
                                                  : QuotePick::SolvedOnly);
    if (quote < 0) return;   // an empty pool: keep the ticket rather than eat it
    // Spent before the board opens, so a reboot mid-quote costs the ticket and never doubles it.
    spendItem(d);
    markSaveDirty();
    startCryptogram(quote, cryptogramExtraReveals(player_.op.tallies.quoteTier(quote)));
}

void Game::drawHackerSubmenu(Framebuffer& fb) const {
    switch (enteredHackerId()) {
        case HackerSlotId::Shop: rigShop_.draw(fb, *this, beat_); break;
        case HackerSlotId::Vault: vault_.draw(fb, *this); break;
        case HackerSlotId::Crew: crew_.draw(fb, *this); break;
        case HackerSlotId::Peers: peers_.draw(fb, *this); break;
        case HackerSlotId::Link: link_.draw(fb, *this); break;
        case HackerSlotId::Merge: merge_.draw(fb, *this); break;
        case HackerSlotId::Scan:   // never entered (hackerSlotAccessible)
        case HackerSlotId::Profile: hacker_.drawProfile(fb, *this); break;
    }
}

}  // namespace mal
