// theme.h: where a game concept becomes a colour, once. A screen asks here what colour Epic is, and
// never reaches for a `Pal::RARITY_*` token itself.
//
// Retint a role, or add a theme: assets/PAL_CORE.json. Change what a concept MEANS: this file.
//
// THE TINTING RULE. A tint may only repeat what the screen already says some other way, in a word,
// a count or a shape, or the screen fails the grayscale gate.
#pragma once

#include "core/content/content_crews.h"
#include "core/content/defs.h"
#include "core/render/palette.h"
#include "core/ui/combat_readout.h"

namespace mal {

inline Rgb565 rarityColor(ItemDef::Rarity r) {
    switch (r) {
        case ItemDef::Rarity::Common: return palColor(Pal::RARITY_COMMON);
        case ItemDef::Rarity::Uncommon: return palColor(Pal::RARITY_UNCOMMON);
        case ItemDef::Rarity::Rare: return palColor(Pal::RARITY_RARE);
        case ItemDef::Rarity::Epic: return palColor(Pal::RARITY_EPIC);
    }
    return palColor(Pal::RARITY_COMMON);
}

// The Red/Blue axis: Operators vs. Guardians. Every surface that shows a side
// (a crew name, a duel banner, a team glyph) comes through here.
inline Rgb565 teamColor(CrewTeam team) {
    return palColor(team == CrewTeam::Red ? Pal::TEAM_RED : Pal::TEAM_BLUE);
}

// The combat VS grid's rows. Every one of these is a token that ALREADY carries this
// meaning somewhere on this screen or in the palette's own notes, which is why the set
// adds no colour of its own: the team pair is authored as offense/defense and dual-coded
// with a sword and a shield (PAL_CORE's `team` block), the shield-pool bar on the combat
// screen already draws in TEAM_BLUE and the ransom strip in CALM.
//
// Hues repeat across the set on purpose: speed and a stun are both WARN, a wall and a
// bubble are both TEAM_BLUE. The glyph is what separates them, per the tinting rule
// above: colour may only repeat a meaning the shape already carries.
inline Rgb565 combatVsColor(CombatVsKind k) {
    switch (k) {
        case CombatVsKind::Health:  return palColor(Pal::CALM);
        case CombatVsKind::Power:   return palColor(Pal::TEAM_RED);
        case CombatVsKind::Defense:
        case CombatVsKind::Guard:
        case CombatVsKind::Shield:  return palColor(Pal::TEAM_BLUE);
        case CombatVsKind::Speed:
        case CombatVsKind::Stun:    return palColor(Pal::WARN);
        case CombatVsKind::Dot:     return palColor(Pal::HOT);
        case CombatVsKind::Ransom:  return palColor(Pal::CALM);
        case CombatVsKind::Backup:
        case CombatVsKind::Trap:
        case CombatVsKind::Copy:    return palColor(Pal::INK_DIM);
    }
    return palColor(Pal::INK_DIM);
}

} // namespace mal
