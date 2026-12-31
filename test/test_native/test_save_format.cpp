// test_save_format.cpp: native gates for the save blob's bytes (core/model/save.cpp): where
// every version's fields sit, and what a damaged or an older blob reads back as. Writing a
// save and reading it back cannot see a field that moved, because both directions move
// together; the bytes pinned here can.
#include "test_gates.h"

namespace {

// A save with every field set, no two neighbours alike.
class Filler {
public:
    SaveData save() {
        SaveData d;
        pet(d.active);
        d.active.usbDivert = u8();
        d.activeArmed.backupShieldUntilMs = u32();
        d.activeArmed.patchBuffUntilMs = u32();
        op(d.op);
        settings(d.settings);
        d.firmwareCode = u32();
        for (int i = 0; i < 2; ++i) {
            SaveStack s;
            text(s.id);
            s.qty = i32();
            d.items.push_back(s);
            SaveLogEntry e;
            e.type = u8();
            text(e.text);
            d.log.push_back(e);
        }
        d.settings.auditCaptureEnabled = u8();
        d.seenHandshakeBssids = {0x0A0000000001ull, 0x0B0000000002ull};
        d.tourney = {u32(), u8(), u8(), u8()};
        d.heldFlag = 0x0C0000000003ull;
        return d;
    }

private:
    uint32_t next() { return ++n_; }
    uint8_t u8() { return static_cast<uint8_t>(next() % 250 + 1); }
    uint16_t u16() { return static_cast<uint16_t>(0x100 + next()); }
    uint32_t u32() { return 0x01000000u + next(); }
    int32_t i32() { return static_cast<int32_t>(0x02000000u + next()); }
    template <size_t N> void text(char (&s)[N]) {
        std::snprintf(s, N, "x%u", static_cast<unsigned>(next()));
    }
    std::vector<uint8_t> bytes() { return {u8(), u8()}; }
    std::vector<int32_t> ints() { return {i32(), i32()}; }
    std::vector<SaveId> ids() {
        std::vector<SaveId> v(2);
        for (SaveId& s : v) text(s.id);
        return v;
    }

    void pet(SaveStoredPet& p) {
        text(p.id);
        for (int32_t* v : {&p.hunger, &p.frag, &p.happy, &p.mistakes, &p.debuffs, &p.generation,
                           &p.defragCount, &p.combatLevel, &p.combatXp, &p.bestDeepWebDepth,
                           &p.bestDarkWebDepth, &p.bandwidthRegenBonusMin, &p.xpRateBonusPct})
            *v = i32();
        for (uint8_t* v : {&p.ghost, &p.favouriteFound, &p.shieldActive, &p.shieldSpent,
                           &p.yubiSpent, &p.usbBranch, &p.usbSoak, &p.usbHold})
            *v = u8();
        for (uint32_t* v : {&p.timeInStageMs, &p.dyingElapsedMs, &p.bootHatchRemainMs}) *v = u32();
        for (int32_t& v : p.statPoints) v = i32();
        for (int32_t& v : p.statBonus) v = i32();
        for (uint8_t& v : p.slotKinds) v = u8();
        for (uint16_t& v : p.bondBp) v = u16();
        for (SaveId& s : p.equippedMoves) text(s.id);
        for (SaveId& s : p.equippedMods) text(s.id);
        text(p.favouriteFood);
        // Off no counter, so every byte an earlier version wrote stays the one pinned below.
        std::strcpy(p.favouriteCabinet, "stacker");
        p.cabinetFound = 1;
        p.ownedMoves = ids();
        p.foodsEaten = ids();
    }

    void op(SaveOperator& o) {
        text(o.hackerTag);
        text(o.crewId);
        text(o.homeNetworkName);
        for (int32_t* v : {&o.bits, &o.petsRaised, &o.networksSeen, &o.hackerRank,
                           &o.bwUpgradeCount, &o.rackSlotUpgradeCount, &o.scrapingClusterLevel,
                           &o.dataMiningLevel, &o.bossWins, &o.stackerWins, &o.tourneyWins,
                           &o.pvpWins, &o.mergesCooked, &o.flagsTaken, &o.flagsDefended,
                           &o.flagsHeld, &o.handshakesSeen, &o.equippedTitle, &o.shakesSpent})
            *v = i32();
        for (uint32_t* v : {&o.lifetimeUptimeMs, &o.lifetimeSteps, &o.achievementsMask,
                            &o.recipesUnlocked, &o.rigServicesOff, &o.rigServicesAsk,
                            &o.titlesUnlocked, &o.cantSigils})
            *v = u32();
        for (uint8_t* v : {&o.fragAmountTier, &o.fragTriggerTier, &o.itemTabsUnlocked,
                           &o.bulkOpenUnlocked, &o.mergeHubUnlocked, &o.backgroundPick,
                           &o.autoProgress, &o.diveGear.autoRestart, &o.diveGear.startKind,
                           &o.diveGear.deviceKind, &o.useEncounterBypass})
            *v = u8();
        // The first two bytes off the counter, so the bytes v25 wrote stay the ones pinned below.
        const uint16_t seen = u16(), beaten = u16();
        o.malbeastSeen = {static_cast<uint8_t>(seen), static_cast<uint8_t>(seen >> 8), 0x01, 0x5A,
                          0x5C};
        o.malbeastDefeated = {static_cast<uint8_t>(beaten), static_cast<uint8_t>(beaten >> 8),
                              0x02, 0x5B, 0x5D};
        o.homeNetworkKey = 0x0D0E0F1011121314ull;
        text(o.diveGear.startItem.id);
        text(o.diveGear.deviceItem.id);
        for (std::vector<uint8_t>* v :
             {&o.ownedModCounts, &o.achievementEarned, &o.achievementNotified, &o.quoteStates,
              &o.recipeOwned, &o.storyRead, &o.tipsSeen, &o.sectorCleared, &o.bossUnlocked,
              &o.subCleared, &o.subBossUnlocked})
            *v = bytes();
        for (std::vector<int32_t>* v : {&o.ownedModReqLevels, &o.arcadePlays, &o.arcadeWins,
                                        &o.arcadeBest, &o.speciesDiveDepths})
            *v = ints();
        for (std::vector<SaveId>* v : {&o.ownedMods, &o.seenCreatures, &o.arcadeIds,
                                       &o.raisedCreatures, &o.collectedItems, &o.speciesDiveIds})
            *v = ids();
        o.rigLevelsExt = {u16(), u16()};
        o.flagLocks = {{0x0E0000000004ull, u32()}, {0x0F0000000005ull, u32()}};
        std::strcpy(o.arcadeHot.id, "hot");
        // Off no counter, so every byte an earlier version wrote stays the one pinned below.
        o.crawlGear.autoRestart = 0x61;
        o.crawlGear.startKind = 0x62;
        o.crawlGear.deviceKind = 0x63;
        std::strcpy(o.crawlGear.startItem.id, "crawl_start");
        std::strcpy(o.crawlGear.deviceItem.id, "crawl_device");
        o.rack.resize(2);
        for (SaveStoredPet& p : o.rack) pet(p);
        o.records.resize(2);
        for (SaveRecord& r : o.records) {
            text(r.id);
            r.status = u8();
            r.generation = i32();
        }
    }

    void settings(SaveSettings& s) {
        s.brightness = i32();
        text(s.theme);
        for (uint8_t* v : {&s.uiMode, &s.careAlerts, &s.soundMode, &s.volume, &s.exploreSound,
                           &s.netScanEnabled, &s.apEnabled, &s.linkMode})
            *v = u8();
    }

    uint32_t n_ = 0;
};

using Blob = std::vector<uint8_t>;

Blob fullBlob() { return serializeSave(Filler().save()); }

// What a build of `version` would have written: the stream up to where its fields end.
Blob stamped(const Blob& full, uint16_t version, size_t size) {
    Blob b(full.begin(), full.begin() + static_cast<std::ptrdiff_t>(size));
    b[4] = static_cast<uint8_t>(version);
    b[5] = static_cast<uint8_t>(version >> 8);
    return b;
}

bool loads(const Blob& b) {
    SaveData d;
    return deserializeSave(b, d);
}

uint32_t checksum(const Blob& b, size_t from, size_t to) {
    uint32_t h = 2166136261u;
    for (size_t i = from; i < to; ++i) h = (h ^ b[i]) * 16777619u;
    return h;
}

// Where each version's fields end in the full blob, and a checksum of the ones it added
// (for the oldest, of everything up to there).
//
// THESE ROWS ARE DEVICES IN PEOPLE'S HANDS. A row that no longer matches means a save already
// written would be misread: put the codec back, never the row. A new version adds one row.
struct VersionBytes {
    uint16_t version;
    size_t end;
    uint32_t sum;
};
constexpr VersionBytes kVersions[] = {
    {53, 1728, 0xb71fe6f9u},
    {54, 1728, 0x811c9dc5u},
    {55, 1738, 0xde3494d4u},
    {56, 1750, 0x4d844a2bu},
    {57, 1812, 0x4e98def7u},
    {58, 1813, 0xd90c17dbu},
    {59, 1821, 0x08567e28u},
    {60, 1824, 0x7581cf5fu},
    {61, 1828, 0xe2a29e74u},
    {62, 1878, 0x10eb2120u},
    {63, 1882, 0x8a46ee33u},
    {64, 1906, 0x95c4ec81u},
    {65, 1910, 0xdbb4cba4u},
    {66, 1914, 0xcdb0386cu},
    {67, 1916, 0xa4807992u},
    {68, 1918, 0x02858abau},
    {69, 1922, 0x94766289u},
    {70, 1922, 0x811c9dc5u},
    {71, 1923, 0x150c764fu},
    {72, 2106, 0x7f77b897u},
    {73, 2106, 0x811c9dc5u},
    {74, 2126, 0x92b0698du},
    {75, 2156, 0xcefc53abu},
    {76, 2164, 0xda352f14u},
    {77, 2165, 0xd80c1648u},
    {78, 2216, 0x7f01c78fu},
    {79, 2217, 0xe40c292cu},
    {80, 2245, 0xe2177f75u},
    {81, 2257, 0xd9ab6f6cu},
    {82, 2261, 0x39152421u},
    {83, 2275, 0xc62e5ef3u},
    {84, 2326, 0xa30639e1u},
    {85, 2350, 0x42a0397cu},
    {86, 2427, 0xcc4578fdu},
};

size_t endOf(uint16_t version) {
    for (const VersionBytes& v : kVersions)
        if (v.version == version) return v.end;
    return 0;
}

void setId(char* cell, const char* id) {
    std::memset(cell, 0, kSaveIdCap);
    std::strncpy(cell, id, kSaveIdCap - 1);
}

}  // namespace

// --- Gate: every version's fields are where the builds that wrote them put them ---
void test_save_bytes_stay_where_they_were_written() {
    const Blob full = fullBlob();
    CHECK(std::size(kVersions) == kSaveVersion - kOldestAcceptedVersion + 1);
    size_t from = 6;
    uint16_t version = kOldestAcceptedVersion;
    for (const VersionBytes& v : kVersions) {
        CHECK(v.version == version++);
        // The shortest blob that version can be read from is the one it wrote.
        size_t end = from;
        while (end < full.size() && !loads(stamped(full, v.version, end))) ++end;
        const uint32_t sum = checksum(full, from, end);
        if (end != v.end || sum != v.sum)
            std::printf("    {%d, %zu, 0x%08xu},\n", v.version, end, static_cast<unsigned>(sum));
        CHECK(end == v.end && sum == v.sum);
        // ...and everything in it was understood: written again, it is the same bytes.
        SaveData d;
        CHECK(deserializeSave(stamped(full, v.version, end), d));
        const Blob again = serializeSave(d);
        CHECK(again.size() >= end && std::equal(full.begin() + 6, full.begin() + end,
                                                again.begin() + 6));
        from = end;
    }
    CHECK(from == full.size());
}

// --- Gate: a blob cut short anywhere is refused whole, and leaves nothing half-read ---
void test_save_cut_short_reads_as_empty() {
    const Blob full = fullBlob();
    for (size_t size = 0; size < full.size(); ++size) {
        SaveData d = Filler().save();
        CHECK(!deserializeSave(Blob(full.begin(), full.begin() + size), d));
        CHECK(d.active.id[0] == '\0' && d.op.bits == 0 && d.op.rack.empty());
    }
    Blob foreign = full;
    foreign[0] ^= 1;
    CHECK(loads(full) && !loads(foreign));
}

// --- Gate: text that lost its end in a damaged blob is ended on the way in ---
void test_save_text_always_ends() {
    const SaveData d = Filler().save();
    const Blob full = serializeSave(d);
    const auto smear = [&full](const char* text, int cap) {
        Blob b = full;
        const std::string cell(text, std::strlen(text) + 1);
        const auto at = std::search(b.begin(), b.end(), cell.begin(), cell.end());
        CHECK(at != b.end());
        std::fill(at, at + cap, uint8_t{'Z'});
        SaveData out;
        CHECK(deserializeSave(b, out));
        return out;
    };
    CHECK(std::strlen(smear(d.active.id, kSaveIdCap).active.id) == kSaveIdCap - 1);
    CHECK(std::strlen(smear(d.op.crewId, kSaveIdCap).op.crewId) == kSaveIdCap - 1);
    CHECK(std::strlen(smear(d.op.homeNetworkName, kSaveNetNameCap).op.homeNetworkName) ==
          kSaveNetNameCap - 1);
}

// --- Gate: a run longer than what it describes is read past, not into the next field ---
void test_save_runs_longer_than_their_owner_are_read_past() {
    const SaveData d = Filler().save();
    const Blob full = serializeSave(d);
    const auto grown = [&](size_t countAt, size_t entryAt, size_t entrySize) {
        Blob b = full;
        ++b[countAt];
        const Blob entry(entrySize, uint8_t{0xFF});
        b.insert(b.begin() + static_cast<std::ptrdiff_t>(entryAt), entry.begin(), entry.end());
        return b;
    };
    const auto intact = [&](const Blob& b) {
        SaveData out;
        CHECK(deserializeSave(b, out));
        const Blob again = serializeSave(out);
        CHECK(again == full);
    };
    // A rack tail with more entries than the rack: v57's stat bonuses and XP rate.
    const size_t rates = (kLevelStatCount + 1) * 4;
    intact(grown(endOf(57) - 2 * rates - 2, endOf(57), rates));
    // More mod slots than this build has.
    const std::string first(d.active.equippedMods[0].id,
                            std::strlen(d.active.equippedMods[0].id) + 1);
    const auto slot = std::search(full.begin(), full.end(), first.begin(), first.end());
    const size_t slots = static_cast<size_t>(slot - full.begin());
    intact(grown(slots - 2, slots + kModSlots * kSaveIdCap, kSaveIdCap));
    // v72's palates: a pet past the rack, and a food past the dictionary.
    const size_t palate = 2 + 1;                       // a byte count, and its one byte
    Blob b = grown(endOf(72) - 2 * palate - 2, endOf(72), 0);
    const Blob extra = {1, 0, 0xFF};
    b.insert(b.begin() + static_cast<std::ptrdiff_t>(endOf(72)), extra.begin(), extra.end());
    b[endOf(72) - 1] |= 0xF0;
    intact(b);
}

// --- Gate: a retired id is replaced wherever a save can hold one, and only in old saves ---
void test_save_retired_ids_are_replaced_everywhere() {
    SaveData d = Filler().save();
    const auto cells = [](SaveData& s) {
        std::vector<char*> out = {s.active.id, s.active.favouriteFood, s.op.diveGear.startItem.id,
                                  s.op.diveGear.deviceItem.id, s.op.crawlGear.startItem.id,
                                  s.op.crawlGear.deviceItem.id};
        for (SaveStoredPet& p : s.op.rack) {
            out.push_back(p.id);
            out.push_back(p.favouriteFood);
            out.push_back(p.foodsEaten[0].id);
        }
        for (SaveRecord& r : s.op.records) out.push_back(r.id);
        for (SaveStack& i : s.items) out.push_back(i.id);
        for (auto* v : {&s.op.seenCreatures, &s.op.raisedCreatures, &s.op.speciesDiveIds,
                        &s.op.collectedItems, &s.active.foodsEaten})
            for (SaveId& i : *v) out.push_back(i.id);
        return out;
    };
    int rows = 0;
    const RenamedId* table = renamedIds(rows);
    CHECK(rows > 0);
    for (int i = 0; i < rows; ++i) {
        for (char* c : cells(d)) setId(c, table[i].from);
        const Blob blob = serializeSave(d);
        // The number alone gates the pass, so the stream is left whole under each.
        for (const bool old : {true, false}) {
            Blob b = blob;
            b[4] = static_cast<uint8_t>(table[i].sinceVersion - (old ? 1 : 0));
            SaveData out;
            CHECK(deserializeSave(b, out));
            for (const char* id : {out.active.id, out.op.rack[1].id, out.op.records[1].id,
                                   out.items[1].id, out.op.seenCreatures[1].id,
                                   out.op.raisedCreatures[1].id, out.op.speciesDiveIds[1].id,
                                   out.op.collectedItems[1].id})
                CHECK(std::strcmp(id, old ? table[i].to : table[i].from) == 0);
        }
    }
    // The fields that arrived after the last rename ride the newest version below it.
    const RenamedId& newest = table[rows - 1];
    Blob b = serializeSave(d);
    b[4] = static_cast<uint8_t>(newest.sinceVersion - 1);
    SaveData out;
    CHECK(deserializeSave(b, out));
    for (const char* id : {out.active.favouriteFood, out.active.foodsEaten[1].id,
                           out.op.rack[1].favouriteFood, out.op.rack[1].foodsEaten[0].id})
        CHECK(std::strcmp(id, newest.to) == 0);
}

// --- Gate: a pet owns the innate move whatever its record lists, or its line's kit if nothing ---
void test_a_thawed_pet_always_has_its_first_move() {
    const ContentRegistry r = ContentRegistry::embedded();
    SaveStoredPet s;
    std::strcpy(s.id, "paypup");
    const Pet bare = Pet::thawed(s, r, 0);
    const MoveLoadout kit = MoveLoadout::startingForLine(r, bare.creature->line);
    CHECK(kit.owned().size() > 1 && bare.moves.owned().size() == kit.owned().size());
    s.ownedMoves = {SaveId{"packet_storm"}};
    const Pet listed = Pet::thawed(s, r, 0);
    CHECK(listed.moves.owned().size() == 2);
    CHECK(std::strcmp(listed.moves.owned()[0], listed.moves.defaultMove()) == 0);
}

// --- Gate: a zero that would stop a pet learning is not believed ---
void test_save_soak_is_never_zero() {
    SaveStoredPet damaged;
    std::strcpy(damaged.id, "paypup");
    damaged.usbSoak = 0;
    const ContentRegistry r = ContentRegistry::embedded();
    CHECK(Pet::thawed(damaged, r, 0).usb.soakFactor == 1);
}

// --- Gate: a save is written into memory taken once, up front ---
void test_save_buffer_is_taken_once() {
    const SaveData d = Filler().save();
    Blob buf;
    serializeSaveInto(d, buf);
    CHECK(buf.capacity() >= kSaveReserveBytes && buf == serializeSave(d));
    const uint8_t* const at = buf.data();
    serializeSaveInto(d, buf);
    CHECK(buf.data() == at && buf == serializeSave(d));
}
