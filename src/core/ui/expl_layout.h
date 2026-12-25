// expl_layout.h: the row the EXPL picker (expl_picker.cpp) and the EXPL list (expl_screen.cpp)
// both draw, so an activity reads like the zones behind it.
#pragma once

#include "core/render/canvas.h"
#include "core/render/color.h"
#include "core/ui/layout.h"
#include "core/ui/widgets.h"   // RowFocus

namespace mal {

class ContentRegistry;
class Framebuffer;
struct SpriteData;

// List geometry. A row is two lines, a TITLE (name + right-anchored state tag) over a dim
// DETAIL line (depth, progress, the boss waiting at the end), with a 20x20 glyph column to
// its left. The title's x and the tag's right margin are the budget every
// area/sub-area/boss name is held to (test_expl_names_stay_scrollable).
constexpr int kExplListTop = 26;
constexpr int kExplListBottom = kActiveH - 16;           // the hint band
constexpr int kExplIconX = kMargin;
constexpr int kExplTextX = kExplIconX + kRowIcon + 2;

// A row's bar, `pitch` tall from `y`, with the cursor in the margin beside the glyph column.
void drawExplRowFocus(Framebuffer& fb, int y, int pitch);

// The ink of a name that can be entered. The focused one pulses INK <-> ACCENT on the care-pip
// cadence: a zone's name reads like a heading, not a thing you can press, and most of the ladder
// is "??????" early on, so the bar alone doesn't say that B enters it. The steady cursor is
// still the non-colour channel; the pulse only draws the eye to it.
Rgb565 explNameInk(RowFocus focus, int beat);

// The 20x20 glyph column, for a zone the player can actually see. A zone whose
// ICON_SECTOR_<AREA_ID> hasn't been drawn yet gets an empty frame rather than nothing,
// so the frame means exactly one thing (art pending), and the text beside it sits at
// the same x either way. A LOCKED row draws no glyph at all: it has nothing to show
// yet, and a column of identical frames would drown the one zone that does.
void drawExplIconSlot(Framebuffer& fb, const SpriteData* icon, int rowY, int pitch);

// An area's sector glyph, by the ICON_SECTOR_<AREA_ID> convention (the same
// name-IS-the-lookup rule as itemIcon, item_rows.cpp): the id is already on the
// AreaDef row, so nothing here maps an area to a picture.
const SpriteData* explSectorIcon(const ContentRegistry& reg, int areaIdx);

} // namespace mal
