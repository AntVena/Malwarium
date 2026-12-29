// rig_shop_screen.h: the Hacker face's SHOP slot, as a feature that owns its own state.
//
// The SHOP is three views behind one slot: the storefront list, the SERVICES switchboard
// its head slot opens, and one service's info page, which a HELD B opens from the board.
// RigShopScreen holds which view is up and the cursors inside each. The Rig Shop account
// it sells into (levels, service switches, the wallet) is the Operator record's, which
// the screen reads by const reference and changes only through RigShopHost.
#pragma once

#include <cstdint>

#include "core/app/game/screen_host.h"
#include "core/app/game_rig_shop.h"
#include "core/app/operator.h"
#include "core/content/effect_text.h"
#include "core/device/platform.h"

namespace mal {

class Framebuffer;

enum class ShopView : uint8_t { Rows, Services, ServiceInfo };

// What the SHOP needs from the game. Game implements it; a test can too.
class RigShopHost : public virtual ScreenHost {
public:
    // Disk Maintenance's per-run price is its row's multiple of the pet's defrag price.
    virtual int defragCost() const = 0;

    virtual void buyRigUpgrade(int row) = 0;
    virtual void toggleRigService(int row) = 0;

protected:
    ~RigShopHost() = default;
};

// The SHOP list, under the header band.
constexpr int kRigRowTop = 34;
constexpr int kRigVisibleRows = 3;
constexpr int kRigRowPitch = 54;

class RigShopScreen {
public:
    // Every entry opens on the storefront, cursor on the first purchasable row.
    void enter(const RigShopHost& host);
    void onButton(RigShopHost& host, const ButtonEvent& ev);
    // B released on the SERVICES board before the hold landed: flip the focused service.
    void releaseB(RigShopHost& host);
    // B held `heldMs` so far. On the SERVICES board, past kScreenHoldMs, it opens the
    // focused service's info page and leaves the service switched as it was. True once
    // the hold has landed, so the release that follows is not also a tap.
    bool holdB(RigShopHost& host, uint32_t heldMs);
    // Step the open view's cursor `dir`, wrapping: the storefront's walks the SERVICES
    // head slot and every offered row, the board's walks the owned services. The info
    // page has no cursor.
    void stepList(const RigShopHost& host, int dir);
    void draw(Framebuffer& fb, const RigShopHost& host, int beat) const;

    ShopView view() const { return view_; }
    // A RigRow, or kRigSlotServices on the head slot. A slot, which differs from a row
    // POSITION by every row the list is filtering out.
    int slot() const { return slot_; }
    int serviceRow() const { return serviceRow_; }

private:
    void onRows(RigShopHost& host, const ButtonEvent& ev);
    void onServices(RigShopHost& host, const ButtonEvent& ev);
    void onServiceInfo(RigShopHost& host, const ButtonEvent& ev);
    void openServiceInfo(RigShopHost& host);
    // The kRigUpgrades row the SERVICES cursor is on, back at the top when the list has
    // shrunk under it; -1 on an empty board.
    int focusedService(const RigShopHost& host) const;
    int nextSlot(const RigShopHost& host, int cur, int dir) const;
    // The info page's readout: the row's own rigSpec plus the live per-run price. The
    // renderer and A's paging both read it, since paging needs the readout's height.
    static SpecRows serviceSpec(const RigShopHost& host, int row);
    static int serviceProseLines(const RigShopHost& host, int row);
    void drawRows(Framebuffer& fb, const RigShopHost& host, int beat) const;
    void drawServicesHead(Framebuffer& fb, const RigShopHost& host, int rowY, int beat) const;
    void drawUpgradeRow(Framebuffer& fb, const RigShopHost& host, int row, int rowY,
                        int beat) const;
    void drawServices(Framebuffer& fb, const RigShopHost& host, int beat) const;
    void drawServiceInfo(Framebuffer& fb, const RigShopHost& host) const;

    ShopView view_ = ShopView::Rows;
    int slot_ = 0;
    int serviceRow_ = 0;
    int serviceScroll_ = 0;
};

}  // namespace mal
