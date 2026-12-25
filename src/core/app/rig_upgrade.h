// rig_upgrade.h: what one Rig Shop upgrade is: how often it can be bought and at what
// price, what its row reads before and after a purchase, and whether it runs as a service.
// The upgrades themselves are game_rig_shop.h's.
//
// A row's READOUT is data too, not a formatter: `RigReadout` says where the number
// comes from (a linear ramp off a base, or a tier table) and how to print it, and
// rigSpec() turns that into the same SpecRows every content row produces
// (content/effect_text.h), drawn through the shared aligned grid (ui/widgets.h's
// drawSpecGrid).
#pragma once

#include <cstdint>
#include <cstdio>

#include "core/content/effect_text.h"   // SpecRows/SpecBuilder: the shared readout
#include "tunables.h"                   // RigCostCurve

namespace mal {

enum RigRow : int;   // game_rig_shop.h

// Bandwidth has no purchase cap (unlike every other row): a maxLevel this large is
// never actually reached, so the generic "MAXED" check is permanently false for it.
inline constexpr int kRigLevelUnlimited = 1 << 20;

// Where an owned service's switch sits. A two-way service is only ever On or Off; an
// askable one can also be Ask. Not owned reads Off.
enum class ServiceMode : uint8_t { On, Ask, Off };

enum class RigEffectKind : uint8_t {
    None = 0,          // nothing mutated at buy time: other code reads the level directly
    GrantBandwidth,     // magnitude added to the live Bandwidth pool, capped at the new max
};

// Where a readout's number comes from at a given purchase level.
enum class RigValueCurve : uint8_t {
    Flag = 0,   // no number at all. The label IS the statement ("HOLD B: FILTER")
    Ramp,       // base + level*step (step may be negative: a reducer counts down)
    Tiers,      // level 0 => base, else table[level-1]: for a hand-picked ladder
};

// One line of a rig row's readout. `label` names it, `valueFmt` prints one number
// (carrying its own sign/unit: "+%d%%", "%d+", "%d"), and rigSpec renders the pair
// the player is deciding between as "NOW -> NEXT", collapsing to just NOW once the row
// is maxed. `zeroText` swaps a word in for a 0 value where 0 means "off" rather than
// "zero of something"; a 0 value with no zeroText drops the line entirely, which is how
// a tier row hides its upkeep cost before the first tier is bought.
struct RigReadout {
    const char* label = nullptr;          // nullptr = unused slot
    RigValueCurve curve = RigValueCurve::Flag;
    int base = 0;
    int step = 0;                          // Ramp only
    const int* tiers = nullptr;            // Tiers only
    int tierCount = 0;
    const char* valueFmt = "%d";
    const char* zeroText = nullptr;
};

// Up to two readouts per row: the second is for a row whose purchase moves a
// side-effect too (Disk Maintenance buys a lower trigger AND a higher upkeep), the
// same shape as ModDef's magnitude/magnitude2 pair.
inline constexpr int kMaxRigReadouts = 2;

struct RigUpgradeDef {
    RigRow row;                   // where it sits in kRigUpgrades (game_rig_shop.h)
    const char* id;
    const char* displayName;      // SHOP row name
    // 1 = one-time unlock; N = tiered cap; kRigLevelUnlimited = uncapped
    int maxLevel;
    RigCostCurve curve;
    int costStart;
    int costStep;                  // only kLinear reads this
    RigEffectKind effectKind;
    int effectMagnitude;
    const char* logText;            // Hacker-Log line on purchase
    RigReadout readouts[kMaxRigReadouts];
    // Does this row run as a SERVICE (something that acts on its own, between events,
    // without the player asking), and so belongs on the SHOP's SERVICES screen, where an
    // owned one can be switched off and back on (RigAccount::featureActive)? True for the
    // rows that spend something or take a decision out of the player's hands; false for
    // a row that only ever raises a number or arms a gesture the player still performs,
    // which has nothing to switch off. Trailing, so a row that isn't one says nothing.
    bool service = false;
    // What that service does and what RUNNING it costs, in prose: the description
    // half of the info page a held B opens on the SERVICES board (drawSpecSheet's
    // authored text, under the row's own readout). It is written for a player deciding
    // whether to switch something back on months after buying it, so it says the price
    // of a run and not only the effect. Only a service carries one: a row still on sale
    // explains itself with its readout and the price on its tag.
    const char* serviceInfo = nullptr;
    // Does this service's switch have a THIRD position, ASK, between running and
    // stopped? For a service that spends items the player may want to choose between:
    // ASK hands the choice back each time instead of making it for them. The SERVICES
    // board then reads YES / ASK / NO for the row and B steps through the three
    // (RigAccount::serviceMode). Trailing, so a two-way service says nothing.
    bool askable = false;
};

// This readout's value at purchase level `lvl`.
constexpr int rigValueAt(const RigReadout& r, int lvl) {
    switch (r.curve) {
        case RigValueCurve::Flag: return 0;
        case RigValueCurve::Ramp: return r.base + lvl * r.step;
        case RigValueCurve::Tiers:
            if (lvl <= 0) return r.base;
            return r.tiers[lvl - 1];
    }
    return 0;
}

// A rig row's readout as the same SpecRows every content row produces, so the SHOP
// list and any panel showing one render through the shared grid (drawSpecGrid) rather
// than a bespoke formatter. `level` is the row's current purchase count
// (RigAccount::level).
inline SpecRows rigSpec(const RigUpgradeDef& d, int level) {
    SpecBuilder s;
    const bool maxed = level >= d.maxLevel;
    for (const RigReadout& r : d.readouts) {
        if (!r.label) continue;
        if (r.curve == RigValueCurve::Flag) {
            s.flag(r.label);
            continue;
        }
        const int now = rigValueAt(r, level);
        if (now == 0 && !r.zeroText) continue;      // nothing owned on this axis yet
        char nowText[12];
        if (now == 0) std::snprintf(nowText, sizeof(nowText), "%s", r.zeroText);
        else          std::snprintf(nowText, sizeof(nowText), r.valueFmt, now);
        if (maxed) {
            s.add(r.label, "%s", nowText);
            continue;
        }
        char nextText[12];
        std::snprintf(nextText, sizeof(nextText), r.valueFmt, rigValueAt(r, level + 1));
        s.add(r.label, "%s -> %s", nowText, nextText);
    }
    return s.out;
}

}  // namespace mal
