// game_reset.cpp: the factory reset, in its two halves: the per-pet state (resetToHatch) and
// everything the device keeps across pets (wipeDeviceProgress).

#include "core/app/game.h"

namespace mal {

void Game::wipeDeviceProgress() {
    // What OUTLIVES a pet is the Operator and the radio consents, all off out of the box;
    // resetToHatch() clears the per-pet half. Kept: the device preferences, which are not progress,
    // and the network and peer ledgers, files on a card the operator can remove. The handshake
    // ledger goes, with its file: it is the dedup set for the record's handshake count.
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
