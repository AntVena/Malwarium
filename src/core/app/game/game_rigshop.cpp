#include "core/app/game.h"
#include "core/is_index.h"

#include "core/app/game_rig_shop.h"

// game_rigshop.cpp: buying, granting and switching on the Rig Shop account
// (Operator::rig), and the RigShopHost methods Game implements for the SHOP screen
// (game/rig_shop_screen.cpp). These stay on Game because a purchase moves more than the
// account: the wallet, the live Bandwidth pool, the log and the save.

namespace mal {

void Game::leaveToCarousel() { show(Nav::Cursor); }

void Game::armHoldB() {
    held_.arm(Button::B, nowMs_);
}

void Game::markDirty() { dirty_ = true; }

void Game::toggleRigService(int row) {
    if (!player_.op.rig.toggleService(row)) return;   // nothing bought here has a switch
    const char* line = "SERVICE STOPPED";
    if (kRigUpgrades[row].askable) {
        const ServiceMode m = player_.op.rig.serviceMode(row);
        line = m == ServiceMode::On  ? "SERVICE SET YES"
             : m == ServiceMode::Ask ? "SERVICE SET ASK"
                                     : "SERVICE SET NO";
    } else if (player_.op.rig.featureActive(row)) {
        line = "SERVICE STARTED";
    }
    log_.push(LogEventType::ItemUsed, line);
    dirty_ = true;
    markSaveDirty();
}

void Game::buyRigUpgrade(int row) {
    if (!player_.op.rig.offered(row)) return;   // MAXED/OWNED, or gated: inert
    if (!player_.op.spend(player_.op.rig.costFor(row))) return;   // NOT ENOUGH BITS: inert
    grantRigLevel(row, 1);
    dirty_ = true;
}

void Game::grantRigLevel(int row, int levels) {
    if (!isIndex(row, kRigUpgradeCount) || levels <= 0) return;
    const RigUpgradeDef& def = kRigUpgrades[row];
    for (int i = 0; i < levels; ++i) {
        ++player_.op.rig.level[row];
        // Bandwidth is the one row with an immediate effect: the freshly-owned pool
        // capacity is available to farm with right away, not just on the next regen
        // tick. Applied per level so a multi-level grant tops up by the whole amount.
        if (def.effectKind == RigEffectKind::GrantBandwidth) {
            bandwidth_.add(def.effectMagnitude, rig().bandwidthMax());
        }
    }
    log_.push(LogEventType::ItemGained, def.logText);
    markSaveDirty();
}

}  // namespace mal
