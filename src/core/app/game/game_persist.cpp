#include "core/app/game.h"

#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "version.h"

namespace mal {

// Persistence ----------------------------------------

// Every collection below is reserved to the exact count before it is filled. The
// count is always known from the live container, and a vector that grows into place
// instead allocates a whole doubling ladder, which costs nothing in total but leaves
// the free heap in pieces, and the size of the largest PIECE is what persistSave's
// guard reads. Reserving is what keeps building a save from being the thing that
// makes the save look unaffordable.
//
// One section per restore* below, in the same order, so each pair reads side by side.
// Every capture is a read, so unlike applySave the order carries no dependency.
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
    d.heldFlag = flag_ ? flag_->bssid : 0;   // v80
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
    // Inventory: resolve each saved id to the registry's stable pointer (the
    // borrowed-id contract); drop ids no longer present in content.
    player_.bag = Inventory{};
    for (const auto& s : d.items) {
        const ItemDef* def = registry_.item(s.id);
        if (def && s.qty > 0) player_.bag.add(def->id, s.qty);
    }
}

void Game::restoreHistory(const SaveData& d) {
    // Event log: replay oldest-first into a fresh ring.
    log_ = EventLog{};
    for (const auto& e : d.log)
        log_.push(static_cast<LogEventType>(e.type), e.text);
}

void Game::restoreRadio(const SaveData& d) {
    // The v38 slot is deliberately not read back: it held a standing internet opt-in,
    // and this device now goes online only for the duration of a job somebody started
    // (see Game::netConnectWanted). A save carrying the old bit lands off the 'net.

    // Audit-capture toggle (v6). A pre-v6 blob defaults it OFF. Rebuild the policy
    // SM from the persisted intent. The hot/cooldown clock starts fresh (no RTC,
    // like Lockout): a reboot clears any in-flight PENALTY window. The 5/5 CSF
    // recovery window is the one exception (Pet::dying).
    air_.capture() = AuditCapture{};
    air_.capture().setEnabled(d.auditCaptureEnabled != 0, nowMs_);

    // Audit SHAKES dedup ledger (v7), so a reboot never re-credits a handshake already
    // counted. A pre-v7 blob carries an empty ledger (dedup rebuilds from scratch
    // that session). (v33 dropped the NETS/seenBssids set; see save.h.)
    air_.handshakes().seed(d.seenHandshakeBssids);

    // A held flag (v80) cannot resume its window, so the first tick banks it as a seal
    // would (flagTick).
    flag_.reset();
    if (d.heldFlag) flag_ = FlagRun::opened(d.heldFlag, 1u, FlagSource::Elsewhere);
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
    achBanner_.clear();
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
    installPet(player_.pet.creature);   // a Store-vacated save has none
    if (player_.pet.creature) {
        lastModelMs_ = nowMs_;
        // Backfill any slot the v24 tail didn't cover (a pre-v24 blob leaves
        // ALL of them Unset here), then drop any restored equip that no longer
        // matches its slot's stamped kind: the invariant is enforced on load,
        // and a wrong-typed equip is dropped.
        stampSlotKinds();
        enforceSlotKindInvariant();
    }
}

// The device's preferences, through the record's own mapping. Runs after restoreRadio,
// which arms capture. The theme is applied
// through setThemePick, which validates it against the collected-items shelf, so this
// runs after restoreOperator: any earlier, an earned set reads as locked. A set the
// device has not unlocked leaves the theme in force where it was.
void Game::restoreSettings(const SaveData& d) {
    Settings loaded = Settings::loaded(d.settings);
    const int theme = loaded.theme;
    loaded.theme = settings_.theme;
    settings_ = loaded;
    setThemePick(theme);
    // The escalating-audit invariant, normalized on load against the capture restoreRadio
    // armed: a save from before the single AuditMode control could hold capture-on with
    // scan-off. Capture depends on the scan, so pull the scan up to match.
    if (air_.capture().enabled()) settings_.setNetScan(true);
}

// The chosen background, validated rather than trusted: one the operator does not own is
// not a state this game should be able to boot into, so it lands on AUTO. Ownership is
// derived from the raised species, the cleared areas and the bracket tally, and the first
// of those is rebuilt from the rack, the records and the active pet, so this runs last.
// Asked any earlier, every earned background would read as unowned.
void Game::settleBackgroundPick() {
    if (!backgroundOwned(player_.op.backgroundPick)) player_.op.backgroundPick = SceneId::None;
}

void Game::applySave(const SaveData& d) {
    // Order matters where a step validates against an earlier one: the collected shelf
    // folds in the bag, installPet tallies into the raised species, and the settings and
    // background validate against what everything above restored.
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
    // The save now has to record this build, or the next boot grants it again.
    markSaveDirty();
}

void Game::persistSave() {
    if (!store_) return;
    // An explicit persistSave() ASSERTS there is something worth writing, so it says so
    // before anything below can turn it away. Every guard past this point leaves the
    // flag set, so the next tick tries again (the contract kSaveHeapFloorBytes
    // documents). The ten "persist immediately" call sites (a laid egg, a hatch, a
    // retire) rely on this. The autosave path reaches here only when it already wanted
    // a write; a landed one clears the flag on the way out regardless.
    save_.markDirty();
    // Defer rather than risk the write. A save fires off a timer, so it can land while
    // something else holds the heap: on device, the audit capture arming is the
    // measured case. The write stays owed, so the next tick tries again and the only
    // cost is that it lands a few seconds later; attempting it without room costs a
    // device reset (setHeapProbe).
    //
    // TWO CHECKS, because the write allocates in two stages. captureSave() builds the
    // SaveData's own vectors, and those can spend the headroom the first check
    // approved, so the second check runs after the SaveData exists. It is the one
    // standing between the allocator and everything below it.
    if (!saveHasHeadroom()) { save_.noteDeferred(heapHeadroom()); return; }
    const SaveData captured = captureSave();
    // The second check's firing is otherwise unobservable: the SaveData whose
    // allocation triggered it is freed on the way out, so a sampler looking at the heap
    // afterwards sees a healthy number. The count is the evidence the guard works.
    if (!saveHasHeadroom()) { save_.noteDeferred(heapHeadroom()); return; }
    // buffer() grows the blob only when this save needs more than the last one left,
    // and is reached only from behind kSaveGrowHeapFloorBytes, which saveHeapFloor()
    // demands for that case.
    std::vector<uint8_t>& blob = save_.buffer();
    serializeSaveInto(captured, blob);
    // A store that refused the write leaves the blob on flash older than RAM. After a
    // reboot the progress is gone, and a pet just hatched is replaced by the one
    // before it. Treating it as a write that landed is what makes it silent: nothing
    // would retry, and saveNow() would tell the travel-sleep path it was safe to power
    // down on a save that never happened. A short write is usually transient.
    if (!store_->save(blob)) {
        save_.noteWriteFailed(nowMs_);
        return;
    }
    save_.noteLanded(nowMs_);
}

bool Game::saveNow() {
    if (!store_) return true;   // nothing to lose: no store, no state to strand
    // Unconditional, because the state is about to leave RAM. Passive decay moves the
    // model without marking itself, and persistSave's own opening line covers that.
    // The return value is the dirty flag, which clears ONLY on a write that landed, so
    // false means the state is still only in RAM, whether the heap guard turned the
    // write away or the store refused it. Either way the caller must not power down.
    persistSave();
    return !save_.dirty();
}

}  // namespace mal
