// dump_content.cpp: the firmware's content tables as JSON on stdout, for the web 'Pedia
// (tools/gen_pedia_data.py). It links the real tables, expander and wild roster, so nothing parses
// C++: descriptions come out substituted, with each row's stat line and the zones each wild is met
// in.
//
// No framebuffer, no assets and no engine, so `make pedia` compiles it directly, anywhere.
#include <cstdio>
#include <cstring>
#include <string>

#include "core/app/achievement_goals.h"   // achievementTrigger/Goal: kGoalAll resolution
#include "core/content/areas/area_defs.h"
#include "core/content/content_achievements.h"
#include "core/content/content_recipes.h"
#include "core/content/content_tables.h"
#include "core/content/content_tournament.h"
#include "core/content/creatures/creature_lines.h"
#include "core/content/items/item_families.h"
#include "core/content/effect_text.h"
#include "core/model/move_loadout.h"
#include "core/model/wild_roster.h"
#include "tunables.h"

using namespace mal;

namespace {

// JSON string escape. The tables hold UTF-8 prose (em dashes, ellipses); those bytes
// pass through untouched, only the structural characters and control bytes need care.
void jstr(const char* s) {
    std::putchar('"');
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s ? s : "");
         *p; ++p) {
        switch (*p) {
            case '"': std::fputs("\\\"", stdout); break;
            case '\\': std::fputs("\\\\", stdout); break;
            case '\n': std::fputs("\\n", stdout); break;
            case '\r': std::fputs("\\r", stdout); break;
            case '\t': std::fputs("\\t", stdout); break;
            default:
                if (*p < 0x20) std::printf("\\u%04x", *p);
                else std::putchar(*p);
        }
    }
    std::putchar('"');
}

void field(const char* key, const char* val, bool comma = true) {
    jstr(key);
    std::fputs(": ", stdout);
    jstr(val);
    if (comma) std::fputs(", ", stdout);
}

void fieldInt(const char* key, int val, bool comma = true) {
    jstr(key);
    std::printf(": %d%s", val, comma ? ", " : "");
}

void fieldBool(const char* key, bool val, bool comma = true) {
    jstr(key);
    std::printf(": %s%s", val ? "true" : "false", comma ? ", " : "");
}

// The bundle's `type` is the SCREEN's word for the band, so it comes from the engine's
// own itemTypeName rather than from a copy here. A second table drifts silently: it
// still compiles when a band is added, and every row in the new band ships to the web
// 'Pedia under whatever the fallthrough happened to return.
const char* itemTypeKey(ItemDef::Type t) { return itemTypeName(t); }

const char* contextKey(ItemDef::Context c) {
    switch (c) {
        case ItemDef::Context::Anytime: return "Anytime";
        case ItemDef::Context::LockoutOnly: return "LockoutOnly";
        case ItemDef::Context::PreEncounter: return "PreEncounter";
    }
    return "Anytime";
}

const char* useKey(ItemDef::Use u) {
    switch (u) {
        case ItemDef::Use::Consume: return "Consume";
        case ItemDef::Use::OpenContainer: return "OpenContainer";
        case ItemDef::Use::Rollback: return "Rollback";
        case ItemDef::Use::Repartition: return "Repartition";
        case ItemDef::Use::DecryptEgg: return "DecryptEgg";
        case ItemDef::Use::PlayCryptogram: return "PlayCryptogram";
        case ItemDef::Use::GuaranteeDefrag: return "GuaranteeDefrag";
    }
    return "Consume";
}

const char* stageKey(Stage s) {
    switch (s) {
        case Stage::BootSector: return "BootSector";
        case Stage::Process: return "Process";
        case Stage::Script: return "Script";
        case Stage::Daemon: return "Daemon";
    }
    return "BootSector";
}

// A nullptr id field is meaningful (no line, no successor): emit JSON null, not "".
void fieldIdOrNull(const char* key, const char* val, bool comma = true) {
    jstr(key);
    std::fputs(": ", stdout);
    if (val) jstr(val);
    else std::fputs("null", stdout);
    if (comma) std::fputs(", ", stdout);
}

// One comma-separated string in a JSON list.
void listItem(const char* val, bool& first) {
    if (!first) std::fputs(", ", stdout);
    jstr(val);
    first = false;
}

// `"zones": [...]`: the name of every place that `ladderHas(area)` or `endlessHas(zone)`
// says yes to, the ladder first.
template <typename LadderHas, typename EndlessHas>
void fieldZones(LadderHas ladderHas, EndlessHas endlessHas, bool inArena = false) {
    std::fputs("\"zones\": [", stdout);
    bool first = true;
    for (int a = 0; a < kAreaCount; ++a)
        if (ladderHas(a)) listItem(area(a).name, first);
    for (const EndlessZoneDef* z : kEndlessZones)
        if (endlessHas(*z)) listItem(z->name, first);
    if (inArena) listItem(kTourneyName, first);
    std::fputs("]", stdout);
}

void dumpCreatures() {
    std::fputs("\"creatures\": [\n", stdout);
    // Family by family, in kCreatureLines order: the roster has no flat form, and
    // this order is what the 'Pedia lists species in.
    int i = 0;
    for (const CreatureLine& line : kCreatureLines)
    for (int r = 0; r < line.count; ++r, ++i) {
        const CreatureDef& c = line.rows[r];
        std::fputs("  {", stdout);
        field("id", c.id);
        field("name", c.displayName);
        field("stage", stageKey(c.stage));
        field("sprite", c.spriteName);
        fieldIdOrNull("evolvesToId", c.evolvesToId);
        fieldIdOrNull("evolvesToGoodId", c.evolvesToGoodId);
        fieldIdOrNull("evolvesToBadId", c.evolvesToBadId);
        fieldIdOrNull("line", c.line);
        fieldIdOrNull("hint", c.hint);
        fieldIdOrNull("context", c.context, /*comma=*/false);
        std::fputs(i + 1 < kCreatureCount ? "},\n" : "}\n", stdout);
    }
    std::fputs("],\n", stdout);
}

void dumpEggLines() {
    std::fputs("\"eggLines\": [\n", stdout);
    for (int i = 0; i < kEggLinesCount; ++i) {
        const EggLineDef& e = kEggLines[i];
        std::fputs("  {", stdout);
        field("id", e.id);
        field("name", e.displayName, /*comma=*/false);
        std::fputs(i + 1 < kEggLinesCount ? "},\n" : "}\n", stdout);
    }
    std::fputs("],\n", stdout);
}

void dumpItems() {
    std::fputs("\"items\": [\n", stdout);
    int i = 0;
    forEachItem([&](const ItemDef& d) {
        std::fputs("  {", stdout);
        field("id", d.id);
        field("name", d.displayName);
        field("type", itemTypeKey(d.type));
        field("rarity", rarityName(d.rarity));
        // The expanded description + the derived stat line: exactly the two strings
        // the device's own detail screen draws.
        field("effect", effectText(d).c_str());
        field("stats", statLine(d).c_str());
        field("context", contextKey(d.context));
        field("use", useKey(d.use));
        fieldInt("bits", d.bitsPrice, /*comma=*/false);
        std::fputs(++i < kItemCount ? "},\n" : "}\n", stdout);
    });
    std::fputs("],\n", stdout);
}

bool inPool(const char* id, const char* const* pool, int count) {
    for (int i = 0; i < count; ++i)
        if (std::strcmp(pool[i], id) == 0) return true;
    return false;
}

// `zones` is every place whose pool holds the mod, read off the pools a drop is rolled from.
// A mod's tier is no substitute: a pool may hold any tier, and the endless zones have none.
void dumpMods() {
    std::fputs("\"mods\": [\n", stdout);
    for (int i = 0; i < kModsCount; ++i) {
        const ModDef& d = kMods[i];
        std::fputs("  {", stdout);
        field("id", d.id);
        field("name", d.displayName);
        field("tag", d.effectTag);
        field("effect", effectText(d).c_str());
        field("stats", statLine(d).c_str());
        field("rarity", rarityName(d.rarity));
        fieldInt("tier", d.powerTier);
        // The player-facing gate. Authored per row and not derivable from the tier, so it
        // has to travel on the wire: there is no formula the 'Pedia could recover it from.
        fieldInt("equipLevel", modEquipLevel(d));
        fieldBool("oneShot", d.oneShot);
        fieldIdOrNull("line", d.line);
        fieldZones([&](int a) { return inPool(d.id, area(a).modPoolIds, area(a).modPoolCount); },
                   [&](const EndlessZoneDef& z) {
                       return inPool(d.id, z.modPoolIds, z.modPoolCount);
                   },
                   arenaOnlyMod(d.id));
        std::fputs(i + 1 < kModsCount ? "},\n" : "}\n", stdout);
    }
    std::fputs("],\n", stdout);
}

// The EXPL ladder, in order: the name each mod tier is headed with. `tier` is areaTier's
// derived depth, which is what a mod's own `tier` field above is comparable against.
void dumpAreas() {
    std::fputs("\"areas\": [\n", stdout);
    for (int i = 0; i < kAreaCount; ++i) {
        const AreaDef& a = area(i);
        std::fputs("  {", stdout);
        field("name", a.name);
        fieldInt("tier", areaTier(i), /*comma=*/false);
        std::fputs(i + 1 < kAreaCount ? "},\n" : "}\n", stdout);
    }
    std::fputs("],\n", stdout);
}

// Does any of a place's `count` wilds (`wildOf(variant)`) stand on roster row `row`?
template <typename WildOf>
bool fields(int row, uint32_t count, WildOf wildOf) {
    for (uint32_t v = 0; v < count; ++v)
        if (wildMalbeastIndex(wildOf(v).name) == row) return true;
    return false;
}

// The wild roster in save-bit order. `moves` is the authored kit and then the creature's
// signature (CombatEnemy::signatureMoveId), because what a wild is worth farming for is
// what it can teach. `zones` is every place that fields it, the ladder first and then the
// endless zones, asked of the same functions a walk asks.
void dumpMalbeasts() {
    std::fputs("\"malbeasts\": [\n", stdout);
    for (int i = 0; i < kWildMalbeastCount; ++i) {
        const CombatEnemy e = wildMalbeastAt(i);
        std::fputs("  {", stdout);
        field("id", wildMalbeastId(i));
        field("name", e.name);
        field("sprite", e.spriteName);
        fieldInt("tier", e.diffPips);
        fieldInt("hp", e.maxHealth);
        fieldInt("speed", e.speed);
        std::fputs("\"moves\": [", stdout);
        bool first = true;
        for (const char* id : e.moveIds) listItem(id, first);
        if (e.signatureMoveId) listItem(e.signatureMoveId, first);
        std::fputs("], ", stdout);
        fieldZones([&](int a) {
                       return fields(i, kWildMalbeastVariants,
                                     [&](uint32_t v) { return wildMalbeastIn(a, v); });
                   },
                   [&](const EndlessZoneDef& z) {
                       return fields(i, static_cast<uint32_t>(z.wildCount),
                                     [&](uint32_t v) { return endlessWild(z, 0, v); });
                   });
        std::fputs(i + 1 < kWildMalbeastCount ? "},\n" : "}\n", stdout);
    }
    std::fputs("],\n", stdout);
}

const char* familyKey(MoveFamily f) {
    switch (f) {
        case MoveFamily::Strike: return "Strike";
        case MoveFamily::Guard:  return "Guard";
        case MoveFamily::Stun:   return "Stun";
        case MoveFamily::Dot:    return "Dot";
        case MoveFamily::Drain:  return "Drain";
    }
    return "?";
}

// Is this the rider some area's signature boss introduces (AreaDef::apexThreatMoveId)?
bool isThreatRider(const MoveDef& m) {
    for (int a = 0; a < kAreaCount; ++a)
        if (const char* id = area(a).apexThreatMoveId)
            if (std::strcmp(id, m.id) == 0) return true;
    return false;
}

void dumpMoves() {
    const char* innate = MoveLoadout().defaultMove();
    std::fputs("\"moves\": [\n", stdout);
    for (int i = 0; i < kMovesCount; ++i) {
        const MoveDef& d = kMoves[i];
        std::fputs("  {", stdout);
        field("id", d.id);
        field("name", d.displayName);
        field("kind", moveKindTag(d.kind));
        fieldInt("power", d.power);
        fieldInt("turns", d.channelTurns);
        field("effect", effectText(d).c_str());
        field("stats", statLine(d).c_str());
        field("minStage", stageKey(d.minStage));
        field("family", familyKey(moveFamily(d)));
        fieldBool("threat", isThreatRider(d));
        fieldBool("innate", std::strcmp(innate, d.id) == 0);
        fieldIdOrNull("line", d.line, /*comma=*/false);
        std::fputs(i + 1 < kMovesCount ? "},\n" : "}\n", stdout);
    }
    std::fputs("],\n", stdout);
}

// The MERGE HUB table. Ids only: an ingredient id IS an item id, and the site already
// has the item table, so resolving names here would put a second copy of every dish name
// in the data file for the generator to keep in step. What only the firmware knows is the
// ROW: which dish a method makes, what it costs, and which dish it wants met first.
//
// No `wire`: that number is a save-bit identity, meaningless off-device, and publishing
// it would invite the site to key on it. The output id is the table's own key
// (recipeIndexByOutput), and it is an item id the site can join on.
void dumpRecipes() {
    std::fputs("\"recipes\": [\n", stdout);
    for (int i = 0; i < kMergeRecipeCount; ++i) {
        const MergeRecipe& r = kMergeRecipes[i];
        std::fputs("  {", stdout);
        field("name", r.displayName);
        field("output", r.outputId);
        fieldInt("outputQty", r.outputQty);

        std::fputs("\"inputs\": [", stdout);
        bool first = true;
        for (const RecipeInput& in : r.inputs) {
            if (!in.id) continue;
            if (!first) std::fputs(", ", stdout);
            first = false;
            std::fputs("{", stdout);
            field("id", in.id);
            fieldInt("qty", in.qty, /*comma=*/false);
            std::fputs("}", stdout);
        }
        std::fputs("], ", stdout);

        // The met-the-dish gate, empty on most rows.
        std::fputs("\"requires\": [", stdout);
        first = true;
        for (const char* id : r.requiresItems) {
            if (!id) continue;
            if (!first) std::fputs(", ", stdout);
            first = false;
            jstr(id);
        }
        std::fputs("]", stdout);
        std::fputs(i + 1 < kMergeRecipeCount ? "},\n" : "}\n", stdout);
    }
    std::fputs("],\n", stdout);
}

// The achievement catalogue. `trigger` goes out ALREADY EXPANDED: the row writes `{n}`
// and the resolved goal is substituted here (app/achievement_goals.h), so a kGoalAll row
// publishes the real set size and the site never has to know what the sentinel means.
void dumpAchievements() {
    std::fputs("\"achievements\": [\n", stdout);
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef& d = kAchievements[i];
        std::fputs("  {", stdout);
        field("key", d.id);
        field("name", d.displayName);
        field("trigger", achievementTrigger(d).c_str());
        field("icon", (std::string("ICON_ACH_") + d.id).c_str());
        fieldInt("goal", achievementGoal(d));
        fieldBool("hidden", d.hidden, /*comma=*/false);
        std::fputs(i + 1 < kAchievementCount ? "},\n" : "}\n", stdout);
    }
    std::fputs("]\n", stdout);
}

}  // namespace

int main() {
    std::printf("{\n\"care\": {\"goodMax\": %d, \"badMax\": %d},\n", kCareGoodMax, kCareDying - 1);
    dumpCreatures();
    dumpEggLines();
    dumpItems();
    dumpMods();
    dumpAreas();
    dumpMalbeasts();
    dumpMoves();
    dumpRecipes();
    dumpAchievements();
    std::fputs("}\n", stdout);
    return 0;
}
