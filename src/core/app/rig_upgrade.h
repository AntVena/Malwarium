// rig_upgrade.h: what one Rig Shop upgrade is: how often it can be bought and at what price, what
// its row reads, and whether it runs as a service. The upgrades are game_rig_shop.h's.
// A row's READOUT is data and not a formatter: rigSpec() turns it into the SpecRows every content
// row produces (content/effect_text.h).
#pragma once

#include <cstdint>
#include <cstdio>

#include "core/content/effect_text.h"   // SpecRows/SpecBuilder: the shared readout
#include "tunables.h"                   // RigCostCurve

namespace mal {

enum RigRow : int;   // game_rig_shop.h

// Never reached, so its row never reads MAXED.
inline constexpr int kRigLevelUnlimited = 1 << 20;

// Not owned reads Off, and only an askable service can be Ask.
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

// One line of a rig row's readout: "NOW -> NEXT", or just NOW once maxed. `zeroText` is a word for
// a 0 that means "off"; without one a 0 drops the line.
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

// The second is for a purchase that moves a side-effect too, as Disk Maintenance's upkeep.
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
    // Does it act on its own, between events? Such a row can be switched off on the SERVICES
    // screen. True where it spends something or takes a decision out of the player's hands.
    bool service = false;
    // What it does and what a RUN of it costs, for a player deciding whether to switch it back on
    // months later (the page a held B opens).
    const char* serviceInfo = nullptr;
    // Has its switch a THIRD position, ASK? For one that spends items the player may want to choose
    // between.
    bool askable = false;
};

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
