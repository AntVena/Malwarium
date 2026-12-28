#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "version.h"

namespace mal {

// One section per restore* below, in the same order, so each pair reads side by side. Each
// list is reserved to its exact count first: one that grows leaves the free heap in pieces, and
// persistSave's guard reads the largest piece.
SaveData Game::captureSave() const {
    SaveData d;
    d.firmwareCode = kFirmwareVersionCode;
    captureBag(d);
    captureHistory(d);
    captureRadio(d);
    captureOperator(d);
    captureTourneyRun(d);
    captureActivePet(d);
    captureSettings(d);
    return d;
}

void Game::captureBag(SaveData& d) const {
    d.items.reserve(player_.bag.stacks().size());
    for (const auto& s : player_.bag.stacks()) {
        SaveStack ss;
        std::strncpy(ss.id, s.id, kSaveIdCap - 1);
        ss.qty = s.qty;
        d.items.push_back(ss);
    }
}

void Game::captureHistory(SaveData& d) const {
    // Log, chronological oldest-first (at(0) is newest), so a restore replays it.
    d.log.reserve(static_cast<size_t>(log_.size()));
    for (int i = log_.size() - 1; i >= 0; --i) {
        const LogEntry& e = log_.at(i);
        SaveLogEntry se;
        se.type = static_cast<uint8_t>(e.type);
        std::strncpy(se.text, e.text, kSaveTextCap - 1);
        d.log.push_back(se);
    }
}

// The radio consents are the Settings record's (captureSettings). Capture persists as
// intent only: hot/cooldown timers are runtime-only (no RTC).
void Game::captureRadio(SaveData& d) const {
    d.auditCaptureEnabled = air_.capture().enabled() ? 1 : 0;   // v6

    // v7: the real-radio SHAKES dedup ledger + the lifetime handshake count, so
    // unique-credit survives a reboot (never re-count on return). The card holds the
    // full rotating history; the save stores only the most-recent
    // kHandshakeDedupSaveCap keys as the card-less fallback (newest at the back).
    const std::vector<uint64_t>& shakeKeys = air_.handshakes().keys();
    const size_t keep = shakeKeys.size() < static_cast<size_t>(kHandshakeDedupSaveCap)
                            ? shakeKeys.size()
                            : static_cast<size_t>(kHandshakeDedupSaveCap);
    d.seenHandshakeBssids.assign(shakeKeys.end() - keep, shakeKeys.end());
    d.heldFlag = linkPlay_.savedFlag();   // v80
}

void Game::captureOperator(SaveData& d) const { d.op = player_.op.saved(registry_, nowMs_); }

void Game::captureTourneyRun(SaveData& d) const {
    d.tourney = tourney_ ? tourney_->saved() : SaveTourney{};
}

void Game::captureActivePet(SaveData& d) const {
    d.active = player_.pet.stored(nowMs_);
    d.activeArmed = player_.pet.armed.saved();
}

void Game::captureSettings(SaveData& d) const { d.settings = settings_.saved(); }

void Game::restoreBag(const SaveData& d) {
    player_.bag = Inventory{};
    for (const auto& s : d.items) {
        const ItemDef* def = registry_.item(s.id);
        if (def && s.qty > 0) player_.bag.add(def->id, s.qty);
    }
}

void Game::restoreHistory(const SaveData& d) {
    for (const auto& e : d.log)
        log_.push(static_cast<LogEventType>(e.type), e.text);
}

void Game::restoreRadio(const SaveData& d) {
    // The v38 slot held a standing internet opt-in, and is not read back: this device goes
    // online only for a job somebody started (Game::netConnectWanted).
    air_.capture().setEnabled(d.auditCaptureEnabled != 0, nowMs_);

    air_.handshakes().seed(d.seenHandshakeBssids);

    // A held flag (v80) cannot resume its window, so the first tick banks it as a seal
    // would (LinkPlay::tickFlags).
    linkPlay_.restoreFlag(d.heldFlag);
}

// The player across every pet, through the record's own mapping. A Store-vacated save (no
// active pet) still carries all of it. What follows the load reads state outside the
// record: the bag, the active pet's save, and the background a raised species brings.
void Game::restoreOperator(const SaveData& d) {
    player_.op = Operator::loaded(d.op, d.active.equippedMods, registry_);
    sweepCollectedItems();     // fold in whatever the bag holds: seeds a pre-v40 save
    if (d.op.speciesDiveIds.empty() && d.active.bestDeepWebDepth > 0)
        // Pre-v40: one pet's own record is the only dive history that was ever kept, so
        // credit it to that pet's species. Deeper dives by earlier pets were never
        // recorded, so they cannot be recovered.
        player_.op.shelves.recordDive(registry_.creature(d.active.id), d.active.bestDeepWebDepth);
    // Every species the rack or the records still point at was raised to get there, so
    // it belongs in the tally whatever the blob says. That rebuilds a pre-v39 save, which
    // carries no tally at all. The active pet is covered by installPet.
    for (const SaveStoredPet& p : player_.op.arch.rack) markCreatureRaised(p.id);
    for (const SaveRecord& r : player_.op.arch.records) markCreatureRaised(r.id);
    // Bandwidth isn't persisted (it refills on reboot), so re-seed the live pool to the
    // restored cap and a loaded save boots with a full farm pool.
    bandwidth_.set(bandwidthMax(), bandwidthMax());
}

void Game::restoreTourneyRun(const SaveData& d) { tourney_ = TourneyRun::loaded(d.tourney); }

// The active pet, through the same mapping as a rack Deploy, then what the save keeps of
// its armed part. Runs after restoreOperator, which replaces the raised-species tally
// that installPet adds to.
void Game::restoreActivePet(const SaveData& d) {
    player_.pet = Pet::thawed(d.active, registry_, nowMs_);
    player_.pet.armed = PetArmed::loaded(d.activeArmed);
    player_.pet.armed.hungerCharged = player_.pet.model.isStarving();
    installPet(player_.pet.creature);   // a Store-vacated save has none
    // A save from before slot kinds leaves them all Unset, with moves in them that may
    // not suit what they are stamped as.
    if (player_.pet.creature) player_.pet.settleSlots(registry_);
}

// Runs after restoreRadio, which arms capture, and after restoreOperator: setThemePick
// refuses a theme whose items the shelf does not hold.
void Game::restoreSettings(const SaveData& d) {
    Settings loaded = Settings::loaded(d.settings);
    const int theme = loaded.theme;
    loaded.theme = settings_.theme;
    settings_ = loaded;
    setThemePick(theme);
    // Capture depends on the scan, and an older save could hold the one without the other.
    if (air_.capture().enabled()) settings_.setNetScan(true);
}

// Runs last: what is owned follows from the raised species, and those are only complete once
// the rack, the records and the active pet are back.
void Game::settleBackgroundPick() {
    if (!backgroundOwned(player_.op.backgroundPick)) player_.op.backgroundPick = SceneId::None;
}

// Runs once, from the constructor, so nothing here clears what a running game holds.
void Game::applySave(const SaveData& d) {
    restoreBag(d);
    restoreHistory(d);
    restoreRadio(d);
    restoreOperator(d);
    restoreTourneyRun(d);
    restoreActivePet(d);
    restoreSettings(d);
    settleBackgroundPick();
    save_.settle(nowMs_);
}

void Game::grantPatchBuff() {
    // An empty save has no pet to carry it, and a vacated one gets its next egg fresh.
    if (!player_.pet.creature) return;
    player_.pet.armed.patchBuff = Deadline::in(lifetimeUptimeMs(), kPatchBuffMs);
    char line[28];
    std::snprintf(line, sizeof line, "FRESH PATCH +%d%% POWER", kPatchBuffPowerPct);
    log_.push(LogEventType::ItemGained, line);
    markSaveDirty();
}

void Game::persistSave() {
    if (!store_) return;
    // Marked before anything can turn the write away, so whatever does leaves it owed.
    save_.markDirty();
    // A write attempted without room resets the device (setHeapProbe). Asked again below,
    // because the capture allocates too.
    if (!saveHasHeadroom()) { save_.noteDeferred(heapHeadroom()); return; }
    const SaveData captured = captureSave();
    if (!saveHasHeadroom()) { save_.noteDeferred(heapHeadroom()); return; }
    std::vector<uint8_t>& blob = save_.buffer();
    serializeSaveInto(captured, blob);
    if (!store_->save(blob)) {
        save_.noteWriteFailed(nowMs_);
        return;
    }
    save_.noteLanded(nowMs_);
}

bool Game::saveNow() {
    if (!store_) return true;   // nothing to lose: no store, no state to strand
    persistSave();
    return !save_.dirty();
}

}  // namespace mal
