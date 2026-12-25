// vault_screen.h: the Hacker face's VAULT slot, as a feature that owns its own state.
//
// The VAULT cashes in what a pet has no use for: sealed caches, opened for a reward draw,
// and Decryptograms, played as a board. Its rows are the owned stacks of either kind,
// read off the inventory each time. The screen holds its cursor and the reveal of what
// the last opening paid (one cache, or a bulk open); what a row is spent on, and the
// payout itself, are the game's, reached through VaultHost.
#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "core/app/game/screen_host.h"
#include "core/device/platform.h"

namespace mal {

class Framebuffer;
struct ItemDef;

// What the cache-yield reveal (Nav::CacheYield) shows: one opened cache's result. The
// opening has already paid it by the time the reveal is up, so this is the screen's
// alone, held while it is open. The ItemDefs live in the static registry.
inline constexpr int kMaxCacheDraws = 2;   // the most any cache draws, which its row is held to
struct CacheReveal {
    const ItemDef* cache = nullptr;
    int bits = 0;
    const ItemDef* items[kMaxCacheDraws] = {};
    int itemCount = 0;
};

// What the bulk-open reveal (Nav::BulkYield) shows: the totals across every cache opened
// in one action, one tally row per distinct item, and the reveal's scroll cursor.
struct BulkReveal {
    struct Tally {
        const ItemDef* def = nullptr;
        int count = 0;
    };
    const ItemDef* cache = nullptr;   // the cache that was opened in bulk
    int cachesOpened = 0;
    int bits = 0;
    std::vector<Tally> tally;
    int row = 0;

    void add(const CacheReveal& one) {
        ++cachesOpened;
        bits += one.bits;
        for (int i = 0; i < one.itemCount; ++i) count(one.items[i]);
    }

private:
    void count(const ItemDef* d) {
        for (Tally& t : tally)
            if (t.def == d) { ++t.count; return; }
        tally.push_back({d, 1});
    }
};

// What the VAULT needs from the game. Game implements it; a test can too.
class VaultHost : public virtual ScreenHost {
public:
    // Bulk Open (a Rig Shop row): a held B opens the focused cache's whole stack.
    virtual bool bulkOpenUnlocked() const = 0;

    // A cache opens for a reward draw, a Decryptogram rolls a quote and starts a board.
    virtual void cashVaultRow(const ItemDef& d) = 0;
    virtual void openWholeStack(const ItemDef& cache) = 0;

protected:
    ~VaultHost() = default;
};

class VaultScreen {
public:
    // The owned cashable stacks, tickets first and then richest cache first, capped at
    // `max`. The rows input, the hold and the draw all read. Returns the count.
    static int rows(const VaultHost& host, const ItemDef** out, int max);

    void enter() { row_ = 0; }
    void onButton(VaultHost& host, const ButtonEvent& ev);
    void stepList(const VaultHost& host, int dir);
    void stepBulkReveal(int dir);
    // With Bulk Open owned, B on a cache row is a tap/hold pair: the release cashes the
    // one row, a hold past kBulkOpenHoldMs opens every copy of that cache.
    bool holdB(VaultHost& host, uint32_t heldMs);
    void releaseB(VaultHost& host);
    void draw(Framebuffer& fb, const VaultHost& host) const;

    // The reveals (Nav::CacheYield, Nav::BulkYield). The opening has already paid by the
    // time one is up, so any confirm or back dismisses it to the list.
    void showReveal(const CacheReveal& r) { reveal_ = r; }
    void showBulkReveal(BulkReveal r) { bulk_ = std::move(r); }
    void onReveal(VaultHost& host, const ButtonEvent& ev);
    void onBulkReveal(VaultHost& host, const ButtonEvent& ev);
    void drawReveal(Framebuffer& fb, const VaultHost& host) const;
    void drawBulkReveal(Framebuffer& fb, const VaultHost& host) const;

    int row() const { return row_; }
    const CacheReveal* reveal() const { return reveal_ ? &*reveal_ : nullptr; }
    const BulkReveal* bulkReveal() const { return bulk_ ? &*bulk_ : nullptr; }

private:
    // The focused row, re-parked on the first when the list shrank under the cursor.
    // Null on an empty VAULT.
    const ItemDef* focused(const VaultHost& host);

    static constexpr int kMaxRows = 16;
    int row_ = 0;
    std::optional<CacheReveal> reveal_;
    std::optional<BulkReveal> bulk_;
};

}  // namespace mal
