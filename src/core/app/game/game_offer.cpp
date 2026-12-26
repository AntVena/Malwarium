#include "core/app/game.h"

#include <cstdio>
#include <iterator>

#include "core/app/game_rig_shop.h"

// game_offer.cpp (the ITEM OFFER): a rare-moment item, put in front of the player at
// the moment it matters.
//
// Some items do nothing for days and then matter for one press: the depth gear only at the
// top of an endless run (the prep screen), the Boot Accelerator only while an egg incubates
// (the ITEM OFFER). Left in the bag they are forgotten at exactly that press, so the game
// asks instead. What is offered is decided by the item's own row (its effect kinds, its Use)
// and by itemGate, the same gate the ITEMS screen uses, so an item that would be refused
// there (a shallower bell over a deeper one, an accelerator on a shell that is already
// cracking) is never offered here either.

namespace mal {

static_assert(std::size(kAutoGearRows) == kEndlessZoneCount);

std::vector<const ItemDef*> Game::usableHeldItems() const {
    // Inventory order, so the rows are stable while a list is open and testable.
    std::vector<const ItemDef*> out;
    for (const auto& s : player_.bag.stacks()) {
        const ItemDef* d = registry_.item(s.id);
        if (d && !itemGate(*d, ItemUseFrom::Bag)) out.push_back(d);
    }
    return out;
}

std::vector<const ItemDef*> Game::eggOfferItems() const {
    std::vector<const ItemDef*> out;
    for (const ItemDef* d : usableHeldItems())
        if (d->use == ItemDef::Use::DecryptEgg) out.push_back(d);
    return out;
}

void Game::enterEndlessZone(int zone) {
    // The zone's auto-gear service at YES or NO answers the prep screen without showing it.
    // ASK, and a rig without the row, get the screen, which is how a player meets the loadout
    // at all.
    if (!player_.op.world.zoneOpen(zone)) return;
    const RigRow autoGear = kAutoGearRows[zone];
    if (player_.op.rig.serviceOwned(autoGear) &&
        player_.op.rig.serviceMode(autoGear) != ServiceMode::Ask) {
        startGeared(zone);
        return;
    }
    openGearPrep(zone);
}

void Game::startGeared(int zone) {
    // The zone's auto-gear service when owned: YES arms the best of each, NO arms nothing.
    // At ASK, or unowned, the standing loadout is the answer the prep screen last gave.
    const RigRow autoGear = kAutoGearRows[zone];
    if (player_.op.rig.serviceOwned(autoGear)) {
        switch (player_.op.rig.serviceMode(autoGear)) {
            case ServiceMode::On:
                armGearItem(bestGearItem(zone, GearSlot::Start));
                armGearItem(bestGearItem(zone, GearSlot::Device));
                startEndlessZone(zone);
                return;
            case ServiceMode::Off: startEndlessZone(zone); return;
            case ServiceMode::Ask: break;
        }
    }
    goWithLoadout(zone);
}

void Game::openGearPrep(int zone) {
    gearPrep_.open(zone, nav_);
    show(Nav::GearPrep);
}

void Game::goWithLoadout(int zone) {
    armGearItem(resolveGearPick(zone, GearSlot::Start));
    armGearItem(resolveGearPick(zone, GearSlot::Device));
    startEndlessZone(zone);
}

void Game::leaveGearPrep(Nav backTo) {
    // Nothing has started and nothing is spent; a pick changed here still stands.
    show(backTo);
}

int Game::gearValue(const ItemEffect& e, int zone, GearSlot s) const {
    if (e.zone != zone) return 0;
    switch (s) {
        case GearSlot::Start:
            if (e.kind == ItemEffect::Kind::SetStartDepth) return e.magnitude;
            // Nothing on a pet that has never been in: its run would start at 0, the item
            // spent for no depth.
            if (e.kind == ItemEffect::Kind::SetStartDepthToBest)
                return player_.pet.bestDepth[zone];
            return 0;
        case GearSlot::Device:
            return e.kind == ItemEffect::Kind::ArmDepthMultiplier ? e.magnitude : 0;
    }
    return 0;
}

std::vector<const ItemDef*> Game::gearItems(int zone, GearSlot s) const {
    std::vector<const ItemDef*> out;
    for (const ItemDef* d : usableHeldItems())
        for (const ItemEffect& e : d->effects)
            if (gearValue(e, zone, s) > 0) { out.push_back(d); break; }
    return out;
}

const ItemDef* Game::bestGearItem(int zone, GearSlot s) const {
    // The deepest start or the strongest multiplier the bag holds. gearItems has already
    // dropped anything that would be refused, such as a start shallower than the one
    // already armed.
    const ItemDef* best = nullptr;
    int top = 0;
    for (const ItemDef* d : gearItems(zone, s))
        for (const ItemEffect& e : d->effects)
            if (const int v = gearValue(e, zone, s); v > top) { top = v; best = d; }
    return best;
}

const ItemDef* Game::resolveGearPick(int zone, GearSlot s) const {
    const GearPick& p = player_.op.gear[zone].pick(s);
    switch (p.kind) {
        case GearPickKind::None: return nullptr;
        case GearPickKind::Best: return bestGearItem(zone, s);
        case GearPickKind::Item:
            for (const ItemDef* d : gearItems(zone, s))
                if (d == p.item) return d;
            return nullptr;
    }
    return nullptr;
}

void Game::cycleGearPick(int zone, GearSlot s) {
    // NONE, BEST, then each item the bag holds for the slot, in inventory order. A pick
    // whose item has run out is off the cycle, so it steps back to NONE.
    std::vector<GearPick> cycle = {{GearPickKind::None, nullptr}, {GearPickKind::Best, nullptr}};
    for (const ItemDef* d : gearItems(zone, s)) cycle.push_back({GearPickKind::Item, d});
    GearPick& cur = player_.op.gear[zone].pick(s);
    size_t at = cycle.size() - 1;
    for (size_t i = 0; i < cycle.size(); ++i)
        if (cycle[i].kind == cur.kind && cycle[i].item == cur.item) at = i;
    cur = cycle[(at + 1) % cycle.size()];
    markSaveDirty();
}

void Game::toggleAutoRestart(int zone) {
    bool& on = player_.op.gear[zone].autoRestart;
    on = !on;
    markSaveDirty();
}

void Game::openItemOffer() {
    player_.pet.eggOfferMade = true;   // asked once per egg, answered or not
    if (eggOfferItems().empty()) return;
    itemOffer_.open();
    show(Nav::ItemOffer);
}

void Game::leaveItemOffer() {
    show(Nav::Idle);
}

}  // namespace mal
