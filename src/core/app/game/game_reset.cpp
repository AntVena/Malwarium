// game_reset.cpp: the factory reset, in its two halves: the per-pet state (resetToHatch) and
// everything the device keeps across pets (wipeDeviceProgress).

#include "core/app/game.h"

namespace mal {

void Game::wipeDeviceProgress() {
    // Everything the device knows that OUTLIVES a pet is the Operator record, and every
    // radio consent (out of the box, all three are off). resetToHatch() clears the
    // per-pet half; together they are a device with no history. Not cleared: the device
    // preferences (brightness, UI mode, sound), which are settings rather than progress,
    // and the SD-backed network and peer ledgers (core/net/network_ledger.h,
    // peer_ledger.h), which are files on a card the operator can remove. The SHAKES
    // handshake ledger is cleared, truncating its card file, because it is the dedup set
    // for the record's handshake count.
    player_.op = Operator{};
    air_.handshakes().clear();
    linkPlay_.forgetFlags();
    achBanner_.clear();
    setAuditMode(AuditMode::Off);      // seals capture with the scan, per the ladder
    setApEnabled(false);
    setLinkMode(LinkMode::Off);
    // The saved copy goes at once, whatever becomes of the write the new egg asks for.
    if (store_) store_->clear();
}

void Game::resetToHatch() {
    // RESET PET (also the dev shortcut: host key / device gesture / tests): replace the
    // Pet record with a fresh egg and leave the Operator alone. A new pet, same player:
    // the tag, the wallet, the spare mods, the ARCH rack, the tallies, the 'Pedia and the
    // rank all stand. WIPE EVERYTHING replaces the Operator first (wipeDeviceProgress).
    // The sample mods are the device's first-egg kit, which layEgg keeps. Screens
    // start afresh when they are entered, all but the cabinets, whose dial keeps its setting.
    player_.pet = Pet{};
    player_.pet.mods = ModSlots::starting();
    player_.bag = Inventory::starting();
    log_ = EventLog{};
    arcadeScreen_.reset();
    startHatch();
}

}  // namespace mal
