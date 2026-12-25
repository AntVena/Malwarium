#include "core/ui/expl_picker.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <iterator>

#include "core/content/content_tournament.h"
#include "core/content/registry.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/expl_layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"

namespace mal {

const char* explCatName(ExplCat c) {
    switch (c) {
        case ExplCat::Story:    return "STORY";
        case ExplCat::Endless:  return "ENDLESS";
        case ExplCat::Arena:    return kTourneyName;
        case ExplCat::Chapters: return "CHAPTERS";
        case ExplCat::None:     break;
    }
    return "";
}

const char* explCatBlurb(ExplCat c) {
    // What the category IS, in one line under its name: the answer to "why would I go
    // in here" for a player who has never pressed it. Static, unlike the detail line
    // beside it, because what an activity is does not change with how far into it you
    // are.
    switch (c) {
        case ExplCat::Story:    return "THE AREA LADDER";
        case ExplCat::Endless:  return "NO END - JUST DEPTH";
        case ExplCat::Arena:    return "ONE EIGHT-SLOT BRACKET";
        case ExplCat::Chapters: return "THE JOURNEY SO FAR";
        case ExplCat::None:     break;
    }
    return "";
}

bool explCatOpen(ExplCat c, const ExplPickerView& v) {
    switch (c) {
        // Area 0 is always open, so the ladder always is. The one category that can
        // never be a "??????": a device with nothing unlocked still has somewhere to go.
        case ExplCat::Story: return true;
        // Open the moment ANY endless zone is: a category locked until all were would hide
        // the first behind the last one's gate.
        case ExplCat::Endless:
            for (const EndlessZoneDef* z : kEndlessZones)
                if (ladderZoneOpen(*z, v.areaCleared)) return true;
            return false;
        // Opened by REACHING its water rather than by clearing it: arriving in the area the
        // arena is held in is the invitation.
        case ExplCat::Arena: return ladderAreaOpen(kTourneyAreaIndex, v.areaCleared);
        // An archive with nothing in it is not a place to go. It opens itself the first
        // time the walk writes a chapter, which is the first encounter of the first area.
        case ExplCat::Chapters: return v.storyChapters > 0;
        case ExplCat::None: break;
    }
    return false;
}

namespace {

// The glyph a category row carries. STORY and CHAPTERS have glyphs of their own, so
// the category reads the same wherever the operator is on the ladder; the story list
// one level down is where each area shows its own. ENDLESS borrows its first zone's,
// ARENA its water's.
const SpriteData* catIcon(const ContentRegistry& reg, ExplCat c) {
    switch (c) {
        case ExplCat::Story:    return reg.sprite("ICON_EXPL_STORY");
        case ExplCat::Chapters: return reg.sprite("ICON_EXPL_CHAPTERS");
        case ExplCat::Endless:  return reg.sprite(kEndlessZones[0]->icon);
        case ExplCat::Arena:    return explSectorIcon(reg, kTourneyAreaIndex);
        default:                return nullptr;
    }
}

// The category row's second line: where the operator is up to in THIS activity. The
// counterpart to explCatBlurb: that says what the thing is, this says how far in they
// are, and a locked category gets neither.
void catDetail(char* out, size_t n, ExplCat c, const ExplPickerView& v) {
    out[0] = '\0';
    switch (c) {
        case ExplCat::Story: {
            int done = 0;
            for (int a = 0; a < kAreaCount; ++a)
                if (v.areaCleared && v.areaCleared[a]) ++done;
            std::snprintf(out, n, "%d/%d AREAS CLEARED", done, kAreaCount);
            break;
        }
        case ExplCat::Endless: {
            const int best = *std::max_element(std::begin(v.bestDepth), std::end(v.bestDepth));
            if (best > 0) std::snprintf(out, n, "BEST DEPTH %d", best);
            else std::snprintf(out, n, "NO RUN YET");
            break;
        }
        case ExplCat::Arena:
            if (v.tourneyRunning)
                std::snprintf(out, n, "ROUND %d - %d LEFT", v.tourneyRound + 1,
                              v.tourneyAlive);
            else std::snprintf(out, n, "NO RUN IN PLAY");
            break;
        case ExplCat::Chapters:
            std::snprintf(out, n, "%d UNLOCKED", v.storyChapters);
            break;
        case ExplCat::None: break;
    }
}

// One activity. An OPEN row has lines under its name and hangs them off the top; a LOCKED one
// has nothing to say and centres, so the picker never reads as a list of top-aligned names with
// holes under them.
void drawLockedRow(Framebuffer& fb, int y, int pitch) {
    const int titleY = y + (pitch - kFontH) / 2;
    drawText(fb, kExplTextX, titleY, "??????", palColor(Pal::INK_DIM));
    drawTextRight(fb, titleY, "LOCKED", palColor(Pal::INK_DIM));
}

// Dim lines under the name: what it is, then how far in. The FOCUSED row gets both; an
// unfocused one gets the progress line only, since that is the half that differs row to row and
// the half a player scanning the picker is comparing.
void drawOpenRow(Framebuffer& fb, const ContentRegistry& reg, const ExplPickerView& v, ExplCat c,
                 int y, int pitch) {
    const RowFocus focus = rowFocus(explCatRow(c), v.cursor);
    const int textW = kActiveW - kMargin - kExplTextX;
    drawExplIconSlot(fb, catIcon(reg, c), y, pitch);
    drawTextMarquee(fb, {kExplTextX, y + 5, textW}, {explCatName(c), explNameInk(focus, v.beat)},
                    v.beat, scrollWhen(focus));
    int dy = y + 18;
    if (focus == RowFocus::Focused) {
        drawTextMarquee(fb, {kExplTextX, dy, textW}, {explCatBlurb(c), palColor(Pal::INK_DIM)},
                        v.beat, Overflow::Scroll);
        dy += kFontH + 2;
    }
    char detail[40];
    catDetail(detail, sizeof(detail), c, v);
    drawText(fb, kExplTextX, dy, detail, palColor(Pal::INK_DIM));
}

}  // namespace

// Four fixed rows at the two-line pitch the zone list uses. Nothing scrolls: the list is four
// rows by construction, so every activity is one press from here.
void drawExplPicker(Framebuffer& fb, const ContentRegistry& reg, const ExplPickerView& v) {
    drawHeaderBand(fb, "EXPL");
    constexpr int kPitch = (kExplListBottom - kExplListTop) / kExplCatRows;
    static_assert(18 + 2 * (kFontH + 2) <= kPitch, "a focused row holds its two dim lines");
    for (int row = 0; row < kExplCatRows; ++row) {
        const ExplCat c = explCatAt(row);
        const int y = kExplListTop + row * kPitch;
        if (row == v.cursor) drawExplRowFocus(fb, y, kPitch);
        if (explCatOpen(c, v)) drawOpenRow(fb, reg, v, c, y, kPitch);
        else drawLockedRow(fb, y, kPitch);
    }
    drawHintBand(fb, "A NEXT  B OPEN  C BACK");
}

}  // namespace mal
