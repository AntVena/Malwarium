#include "core/model/pet.h"

#include <algorithm>
#include <cstring>
#include <utility>

#include "core/is_index.h"
#include "core/content/registry.h"
#include "core/model/lcg.h"
#include "core/model/save.h"

namespace mal {

namespace {

void copyId(char* out, const char* id) {
    if (id) std::strncpy(out, id, kSaveIdCap - 1);
}

}  // namespace

int xpForLevel(int level) {
    // Integer steps, each rounded to nearest, so host and device agree: 100, 110, 121, 133...
    long long need = kLevelXpBase;
    for (int i = 0; i < level; ++i) need = (need * kLevelXpGrowthPct + 50) / 100;
    return static_cast<int>(need);
}

int Pet::modTotal(const ContentRegistry& reg, ModEffect kind) const {
    int total = 0;
    for (int i = 0; i < kModSlots; ++i)
        if (const char* id = mods.equipped(i))
            if (const ModDef* m = reg.mod(id); m && m->effectKind == kind)
                total += modMagnitudeFor(*m, creature ? creature->line : nullptr);
    return total;
}

bool Pet::hasEaten(const char* foodId) const {
    for (const ItemDef* d : foodsEaten)
        if (std::strcmp(d->id, foodId) == 0) return true;
    return false;
}

int32_t Pet::failingLeftMs() const {
    if (!hatched() || model.careBranch() != CareBranch::Dying) return -1;
    return static_cast<int32_t>(dying.leftMs());
}

int Pet::xpWorth(int award) const {
    // The soak is the other half of the trade its device makes: the stage dwells this many
    // times longer (stageDwellMs). It multiplies the raw award, before the rates.
    award *= usb.soakFactor;
    // Profilerole's rate and Bond add up into one percentage, so neither compounds on the
    // other. Rounded down, so a rate only adds.
    const int rateBp = upgrades.xpRatePct * 100 + bondTotalBp(upgrades);
    return award + static_cast<int>(static_cast<int64_t>(award) * rateBp / 10000);
}

int Pet::gainXp(int award, uint32_t& rng) {
    xp += xpWorth(award);
    const int before = level;
    while (xp >= xpToNextLevel()) {
        xp -= xpToNextLevel();
        ++level;
        lastLevelUpStat = static_cast<int>((lcgAdvance(rng) >> 16) % kLevelStatCount);
        ++statPoints[lastLevelUpStat];
    }
    return level - before;
}

bool Pet::shedLevel(int stat) {
    if (!canGiveUpPoint(stat)) return false;
    --statPoints[stat];
    const int wasNeed = xpToNextLevel();
    --level;
    // The floor keeps it strictly under the lower rung's need, so the shed never undoes
    // itself on the next award.
    xp = static_cast<int>(static_cast<long long>(xp) * xpToNextLevel() / wasNeed);
    return true;
}

bool Pet::movePoint(int from, int to) {
    if (!canGiveUpPoint(from) || to == from || !isIndex(to, kLevelStatCount)) return false;
    --statPoints[from];
    ++statPoints[to];
    return true;
}

SaveStoredPet Pet::stored(uint32_t nowMs) const {
    SaveStoredPet p;
    copyId(p.id, creature ? creature->id : nullptr);
    p.hunger = model.hunger();
    p.frag = model.fragmentation();
    p.happy = model.happiness();
    p.mistakes = model.careMistakes();
    p.debuffs = model.debuffs();
    p.ghost = model.hasGhost() ? 1 : 0;

    p.generation = generation;
    p.defragCount = defragCount;
    p.bestDeepWebDepth = bestDepth[kDeepWebZone];
    p.bestDarkWebDepth = bestDepth[kDarkWebZone];
    p.bandwidthRegenBonusMin = upgrades.bandwidthRegenMin;
    for (int i = 0; i < kLevelStatCount; ++i) p.statBonus[i] = upgrades.statBonus[i];
    p.xpRateBonusPct = upgrades.xpRatePct;
    for (int k = 0; k < kBondSources; ++k)
        p.bondBp[k] = static_cast<uint16_t>(upgrades.bondBp[k]);
    if (upgrades.favouriteFood) copyId(p.favouriteFood, upgrades.favouriteFood->id);
    p.favouriteFound = upgrades.favouriteFound ? 1 : 0;
    if (upgrades.favouriteCabinet) copyId(p.favouriteCabinet, upgrades.favouriteCabinet->id);
    p.cabinetFound = upgrades.cabinetFound ? 1 : 0;
    // Reserved to the exact count, as Game::captureSave's collections are, so building a
    // save does not leave the heap in pieces.
    p.foodsEaten.reserve(foodsEaten.size());
    for (const ItemDef* d : foodsEaten) {
        SaveId id;
        copyId(id.id, d->id);
        p.foodsEaten.push_back(id);
    }
    p.shieldActive = grants.restorePoint == RestorePoint::Armed ? 1 : 0;
    p.shieldSpent = grants.restorePoint != RestorePoint::Unused ? 1 : 0;
    p.yubiSpent = grants.yubiSpent ? 1 : 0;
    p.usbDivert = usb.holds(UsbDevice::Ambig) ? 1 : 0;
    p.usbHold = usb.holds(UsbDevice::Halt) ? 1 : 0;
    p.usbSoak = static_cast<uint8_t>(usb.soakFactor);
    if (usb.device <= UsbDevice::Ambig) p.usbBranch = static_cast<uint8_t>(usb.device);

    p.combatLevel = level;
    p.combatXp = xp;
    for (int i = 0; i < kLevelStatCount; ++i) p.statPoints[i] = statPoints[i];
    for (int i = 0; i < kMaxMoveSlots; ++i) p.slotKinds[i] = static_cast<uint8_t>(slotKinds[i]);
    p.ownedMoves.reserve(moves.owned().size());
    for (const char* mv : moves.owned()) {
        SaveId id;
        copyId(id.id, mv);
        p.ownedMoves.push_back(id);
    }
    for (int i = 0; i < kMaxMoveSlots; ++i) copyId(p.equippedMoves[i].id, moves.equipped(i));
    for (int i = 0; i < kModSlots; ++i) copyId(p.equippedMods[i].id, mods.equipped(i));
    p.timeInStageMs = nowMs - stageEnteredMs;
    p.bootHatchRemainMs = bootHatchRemainMs;
    p.dyingElapsedMs = dying.elapsedMs;
    return p;
}

UsbPatch UsbPatch::loaded(const SaveStoredPet& s) {
    // A save from when the port took two devices keeps the one that would not come out.
    if (s.usbHold) return {UsbDevice::Halt};
    if (s.usbSoak > 1) return soak(s.usbSoak);
    if (s.usbDivert) return {UsbDevice::Ambig};
    // A number this build has no device for reads as an empty port.
    if (s.usbBranch <= static_cast<uint8_t>(UsbDevice::Ambig))
        return {static_cast<UsbDevice>(s.usbBranch)};
    return {};
}

Pet Pet::thawed(const SaveStoredPet& s, const ContentRegistry& reg, uint32_t nowMs) {
    Pet p;
    p.creature = reg.creature(s.id);
    // The line is only read while the pet is an incubating egg, so it is derived for one
    // and left null otherwise.
    p.line = p.creature && p.creature->stage == Stage::BootSector
                 ? reg.eggLineForCreature(p.creature->id)
                 : nullptr;
    p.model.setHunger(s.hunger);
    p.model.setFragmentation(s.frag);
    p.model.setHappiness(s.happy);
    p.model.setCareMistakes(s.mistakes);
    p.model.setDebuffs(s.debuffs);
    p.model.setGhost(s.ghost != 0);

    p.generation = s.generation;
    p.defragCount = s.defragCount;
    p.bestDepth[kDeepWebZone] = s.bestDeepWebDepth;
    p.bestDepth[kDarkWebZone] = s.bestDarkWebDepth;
    p.upgrades.bandwidthRegenMin = s.bandwidthRegenBonusMin;
    for (int i = 0; i < kLevelStatCount; ++i) p.upgrades.statBonus[i] = s.statBonus[i];
    p.upgrades.xpRatePct = s.xpRateBonusPct;
    for (int k = 0; k < kBondSources; ++k)
        p.upgrades.bondBp[k] = std::min<int>(s.bondBp[k], kBondSourceCapBp);
    p.upgrades.favouriteFood = reg.item(s.favouriteFood);
    p.upgrades.favouriteFound = s.favouriteFound != 0;
    const int cabinet = arcadeGameIndexById(s.favouriteCabinet);
    if (cabinet >= 0) p.upgrades.favouriteCabinet = &arcadeGames()[cabinet];
    p.upgrades.cabinetFound = s.cabinetFound != 0;
    for (const SaveId& id : s.foodsEaten)
        if (const ItemDef* d = reg.item(id.id)) p.foodsEaten.push_back(d);
    p.grants.restorePoint = s.shieldActive  ? RestorePoint::Armed
                            : s.shieldSpent ? RestorePoint::Spent
                                            : RestorePoint::Unused;
    p.grants.yubiSpent = s.yubiSpent != 0;
    p.usb = UsbPatch::loaded(s);

    p.level = s.combatLevel;
    p.xp = s.combatXp;
    for (int i = 0; i < kLevelStatCount; ++i) p.statPoints[i] = s.statPoints[i];
    for (int i = 0; i < kMaxMoveSlots; ++i) p.slotKinds[i] = static_cast<SlotKind>(s.slotKinds[i]);
    // A record with no moves seeds its line's starting kit. Otherwise the innate move is granted
    // first: every pet owns it, listed or not.
    if (!s.ownedMoves.empty()) {
        p.moves.grant(p.moves.defaultMove());
        for (const SaveId& mv : s.ownedMoves)
            if (const MoveDef* def = reg.move(mv.id)) p.moves.grant(def->id);
        for (int i = 0; i < kMaxMoveSlots; ++i)
            if (const MoveDef* def = reg.move(s.equippedMoves[i].id)) p.moves.equip(i, def->id);
    } else {
        p.moves = MoveLoadout::startingForLine(reg, p.creature ? p.creature->line : nullptr);
    }
    for (int i = 0; i < kModSlots; ++i)
        if (const ModDef* def = reg.mod(s.equippedMods[i].id)) p.mods.setEquipped(i, def->id);
    p.stageEnteredMs = nowMs - s.timeInStageMs;
    p.bootHatchRemainMs = s.bootHatchRemainMs;
    p.dying.elapsedMs = s.dyingElapsedMs;   // unarmed: the next tick re-anchors it
    return p;
}

Pet Pet::laid(const EggLineDef* line, MoveLoadout moves, ModSlots mods) {
    Pet p;
    p.line = line;
    p.moves = std::move(moves);
    p.mods = std::move(mods);
    p.bootHatchRemainMs = kBootHatchMs;
    return p;
}

void Pet::cutIncubation(uint32_t ms) {
    if (bootHatchRemainMs <= kHatchRevealMs) return;
    bootHatchRemainMs -= std::min(ms, bootHatchRemainMs - kHatchRevealMs);
}

SaveArmedPet PetArmed::saved() const {
    SaveArmedPet s;
    s.backupShieldUntilMs = backupShield.saved();
    s.patchBuffUntilMs = patchBuff.saved();
    return s;
}

PetArmed PetArmed::loaded(const SaveArmedPet& s) {
    PetArmed a;
    a.backupShield = Deadline::loaded(s.backupShieldUntilMs);
    a.patchBuff = Deadline::loaded(s.patchBuffUntilMs);
    return a;
}

}  // namespace mal
