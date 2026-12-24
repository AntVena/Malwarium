#include "core/app/game/camo_art.h"

#include <cstring>
#include <vector>

#include "core/content/registry.h"

namespace mal {

const SpriteData* camoTargetSprite(const ContentRegistry& reg, const CamoTarget& t,
                                   const char* rivalSprite, Stage wearer) {
    switch (t.source) {
        case CamoTarget::Source::Own:
            return nullptr;
        case CamoTarget::Source::Rival:
            return rivalSprite ? reg.sprite(rivalSprite) : nullptr;
        case CamoTarget::Source::Line:
            break;
    }
    const CreatureLine* cl = t.line ? reg.creatureLine(t.line) : nullptr;
    if (!cl || cl->count <= 0) return nullptr;
    // The highest row that has not passed the wearer's stage, falling back to the lowest row
    // for a line whose ladder starts above it. The first row of a tie wins, so a branching
    // line answers with the same creature every time it is asked.
    const CreatureDef* pick = &cl->rows[0];
    for (int i = 1; i < cl->count; ++i) {
        const CreatureDef& r = cl->rows[i];
        if (r.stage > wearer) continue;
        if (pick->stage > wearer || r.stage > pick->stage) pick = &r;
    }
    return reg.creatureSprite(*pick);
}

const SpriteData* restingCamoSprite(const ContentRegistry& reg, const CreatureDef* pet, int slot) {
    if (!pet) return nullptr;
    std::vector<const CreatureLine*> others;
    for (const CreatureLine* l : reg.allCreatureLines())
        if (!pet->line || std::strcmp(l->id, pet->line) != 0) others.push_back(l);
    if (others.empty()) return nullptr;      // a roster of one family has nobody to be
    const int n = static_cast<int>(others.size());
    const CreatureLine* reach = others[((slot % n) + n) % n];
    return camoTargetSprite(reg, {CamoTarget::Source::Line, reach->id}, /*rivalSprite=*/nullptr,
                            pet->stage);
}

}  // namespace mal
