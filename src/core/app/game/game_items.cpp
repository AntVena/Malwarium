#include "core/app/game.h"

#include <cstdio>

#include "tunables.h"
#include "core/ui/items_screen.h"

namespace mal {

// Combat-stat labels come from game_internal.h::levelStatName, so the Rollback picker,
// the post-encounter level-up readout, the permanent-grant log line below and the serial
// trace all name a stat the same way.

// --- ITEMS -----------------------------------------------------------------

void Game::returnToLockout() { nav_ = Nav::ModalLockout; }

bool Game::lifetimeItemSpent(const ItemDef& d) const {
    // One question, one answer: lifetimeGrantSpent (core/model/pet_upgrades.h) reads the
    // gates off the effect vocabulary, so the ITEMS list, the detail page's once-per-life
    // note and the 'Pedia's pet page can never disagree about what this pet has taken.
    // effectUse (game_item_gates.cpp) asks it effect by effect, to decide whether a USE
    // would achieve anything; this asks it about the ITEM, which is what a readout wants.
    return lifetimeGrantSpent(d, petLifetimeGates());
}

void Game::useItem(const ItemDef& d, ItemUseFrom from) {
    if (itemGate(d, from)) return;   // inert when gated
    const bool fromLockout = from == ItemUseFrom::Lockout;

    // Openable containers (sealed caches) are decrypted from the Hacker VAULT: itemGate
    // refuses them ("OPEN IN VAULT (A+C)"), so useItem never reaches this point for one.
    // openSealedCache lives on Game and the VAULT (VaultScreen) calls it.

    // Rollback: Use opens the stat picker instead of feeding/buffing. The
    // item is only consumed when a shed is confirmed (onRollbackPicker B): cancelling
    // (C) leaves it in the bag.
    if (d.use == ItemDef::Use::Rollback) { openRollbackPicker(d); return; }

    // Repartition: the same hand-off, to the two-step picker that moves a point instead
    // of shedding one. Consumed only on the commit (onRepartitionPicker B at the TO
    // step): backing out of either step leaves it in the bag.
    if (d.use == ItemDef::Use::Repartition) { openRepartitionPicker(d); return; }

    // Boot Accelerator: a bite out of the egg's incubation (the row's CutIncubationMin),
    // which leaves the player where they are.
    if (d.use == ItemDef::Use::DecryptEgg) { spendAndApply(d); return; }

    if (d.type == ItemDef::Type::Food) {
        startFeeding(d, from);
        return;
    }
    // Active quest item used inside a Lockout: resolves it immediately.
    if (fromLockout && itemResolvesLockout(d)) {
        spendItem(d);
        resolveLockout();
        return;
    }
    // Buff (normal context): applied immediately, count decrements. Every pet lever
    // (Happiness, the Yubi-Cookie mistake removal, the Restore Point shield) is one of
    // the item's effects[], applied by the one applier; no per-id branching here.
    spendAndApply(d);
    if (inventory_.count(d.id) <= 0) nav_ = Nav::Submenu;  // item left the list
}

void Game::spendItem(const ItemDef& d) {
    inventory_.remove(d.id, 1);
    char buf[sizeof(LogEntry::text)];
    std::snprintf(buf, sizeof(buf), "USED %s", d.displayName);
    log_.push(LogEventType::ItemUsed, buf);
}

void Game::spendAndApply(const ItemDef& d) {
    spendItem(d);
    applyItemEffects(d);
    markSaveDirty();
}

void Game::rollPantrySpoilage() {
    // One roll per held perishable STACK, converting a single unit, so a larder of
    // twenty rots no faster than a larder of one. Collected first because converting
    // mutates the vector the roll is walking.
    struct Turned { const ItemDef* from; const char* into; };
    Turned turned[4] = {};
    int n = 0;
    for (const Inventory::Stack& s : inventory_.stacks()) {
        if (n == 4) break;
        const ItemDef* d = registry_.item(s.id);
        if (!d || !d->spoil.into || d->spoil.pct <= 0) continue;
        if (rollD100() >= d->spoil.pct) continue;
        turned[n++] = {d, d->spoil.into};
    }
    for (int i = 0; i < n; ++i) {
        inventory_.remove(turned[i].from->id, 1);
        inventory_.add(turned[i].into, 1);
        // Say so: an item quietly becoming a worse item is the kind of change a player
        // would otherwise only notice as a miscount.
        char buf[28];
        std::snprintf(buf, sizeof(buf), "%s SPOILED", turned[i].from->displayName);
        log_.push(LogEventType::CareMistake, buf);
    }
    if (n > 0) markSaveDirty();
}

void Game::startFeeding(const ItemDef& d, ItemUseFrom from) {
    const bool fromLockout = from == ItemUseFrom::Lockout;
    inventory_.remove(d.id, 1);
    // Snapshot first: the modal's gauges report the DELTA this bite achieved, and
    // a stat that was already capped has none to show.
    const FeedVitals before{pet_.model.hunger(), pet_.model.fragmentation(),
                            pet_.model.happiness()};
    applyItemEffects(d);                        // Hunger/Happy fill + any frag/happy-pull
    // Food Bond is for answering the pet's hunger, so a full pet's helping builds none.
    if (before.hunger < 100) gainBond(BondSource::Food, kBondFoodBp);
    // Feeding from the crisis resolves it immediately: disarm the deadline so it
    // can't penalise the pet mid-eat (endFeeding finalises the return to idle).
    if (fromLockout) pet_.armed.lockoutActive = false;
    char buf[28];
    std::snprintf(buf, sizeof(buf), "FED %s", d.displayName);
    log_.push(LogEventType::ItemUsed, buf);
    // After the FED line, so a favourite found by this bite logs as its consequence.
    markFoodEaten(d);                          // this pet's palate (STAT's FOODS grid)
    feeding_ = Feeding::started(d, before, fromLockout);
    fx_.restart();              // the bite's own dissolve clock
    rollPantrySpoilage();          // opening the bag is what disturbs the rest of it
    markSaveDirty();
    nav_ = Nav::ModalFeeding;
}

const SpriteData* Game::itemSprite(const char* itemId) const { return itemIcon(registry_, itemId); }

void Game::endFeeding() {
    const bool fromLockout = feeding_ && feeding_->fromLockout;
    const ItemDef* fed = feeding_ ? feeding_->item : nullptr;
    feeding_.reset();
    if (fromLockout) {
        resolveLockout();                 // -> idle
    } else if (fed && fed == items_.detail() && inventory_.count(fed->id) > 0) {
        nav_ = Nav::Detail;               // back to the detail it came from
    } else {
        nav_ = Nav::Submenu;              // item ran out -> back to the list
    }
}


}  // namespace mal
