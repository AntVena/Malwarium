// cfg_rows.h: the shape of the CFG menu, as tables: which rows the settings list and its two
// groups carry, and which screen each one opens. The menu walks them (core/app/game/
// cfg_menu.h) and the screens draw them (core/ui/cfg_screen.h).
#pragma once

#include "core/ui/ui_state.h"  // CfgScreen

namespace mal {

struct SpriteData;

// One CFG settings row: glyph + label + its L3 target. Shared by the top-level
// list and both group screens, so a row reads the same wherever it lives.
struct CfgRow {
    const char* label;
    const SpriteData* icon;   // null in the RADIO group, whose glyph is the on-air mark
    CfgScreen target;
};

// The rows of one CFG list, in the order it shows them.
struct CfgRows {
    const CfgRow* row = nullptr;
    int n = 0;

    const CfgRow& operator[](int i) const { return row[i]; }
    // Where `target` sits, or -1 for a screen this list doesn't open.
    int indexOf(CfgScreen target) const;
};

// The settings list. Includes the DEV "Reset to Hatch" row only when DEV_CFG_RESET_ROW is
// defined (dev_config.h, which needs -DMALWARIUM_DEV).
CfgRows cfgRows();

// The rows of a group screen: Device (UI MODE, BRIGHTNESS, SOUND, VOLUME, THEME,
// BACKGROUND, TRAVEL MODE…) or Radio (PEDIA AP, LINK, AUDIT). Any other screen has none, so
// a caller can ask "is this a group?" by testing the count.
CfgRows cfgGroupRows(CfgScreen group);

// The group screen a child returns to on C (or after applying), or the child's
// own value when it isn't inside one, so a radio toggle backs out to RADIO and
// a top-level row backs out to the list. PediaQr's parent is Radio: it is entered
// from PEDIA AP, which has already applied by then.
CfgScreen cfgParentGroup(CfgScreen s);

} // namespace mal
