// content_themes.h: the colour sets an operator can OWN, in the order CFG lists them, and how each
// is come by. The colours are PAL_CORE's (assets/PAL_CORE.json's `themes`), one row here per set
// (test_theme_table_covers_the_palette).
//
// OWNERSHIP IS NOT STORED: a chip theme is unlocked by this DEVICE having ever held its chip
// (OperatorShelves::itemCollected), so the chip can be lost or sold and the set stays.
//
// THE PALETTE NAME IS THE SAVE, never a row number: adding a set in the middle must not re-point
// somebody's theme.
#pragma once

#include <cstdint>
#include <cstring>

namespace mal {

// A set that changes how LEGIBLE the device is must never need luck, so those are Start. Taste is
// loot.
enum class ThemeSource : uint8_t {
    Start,   // available from the first boot
    Chip,    // the palette chip `earnedById` names has been held at some point
};

struct ThemeDef {
    // The set's JSON key, as palThemeByName resolves it. What the save carries.
    const char* palette;
    const char* name;       // what a person reads on the picker
    // The line under the header while the row is focused: where the set comes from.
    const char* earnedBy;
    ThemeSource source;
    // Chip: the item whose having been held unlocks this (items/rare_kit.h). A gate checks that it
    // resolves and that a container pays it out.
    const char* earnedById = nullptr;
};

// The two every device has, then the ones a commendation pays out.
inline constexpr ThemeDef kThemes[] = {
    {"base", "STANDARD", "YOURS FROM THE START", ThemeSource::Start},
    // An accessibility setting you have to be lucky to own is not one.
    {"high-contrast", "HIGH CONTRAST", "YOURS FROM THE START", ThemeSource::Start},

    {"synthwave", "SYNTHWAVE", "LOOT: A COMMENDATION CACHE", ThemeSource::Chip,
     "sunset_rom"},
    {"terminal", "TERMINAL", "LOOT: A COMMENDATION CACHE", ThemeSource::Chip,
     "phosphor_tube"},
    {"amber", "AMBER", "LOOT: A COMMENDATION CACHE", ThemeSource::Chip,
     "amber_tube"},
    {"daylight", "DAYLIGHT", "LOOT: A COMMENDATION CACHE", ThemeSource::Chip,
     "daylight_filter"},
    {"dot-matrix", "DOT MATRIX", "LOOT: A COMMENDATION CACHE", ThemeSource::Chip,
     "pocket_lcd"},
    {"night-vision", "NIGHT VISION", "LOOT: A COMMENDATION CACHE", ThemeSource::Chip,
     "redshift_lens"},
};
inline constexpr int kThemeCount = sizeof(kThemes) / sizeof(kThemes[0]);

// nullptr for an item that is not a palette chip. A chip is inert in the bag, and stops being loot
// once its set is unlocked.
inline const ThemeDef* themeForChip(const char* itemId) {
    if (!itemId) return nullptr;
    for (const ThemeDef& t : kThemes)
        if (t.source == ThemeSource::Chip && t.earnedById &&
            std::strcmp(t.earnedById, itemId) == 0)
            return &t;
    return nullptr;
}

}  // namespace mal
