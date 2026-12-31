// stat_rows.cpp: the row models of STAT's flowed pages (stat_rows.h), kept apart from
// the draws because the ARENA's opponent sheet builds a loadout through them too.
#include "core/ui/stat_rows.h"

#include <cstdio>
#include <cstring>
#include <optional>

#include "core/content/creatures/creature_lines.h"
#include "core/content/effect_text.h"
#include "core/content/registry.h"
#include "core/model/loadout.h"
#include "core/model/move_loadout.h"
#include "core/model/pet.h"
#include "core/model/pet_upgrades.h"
#include "core/model/stat_tiers.h"
#include "tunables.h"

namespace mal {

std::vector<ProseRow> eggLoadoutRows() {
    return {{RowKind::Item, "- NO LOADOUT -", {}, {}}};
}

std::vector<ProseRow> buildLoadoutRows(const ContentRegistry& reg,
                                       const MoveLoadout& moveLoad,
                                       const ModSlots& modLoad,
                                       Stage stage) {
    std::vector<ProseRow> out;
    out.push_back({RowKind::Header, "MOVES", {}, {}});
    // One row per unlocked slot: the equipped move, or in an empty one the innate Quick Jab, marked
    // (DEFAULT) as combat falls back to it.
    const MoveDef* def = reg.move(moveLoad.defaultMove());
    const int unlocked = MoveLoadout::slotsForStage(stage);
    for (int i = 0; i < unlocked; ++i) {
        const char* id = moveLoad.equipped(i);
        if (const MoveDef* m = id ? reg.move(id) : nullptr) {
            out.push_back({RowKind::Item, m->displayName, {}, effectText(*m)});
        } else if (def) {
            out.push_back({RowKind::Item, def->displayName, {}, effectText(*def)});
            setProseTag(out.back(), "DEFAULT");
        }
    }

    out.push_back({RowKind::Header, "MODS", {}, {}});
    bool anyMod = false;
    for (int i = 0; i < kModSlots; ++i) {
        if (const char* id = modLoad.equipped(i)) {
            if (const ModDef* m = reg.mod(id)) {
                out.push_back({RowKind::Item, m->displayName, {}, effectText(*m)});
                anyMod = true;
            }
        }
    }
    if (!anyMod) out.push_back({RowKind::Item, "- NONE -", {}, {}});

    return out;
}

void addLineTrait(std::vector<ProseRow>& rows, const char* lineId) {
    const CreatureLine* line = creatureLine(lineId);
    if (!line || !line->traitName) return;
    rows.push_back({RowKind::Header, "LINE", {}, {}});
    ProseRow trait{RowKind::Item, line->traitName, {}, {}};
    std::snprintf(trait.body.buf, sizeof(trait.body.buf), "%s", line->traitText);
    rows.push_back(trait);
}

std::vector<ProseRow> buildTierRows(const int statPoints[kLevelStatCount]) {
    std::vector<ProseRow> out;
    if (!statPoints) return out;
    // Stat order, then rung order: the same order the shared table is written in, and
    // the same order every other stat-indexed readout on the device uses
    // (LevelStat).
    static const char* kStatNames[kLevelStatCount] = {"POWER", "DEFENSE", "SPEED",
                                                      "MAX HEALTH"};
    for (int i = 0; i < kLevelStatCount; ++i) {
        const int points = statPoints[i];
        const int reached = statTiersReached(points);
        ProseRow head{};
        head.kind = RowKind::Header;
        head.label = kStatNames[i];
        // The stat's point total rides its heading, since every "N TO GO" below is measured from
        // it.
        setProseTag(head, "%d PTS", points);
        out.push_back(head);
        for (int t = 0; t < kStatTierCount; ++t) {
            const StatTierDef& def = statTier(static_cast<LevelStat>(i), t);
            ProseRow row{};
            row.label = def.name;
            row.body = statTierText(static_cast<LevelStat>(i), t);
            // Through the shared helper, not `def.points - points`: "how far to the next
            // rung" is the engine's answer to give, and a page that computes its own is
            // how a screen starts disagreeing with the thing it reports on.
            if (t < reached) setProseTag(row, "HELD");
            else if (t == reached) setProseTag(row, "%d TO GO", statTierPointsToNext(points));
            else setProseTag(row, "AT %d", def.points);
            out.push_back(row);
        }
    }
    return out;
}

namespace {

// The BUFFS page as it is built up, a section at a time.
class BuffPage {
public:
    explicit BuffPage(const ContentRegistry& reg) : reg_(reg) {}

    // The heading rows are filed under from here on. It is emitted LAZILY, by the first row
    // that belongs under it: an empty section is not a section, and a page that says
    // PERMANENT over nothing has told the reader something false about the pet.
    void under(const char* heading) { heading_ = heading; }

    ProseRow& add(const char* label) {
        if (heading_) {
            ProseRow head{};
            head.label = heading_;
            head.kind = RowKind::Header;
            rows_.push_back(head);
            heading_ = nullptr;
        }
        ProseRow row{};
        row.label = label;
        rows_.push_back(row);
        return rows_.back();
    }
    ProseRow& addItem(const char* itemId) {
        const ItemDef* d = reg_.item(itemId);
        return d ? addItem(*d) : add(itemId);
    }

    // The pet keeps what an item DID to it (a depth, a direction, a factor) and not which
    // item did it, so a standing effect names whichever item carries it, `magnitude` and
    // all when that is what tells two of them apart. False when no item does.
    bool addByEffect(ItemEffect::Kind kind, std::optional<int> magnitude = std::nullopt,
                     int zone = 0) {
        for (const ItemDef* d : reg_.allItems())
            for (const ItemEffect& e : d->effects)
                if (e.kind == kind && e.zone == zone && (!magnitude || e.magnitude == *magnitude)) {
                    addItem(*d);
                    return true;
                }
        return false;
    }

    std::vector<ProseRow> take() { return std::move(rows_); }

private:
    ProseRow& addItem(const ItemDef& d) {
        ProseRow& row = add(d.displayName);
        row.body = effectText(d);
        return row;
    }

    const ContentRegistry& reg_;
    std::vector<ProseRow> rows_;
    const char* heading_ = nullptr;
};

// A timed buff's countdown is its row's suffix, read fresh each repaint because the page
// rebuilds its rows every draw.
void tagTimeLeft(ProseRow& row, uint32_t remainMs) {
    const uint32_t s = remainMs / 1000u;
    std::snprintf(row.suffix, sizeof(row.suffix), "%u:%02u LEFT", static_cast<unsigned>(s / 60u),
                  static_cast<unsigned>(s % 60u));
}

void addTimedBuffs(BuffPage& page, const BuffReadings& now) {
    if (now.backupRemainMs > 0) tagTimeLeft(page.addItem("backup_drive"), now.backupRemainMs);
    if (now.patchRemainMs == 0) return;
    // FRESH PATCH is granted by an update rather than an item, so it names itself.
    ProseRow& row = page.add("FRESH PATCH");
    std::snprintf(row.body.buf, sizeof(row.body.buf),
                  "+%d%% POWER IN EVERY FIGHT, FROM RUNNING NEWLY UPDATED FIRMWARE.",
                  kPatchBuffPowerPct);
    tagTimeLeft(row, now.patchRemainMs);
}

void addGearBuffs(BuffPage& page, const PetArmed& armed, const BuffReadings& now) {
    for (int z = 0; z < kEndlessZoneCount; ++z) {
        if (now.arming[z].depthMultiplier > 1)
            page.addByEffect(ItemEffect::Kind::ArmDepthMultiplier, now.arming[z].depthMultiplier, z);
        const int start = armed.gear[z].startDepth;
        if (start == ZoneGear::kUseBest)
            page.addByEffect(ItemEffect::Kind::SetStartDepthToBest, std::nullopt, z);
        else if (start != ZoneGear::kNoStart)
            page.addByEffect(ItemEffect::Kind::SetStartDepth, start, z);
    }
}

void addUsbPort(BuffPage& page, const Pet& pet) {
    using Kind = ItemEffect::Kind;
    switch (pet.usb.device) {
        case UsbDevice::None: break;
        case UsbDevice::Signed: page.addByEffect(Kind::ForceEvolveBranchGood); break;
        case UsbDevice::Bad: page.addByEffect(Kind::ForceEvolveBranchBad); break;
        case UsbDevice::Ambig: page.addByEffect(Kind::ForceTrojanDivert); break;
        // The pet keeps the factor and not which soak it was, and only one item has each.
        case UsbDevice::Soak:
            if (!page.addByEffect(Kind::ArmEvolveSoak, pet.usb.soakFactor))
                page.addByEffect(Kind::ArmEvolveSoakLate, pet.usb.soakFactor);
            break;
        case UsbDevice::Halt: page.addByEffect(Kind::ArmEvolveHold); break;
    }
}

// Everything an Epic dish has given this pet for life, in stat order, so a pet carrying
// several reads as one block rather than in whichever order it happened to be fed.
void addPermanentGrants(BuffPage& page, const PetUpgrades& upgrades) {
    if (upgrades.bandwidthRegenMin > 0)
        page.addByEffect(ItemEffect::Kind::BandwidthRegenBonusMin);
    static const ItemEffect::Kind kStatGrants[kLevelStatCount] = {
        ItemEffect::Kind::StatPointPower, ItemEffect::Kind::StatPointDefense,
        ItemEffect::Kind::StatPointSpeed, ItemEffect::Kind::StatPointHealth};
    for (int i = 0; i < kLevelStatCount; ++i)
        if (upgrades.statBonus[i] > 0) page.addByEffect(kStatGrants[i]);
    if (upgrades.xpRatePct > 0) page.addByEffect(ItemEffect::Kind::XpRateBonusPct);
    if (upgrades.favouriteFound) {
        ProseRow& row = page.add("FAVOURITE DISH");
        std::snprintf(row.body.buf, sizeof(row.body.buf), "Loves %s. +%d to every combat stat.",
                      upgrades.favouriteFood ? upgrades.favouriteFood->displayName
                                             : "its favourite",
                      kFavouriteFoodStatBonus);
    }
    if (upgrades.cabinetFound && upgrades.favouriteCabinet) {
        ProseRow& row = page.add("FAVOURITE CABINET");
        std::snprintf(row.body.buf, sizeof(row.body.buf),
                      "Loves %s. +%d Happiness a run, and HOT more often.",
                      upgrades.favouriteCabinet->displayName, kArcadeFavouriteHappy);
    }
}

}  // namespace

std::vector<ProseRow> buildBuffRows(const ContentRegistry& reg, const Pet& pet,
                                    const BuffReadings& now) {
    BuffPage page(reg);
    page.under("ARMED");
    if (pet.grants.restorePoint == RestorePoint::Armed) page.addItem("restore_point");
    addUsbPort(page, pet);
    addTimedBuffs(page, now);
    addGearBuffs(page, pet.armed, now);
    // Last, because these are the rows that never lapse.
    page.under("PERMANENT");
    addPermanentGrants(page, pet.upgrades);
    return page.take();
}

}  // namespace mal
