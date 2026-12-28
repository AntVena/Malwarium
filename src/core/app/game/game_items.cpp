#include "core/app/game.h"

#include <cstdio>

#include "tunables.h"
#include "core/ui/item_rows.h"

namespace mal {

void Game::returnToLockout() { show(Nav::ModalLockout); }

bool Game::lifetimeItemSpent(const ItemDef& d) const {
    // About the item, for a readout. effectRefusal (game_item_gates.cpp) asks effect by effect
    // whether using it would do anything.
    return lifetimeGrantSpent(d, petLifetimeGates());
}

void Game::useItem(const ItemDef& d, ItemUseFrom from) {
    if (itemGate(d, from)) return;
    // Both pickers spend the item themselves, once something is chosen.
    if (d.use == ItemDef::Use::Rollback) { openRollbackPicker(d); return; }
    if (d.use == ItemDef::Use::Repartition) { openRepartitionPicker(d); return; }
    if (d.use == ItemDef::Use::DecryptEgg) { spendAndApply(d); return; }   // stays on the page
    if (d.type == ItemDef::Type::Food) { startFeeding(d, from); return; }
    if (from == ItemUseFrom::Lockout && itemResolvesLockout(d)) {
        spendItem(d);
        resolveLockout();
        return;
    }
    spendAndApply(d);
    if (player_.bag.count(d.id) <= 0) show(Nav::Submenu);   // the last one: nothing to stay on
}

void Game::spendItem(const ItemDef& d) {
    player_.bag.remove(d.id, 1);
    char buf[sizeof(LogEntry::text)];
    std::snprintf(buf, sizeof(buf), "USED %s", d.displayName);
    log_.push(LogEventType::ItemUsed, buf);
    markSaveDirty();
}

void Game::spendAndApply(const ItemDef& d) {
    spendItem(d);
    applyItemEffects(d);
}

void Game::rollPantrySpoilage() {
    // One roll a stack, however deep it is. Collected first: spoiling changes the bag being
    // walked.
    std::vector<const ItemDef*> turned;
    for (const Inventory::Stack& s : player_.bag.stacks()) {
        const ItemDef* d = registry_.item(s.id);
        if (d && d->spoil.into && rollD100() < d->spoil.pct) turned.push_back(d);
    }
    for (const ItemDef* d : turned) {
        player_.bag.remove(d->id, 1);
        player_.bag.add(d->spoil.into, 1);
        char buf[28];
        std::snprintf(buf, sizeof(buf), "%s SPOILED", d->displayName);
        log_.push(LogEventType::CareMistake, buf);
    }
}

void Game::startFeeding(const ItemDef& d, ItemUseFrom from) {
    const bool fromLockout = from == ItemUseFrom::Lockout;
    player_.bag.remove(d.id, 1);
    // The modal shows what this bite moved.
    const FeedVitals before{player_.pet.model.hunger(), player_.pet.model.fragmentation(),
                            player_.pet.model.happiness()};
    applyItemEffects(d);
    // Food Bond is for answering the pet's hunger, so a full pet's helping builds none.
    if (before.hunger < 100) gainBond(BondSource::Food, kBondFoodBp);
    // The deadline must not land mid-bite; endFeeding resolves the rest.
    if (fromLockout) player_.pet.armed.lockoutActive = false;
    char buf[28];
    std::snprintf(buf, sizeof(buf), "FED %s", d.displayName);
    log_.push(LogEventType::ItemUsed, buf);
    markFoodEaten(d);          // may log a favourite, so after the line above
    feeding_ = Feeding::started(d, before, fromLockout);
    rollPantrySpoilage();          // opening the bag is what disturbs the rest of it
    markSaveDirty();
    show(Nav::ModalFeeding);
}

const SpriteData* Game::itemSprite(const char* itemId) const { return itemIcon(registry_, itemId); }

void Game::endFeeding() {
    const bool fromLockout = feeding_ && feeding_->fromLockout;
    const ItemDef* fed = feeding_ ? feeding_->item : nullptr;
    feeding_.reset();
    if (fromLockout) {
        resolveLockout();                 // -> idle
    } else if (fed && fed == items_.detail() && player_.bag.count(fed->id) > 0) {
        show(Nav::Detail);               // back to the detail it came from
    } else {
        show(Nav::Submenu);              // item ran out -> back to the list
    }
}

}  // namespace mal
