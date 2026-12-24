#include "core/ui/expl_screen.h"

#include <algorithm>
#include <cstdio>
#include <cstddef>
#include <iterator>

#include "core/content/content_tournament.h"
#include "core/content/registry.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/widgets.h"

namespace mal {

// explSectorTier/explSectorName/sectorTitle/explSubAreaName all return an EMPTY
// default ("" / tier 1) for an out-of-range index: distinct from the shop
// accessors above, which intentionally fall back to area 0's storefront. So these
// bounds-check explicitly rather than relying on mal::area()'s clamp.
int explSectorTier(int idx) {
    return (idx >= 0 && idx < kExplSectors) ? areaTier(idx) : 1;
}
const char* explSectorName(int idx) {
    return (idx >= 0 && idx < kExplSectors) ? area(idx).name : "";
}
const char* explSectorBadge(int idx) {
    if (idx < 0 || idx >= kExplSectors) return "";
    const AreaDef& a = area(idx);
    return a.badge ? a.badge : a.name;   // no short name authored: the display name, whole
}
const char* sectorTitle(int idx) {
    return (idx >= 0 && idx < kExplSectors) ? area(idx).title : "";
}
const char* explSubAreaName(int sector, int idx) {
    if (sector < 0 || sector >= kExplSectors) return "";
    if (idx < 0 || idx >= kExplSubAreas) return "";
    return area(sector).subAreas[idx];
}

namespace {
// Row-major flag lookup into a [kExplSectors * kExplSubAreas] block (may be null).
bool subFlag(const bool* block, int area, int sub) {
    return block && area >= 0 && area < kExplSectors && sub >= 0 &&
           sub < kExplSubAreas && block[area * kExplSubAreas + sub];
}
// Count of cleared sub-areas in an area (drives the "n/5" progress tag).
int clearedSubCount(const bool* subCleared, int area) {
    int n = 0;
    for (int s = 0; s < kExplSubAreas; ++s) if (subFlag(subCleared, area, s)) ++n;
    return n;
}
} // namespace

ExplRowState explRowState(int row, const ExplProgress& at) {
    const auto [areaCleared, subCleared, subBossUnlocked, exploringSector, exploringSub] = at;
    if (const int zone = explRowZone(row); zone >= 0) {
        if (!ladderZoneOpen(*kEndlessZones[zone], areaCleared)) return ExplRowState::EndlessLocked;
        return exploringSector == kAreaCount + zone ? ExplRowState::EndlessRunning
                                                    : ExplRowState::EndlessOpen;
    }
    const int area = explRowArea(row);
    const int sub = explRowSub(row);
    const bool areaOpen = ladderAreaOpen(area, areaCleared);
    if (sub < 0) {                                        // AREA header row
        if (!areaOpen) return ExplRowState::AreaLocked;
        if (areaCleared && areaCleared[area]) return ExplRowState::AreaCleared;
        if (clearedSubCount(subCleared, area) >= kExplSubAreas)
            return ExplRowState::AreaBossReady;           // all 5 cleared → area boss
        return ExplRowState::AreaProgress;
    }
    // SUB-AREA row. A sub-area is LOCKED only when its AREA is locked; every sub-area
    // of an OPEN area is reachable (you explore them in any order, one at a time).
    if (!areaOpen) return ExplRowState::SubLocked;
    // A CLEARED sub-area stays re-farmable: its boss is done, so it never
    // shows FIGHT BOSS again (cleared wins over boss-unlocked), but the row is still
    // selectable to re-arm. While it's the armed sub it reads EXPLORING (so "which one
    // am I farming" shows); otherwise CLEARED.
    if (subFlag(subCleared, area, sub)) {
        if (area == exploringSector && sub == exploringSub)
            return ExplRowState::SubExploring;
        return ExplRowState::SubCleared;
    }
    // Boss-ready takes priority over exploring so the FIGHT BOSS action stays reachable
    // even on the armed sub-area (the idle badge separately shows "exploring · BOSS
    // READY"). So SubExploring only shows before the streak unlocks the boss.
    if (subFlag(subBossUnlocked, area, sub)) return ExplRowState::SubBossReady;
    if (area == exploringSector && sub == exploringSub)
        return ExplRowState::SubExploring;
    return ExplRowState::SubOpen;
}

bool explRowSelectable(ExplRowState s) {
    switch (s) {
        case ExplRowState::AreaBossReady:                 // area-boss trigger
        case ExplRowState::AreaCleared:                   // re-run the gauntlet
        case ExplRowState::SubOpen:                       // arm explore
        case ExplRowState::SubExploring:                  // re-arm the running sub
        case ExplRowState::SubBossReady:                  // fight the sub-area boss
        case ExplRowState::SubCleared:                    // re-arm to FARM
        case ExplRowState::EndlessOpen:                   // arm the zone
        case ExplRowState::EndlessRunning:                // re-arm the running one
            return true;
        default:
            return false;                                 // headers / locked
    }
}

namespace {
// The right-anchored tag + its emphasis colour for a row state (the WORD carries the
// meaning; colour is only emphasis, so a grayscale screenshot stays readable).
struct RowTag { const char* text; Rgb565 col; };
// `learn` is the row's "?n" count: 0 when this zone has nothing left to teach THIS pet.
// A BEATEN zone is only DONE when that holds. Putting the boss down is BEAT, which
// claims the fight and nothing else; DONE is reserved for the row that owes the pet
// nothing at all, which is the only reading under which the word is true and the only
// one that makes it worth chasing. The tag therefore moves with the PET rather than with
// the save, on purpose: a fresh hatch walks back into a ladder of BEAT rows, and that is
// the honest answer to where to take it.
//
// BEAT is dim and DONE is CALM for the same reason: on a beaten row the bright thing
// should be the "?n" still standing beside it, not the fight that is already over.
RowTag rowTag(ExplRowState s, int learn) {
    switch (s) {
        case ExplRowState::AreaLocked:   return {"LOCKED",  palColor(Pal::INK_DIM)};
        case ExplRowState::AreaCleared:  return learn ? RowTag{"BEAT", palColor(Pal::INK_DIM)}
                                                     : RowTag{"DONE", palColor(Pal::CALM)};
        case ExplRowState::AreaBossReady:return {"> BOSS",  palColor(Pal::ACCENT)};
        case ExplRowState::AreaProgress: return {"",        palColor(Pal::INK_DIM)};
        case ExplRowState::SubLocked:    return {"LOCKED",  palColor(Pal::INK_DIM)};
        case ExplRowState::SubExploring: return {"EXPLORING", palColor(Pal::ACCENT)};
        case ExplRowState::SubBossReady: return {"> BOSS",  palColor(Pal::ACCENT)};
        case ExplRowState::SubCleared:   return learn ? RowTag{"BEAT", palColor(Pal::INK_DIM)}
                                                     : RowTag{"DONE", palColor(Pal::CALM)};
        case ExplRowState::SubOpen:      return {"OPEN",    palColor(Pal::CALM)};
        case ExplRowState::EndlessLocked:return {"LOCKED",  palColor(Pal::INK_DIM)};
        case ExplRowState::EndlessOpen:                    // the zone words its own
        case ExplRowState::EndlessRunning:return {"",       palColor(Pal::ACCENT)};
    }
    return {"", palColor(Pal::INK_DIM)};
}

// List geometry. A row is two lines. A TITLE (name + right-anchored state tag) over a
// dim DETAIL line (depth, progress, the boss waiting at the end). With a 20x20 glyph
// column to its left. The title's x and the tag's right margin are the budget every
// area/sub-area/boss name is held to (test_expl_names_fit_their_rows).
constexpr int kListTop = 26;
constexpr int kListBottom = kActiveH - 16;           // the hint band
constexpr int kIconX = kMargin;
constexpr int kTextX = kIconX + kRowIcon + 2;
constexpr int kRowMax = 30;                          // two lines + breathing room
constexpr int kRowMin = 14;                          // one line, the packed floor
// The longest a level gets: every endless zone, every area, or one area's own block.
constexpr int kLevelRowsMax = std::max({kExplLeadRows, kExplSectors, kExplRowsPerArea});

// The 20x20 glyph column, for a zone the player can actually see. A zone whose
// ICON_SECTOR_<AREA_ID> hasn't been drawn yet gets an empty frame rather than nothing,
// so the frame means exactly one thing (art pending), and the text beside it sits at
// the same x either way. A LOCKED row draws no glyph at all: it has nothing to show
// yet, and a column of identical frames would drown the one zone that does.
void drawIconSlot(Framebuffer& fb, const SpriteData* icon, int x, int y, Rgb565 tint) {
    if (icon) { drawSpriteTinted(fb, *icon, 0, x, y, tint); return; }
    fb.fillRect(x, y, kRowIcon, kRowIcon, palColor(Pal::TRACK));
    fb.fillRect(x + 1, y + 1, kRowIcon - 2, kRowIcon - 2, palColor(Pal::PAPER));
}

// Row-major lookup into one of the view's move-to-learn blocks (any may be null).
int learnAt(const int* block, int i) { return block ? block[i] : 0; }

// The "?n" LEAD's number for `row`: how many moves the pet could still learn in the zone
// that row stands for, 0 for a row with nothing to promise.
//
// A LOCKED row answers 0 whatever its zone holds: it is drawn as "??????", and a count
// beside that would be spoiling a zone the player cannot reach.
int rowMovesToLearn(int row, ExplRowState st, const ExplListView& v) {
    switch (st) {
        case ExplRowState::AreaLocked:
        case ExplRowState::SubLocked:
        case ExplRowState::EndlessLocked:
            return 0;
        default:
            break;
    }
    if (const int zone = explRowZone(row); zone >= 0) return v.endlessMovesToLearn[zone];
    const int areaIdx = explRowArea(row);
    if (areaIdx < 0 || areaIdx >= kExplSectors) return 0;
    const int sub = explRowSub(row);
    // A header row is TWO different things by level: the zone itself at the top (what
    // the whole area still owes this pet) and the AREA GAUNTLET inside it (what those
    // five boss rounds pay). Reading one block for both would have the gauntlet row
    // advertising drops that are out on the walk.
    if (sub < 0)
        return v.navArea < 0 ? learnAt(v.areaMovesToLearn, areaIdx)
                             : learnAt(v.gauntletMovesToLearn, areaIdx);
    if (sub >= kExplSubAreas) return 0;
    return learnAt(v.subMovesToLearn, areaIdx * kExplSubAreas + sub);
}

// An area's sector glyph, by the ICON_SECTOR_<AREA_ID> convention (the same
// name-IS-the-lookup rule as itemIcon, items_screen.cpp): the id is already on the
// AreaDef row, so nothing here maps an area to a picture.
const SpriteData* sectorIcon(const ContentRegistry& reg, int areaIdx) {
    if (areaIdx < 0 || areaIdx >= kExplSectors) return nullptr;
    return reg.derivedSprite("ICON_SECTOR_", area(areaIdx).id);
}
} // namespace

// The gate-facing half of the row tag: its words, without the emphasis. One body with
// the drawn tag, so a state can never say one thing on the panel and another in a test.
const char* explRowTagWord(ExplRowState s, int movesToLearn) {
    return rowTag(s, movesToLearn).text;
}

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

namespace {
// One zone row's state, read off the list's own flag blocks: the category picker, the
// zone rows and the footer hint all ask it here.
ExplRowState rowState(int row, const ExplListView& v) {
    return explRowState(row, v.progress);
}
}  // namespace

bool explCatOpen(ExplCat c, const ExplListView& v) {
    switch (c) {
        // Area 0 is always open, so the ladder always is. The one category that can
        // never be a "??????": a device with nothing unlocked still has somewhere to go.
        case ExplCat::Story: return true;
        // Open the moment ANY endless zone is: a category locked until all were would hide
        // the first behind the last one's gate.
        case ExplCat::Endless:
            for (const EndlessZoneDef* z : kEndlessZones)
                if (ladderZoneOpen(*z, v.progress.areaCleared)) return true;
            return false;
        // Opened by REACHING its water rather than by clearing it: arriving in the area the
        // arena is held in is the invitation.
        case ExplCat::Arena: return ladderAreaOpen(kTourneyAreaIndex, v.progress.areaCleared);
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
// one level down is where each area shows its own. ENDLESS borrows its
// first zone's, ARENA its
// water's.
const SpriteData* catIcon(const ContentRegistry& reg, ExplCat c) {
    switch (c) {
        case ExplCat::Story:    return reg.sprite("ICON_EXPL_STORY");
        case ExplCat::Chapters: return reg.sprite("ICON_EXPL_CHAPTERS");
        case ExplCat::Endless:  return reg.sprite(kEndlessZones[0]->icon);
        case ExplCat::Arena:    return sectorIcon(reg, kTourneyAreaIndex);
        default:                return nullptr;
    }
}

// The category row's second line: where the operator is up to in THIS activity. The
// counterpart to explCatBlurb: that says what the thing is, this says how far in they
// are, and a locked category gets neither.
void catDetail(char* out, size_t n, ExplCat c, const ExplListView& v) {
    out[0] = '\0';
    switch (c) {
        case ExplCat::Story: {
            int done = 0;
            for (int a = 0; a < kExplSectors; ++a)
                if (v.progress.areaCleared && v.progress.areaCleared[a]) ++done;
            std::snprintf(out, n, "%d/%d AREAS CLEARED", done, kExplSectors);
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

// The ACTIVITY PICKER: EXPL's own top level. Four fixed rows at the two-line pitch the
// zone list uses, so a category reads like the zones behind it rather than like a
// different screen. Nothing scrolls: the list is four rows by construction, so every
// activity is one press from here.
void drawExplCategories(Framebuffer& fb, const ContentRegistry& reg,
                        const ExplListView& v) {
    drawHeaderBand(fb, "EXPL");
    const int pitch = (kListBottom - kListTop) / kExplCatRows;
    for (int row = 0; row < kExplCatRows; ++row) {
        const ExplCat c = explCatAt(row);
        const bool open = explCatOpen(c, v);
        const bool focused = (row == v.cursor);
        const int y = kListTop + row * pitch;
        // An OPEN row has lines under its name and hangs them off the top; a LOCKED one
        // has nothing to say and centres, so the picker never reads as a list of
        // top-aligned names with holes under them.
        const int titleY = open ? y + 5 : y + (pitch - kFontH) / 2;
        if (focused) {
            fb.fillRect(2, y, kActiveW - 4, pitch - 2, palColor(Pal::TRACK));
            drawRowCursor(fb, 3, y + (pitch - 7) / 2, palColor(Pal::ACCENT));
        }
        if (open)
            drawIconSlot(fb, catIcon(reg, c), kIconX, y + (pitch - kRowIcon) / 2,
                         palColor(Pal::INK));
        // A focused category title pulses INK <-> ACCENT on the care-pip cadence, the
        // same way a focused ZONE title does: both are headings you can press, and the
        // steady cursor caret is still the non-colour channel.
        const Rgb565 ink = !open ? palColor(Pal::INK_DIM)
                         : (focused && ((v.beat / 2) & 1) == 0) ? palColor(Pal::ACCENT)
                                                                : palColor(Pal::INK);
        const char* tagText = open ? "" : "LOCKED";
        const int tagW = tagText[0] ? textWidth(tagText) + kMargin : 0;
        drawTextMarquee(fb, {kTextX, titleY, kActiveW - kMargin - tagW - kTextX},
                        {open ? explCatName(c) : "??????", ink}, v.beat, scrollWhen(focused));
        if (tagText[0])
            drawTextRight(fb, titleY, tagText, palColor(Pal::INK_DIM));
        if (!open) continue;
        // Two dim lines under the name where the pitch allows: what it is, then how far
        // in. The FOCUSED row gets both; an unfocused one gets the progress line only,
        // since that is the half that differs row to row and the half a player scanning
        // the picker is comparing.
        char detail[40];
        catDetail(detail, sizeof(detail), c, v);
        int dy = y + 18;
        if (focused && dy + 2 * (kFontH + 2) <= y + pitch) {
            drawTextMarquee(fb, {kTextX, dy, kActiveW - kMargin - kTextX},
                            {explCatBlurb(c), palColor(Pal::INK_DIM)}, v.beat, Overflow::Scroll);
            dy += kFontH + 2;
        }
        if (detail[0] && dy + kFontH <= y + pitch)
            drawText(fb, kTextX, dy, detail, palColor(Pal::INK_DIM));
    }
    drawHintBand(fb, "A NEXT  B OPEN  C BACK");
}

// Breadcrumb header: the nav level, spelled out on the band's title. ONE crumb, always:
// the open category, or, once inside an area, that area's NAME (which is why the row
// beneath it is the area's boss and not its name again). The font has no '>', so the row
// cursor's triangle is the separator.
void drawExplCrumb(Framebuffer& fb, const ExplListView& v) {
    drawHeaderBand(fb, "EXPL");
    const char* crumb = v.navArea >= 0 ? explSectorName(v.navArea) : explCatName(v.cat);
    drawRowCursor(fb, kMargin + textWidth("EXPL") + 6, kTitleY, palColor(Pal::INK_DIM));
    drawText(fb, kMargin + textWidth("EXPL") + 16, kTitleY, crumb, palColor(Pal::ACCENT));
}

// The rows of the open level and the slice of them on screen.
struct ExplWindow {
    int rowOf[kLevelRowsMax];   // ladder row for each of the level's slots
    int rows = 0;
    int top = 0;                // first slot drawn
    int visible = 0;            // slots drawn
    int pitch = kRowMax;
    bool twoLine = true;        // the pitch leaves room for the detail line
};

// THE LEVEL IS THE LIST (explRowInLevel): ENDLESS draws its zones, STORY one row per
// AREA, and drilling into an area swaps the whole screen for that area's own block. So
// the drawn list is a handful of rows instead of the full ladder, and the pitch can
// afford the second line each row carries.
ExplWindow explWindow(const ExplListView& v) {
    ExplWindow w;
    int cursorSlot = 0;
    for (int r = 0, total = explRowCount(); r < total && w.rows < kLevelRowsMax; ++r) {
        if (!explRowInLevel(r, v.cat, v.navArea)) continue;
        if (r == v.cursor) cursorSlot = w.rows;
        w.rowOf[w.rows++] = r;
    }
    // ADAPTIVE pitch (the same idiom as drawShop's window): the level's rows share the
    // band, capped at the two-line height and floored at one line. Adding areas shrinks
    // the top level's rows before it ever has to scroll, so the ladder can roughly double
    // before a player has to move a viewport to see all of it.
    const int band = kListBottom - kListTop;
    w.pitch = std::max(kRowMin, std::min(kRowMax, w.rows > 0 ? band / w.rows : kRowMax));
    w.visible = std::max(1, std::min(w.rows, band / w.pitch));
    w.twoLine = w.pitch >= 26;
    // The window keeps a row of LOOKAHEAD on each side of the cursor where there is one:
    // a cursor pinned to the last visible line hides whatever it is about to step onto,
    // which is the whole reason to scroll rather than page.
    if (w.rows > w.visible) {
        w.top = cursorSlot - w.visible + 2;
        if (cursorSlot - 1 < w.top) w.top = cursorSlot - 1;
        w.top = std::max(0, std::min(w.top, w.rows - w.visible));
    }
    return w;
}

// One zone row being drawn: which row, where, and what it says. A row kind's filler
// draws its own glyph column (and anything else it owns) and writes the words; the
// shared title line is drawn after, by drawZoneRowText.
struct ZoneRow {
    const ContentRegistry& reg;
    const ExplListView& v;
    int row;
    int areaIdx;
    int sub;
    ExplRowState st;
    int y;
    int pitch;
    bool twoLine;
    int detailY;
    bool focused;
    Rgb565 zoneInk;             // a focused zone title's pulse
    int learn;                  // the "?n" lead: moves this zone can still teach the pet
    // Written by the filler.
    const char* title = "";
    Rgb565 titleInk;
    char detail[40] = {};
    RowTag tag;
};

// An ENDLESS zone, in its own words (EndlessWords). No divider between two of them: they
// close the category together, so they read as one list. The detail line is the pet's own
// record, the only progress an endless zone has.
void fillEndlessRow(Framebuffer& fb, ZoneRow& r, const EndlessZoneDef& z, int best) {
    const bool locked = (r.st == ExplRowState::EndlessLocked);
    if (!locked)
        drawIconSlot(fb, r.reg.sprite(z.icon), kIconX, r.y + (r.pitch - kRowIcon) / 2,
                     palColor(Pal::INK));
    r.title = locked ? "??????" : z.name;
    r.titleInk = locked ? palColor(Pal::INK_DIM) : r.zoneInk;
    if (locked) return;
    r.tag.text = r.st == ExplRowState::EndlessRunning ? z.words.running : z.words.enter;
    if (best > 0) std::snprintf(r.detail, sizeof(r.detail), z.words.best, best);
    else std::snprintf(r.detail, sizeof(r.detail), "%s", z.words.noRun);
}

// TOP level: the area itself, as a zone to pick. Its tier is the ladder depth (areaTier)
// (how hard, before you commit) over its clear count.
void fillAreaRow(Framebuffer& fb, ZoneRow& r) {
    const bool locked = (r.st == ExplRowState::AreaLocked);
    if (!locked)
        drawIconSlot(fb, sectorIcon(r.reg, r.areaIdx), kIconX, r.y + (r.pitch - kRowIcon) / 2,
                     palColor(Pal::INK));
    r.title = locked ? "??????" : explSectorName(r.areaIdx);
    r.titleInk = locked ? palColor(Pal::INK_DIM) : r.zoneInk;
    if (locked || !r.twoLine) return;
    // Drawn here, beside the pips, so the detail line is left empty for drawZoneRowText.
    drawDifficultyPips(fb, kTextX, r.detailY, explSectorTier(r.areaIdx), kExplSectors);
    char cleared[40];
    std::snprintf(cleared, sizeof(cleared), "%d/%d CLEARED",
                  clearedSubCount(r.v.progress.subCleared, r.areaIdx), kExplSubAreas);
    drawText(fb, kTextX + kExplSectors * 8 + 8, r.detailY, cleared, palColor(Pal::INK_DIM));
}

// INSIDE an area: the header row IS the area gauntlet. The breadcrumb already names the
// area, so this row spends its title on the BOSS: named only once it's reachable, so the
// marquee fight stays a reveal rather than a spoiler on a row you can't press yet.
void fillGauntletRow(Framebuffer& fb, ZoneRow& r) {
    drawIconSlot(fb, sectorIcon(r.reg, r.areaIdx), kIconX, r.y + (r.pitch - kRowIcon) / 2,
                 palColor(Pal::INK));
    const bool named = (r.st == ExplRowState::AreaBossReady || r.st == ExplRowState::AreaCleared);
    r.title = named ? area(r.areaIdx).areaBossName : "AREA GAUNTLET";
    r.titleInk = named ? r.zoneInk : palColor(Pal::INK_DIM);
    fb.fillRect(8, r.y + r.pitch - 1, kActiveW - 16, 1, palColor(Pal::TRACK));
    if (r.st == ExplRowState::AreaCleared) {
        // A cleared gauntlet stays RE-RUNNABLE, the same way a cleared sub-area stays
        // re-farmable, so inside the area this row is an action, not a verdict, and its
        // tag has to say so. At the TOP level the identical state means "this zone is
        // done" and keeps rowTag's BEAT or DONE.
        r.tag = {"> RERUN", palColor(Pal::ACCENT)};
        std::snprintf(r.detail, sizeof(r.detail), "TITLE: %s", sectorTitle(r.areaIdx));
    } else if (r.st == ExplRowState::AreaBossReady) {
        std::snprintf(r.detail, sizeof(r.detail), "ALL %d BOSSES, NO HEAL", kExplSubAreas);
    } else {
        std::snprintf(r.detail, sizeof(r.detail), "%d/%d SUB-AREAS CLEARED",
                      clearedSubCount(r.v.progress.subCleared, r.areaIdx), kExplSubAreas);
    }
}

// SUB-AREA: the number takes the glyph column, and the detail line answers "what do I
// get / how far off is it" for whichever state the row is in.
void fillSubAreaRow(Framebuffer& fb, ZoneRow& r) {
    const bool locked = (r.st == ExplRowState::SubLocked);
    char num[4];
    std::snprintf(num, sizeof(num), "%d", r.sub + 1);
    drawText(fb, kIconX + (kRowIcon - textWidth(num)) / 2, r.y + (r.pitch - kFontH) / 2, num,
             palColor(Pal::INK_DIM));
    r.title = locked ? "??????" : explSubAreaName(r.areaIdx, r.sub);
    r.titleInk = locked ? palColor(Pal::INK_DIM) : palColor(Pal::INK);
    switch (r.st) {
        case ExplRowState::SubBossReady:
            std::snprintf(r.detail, sizeof(r.detail), "BOSS: %s",
                          area(r.areaIdx).subBosses[r.sub].name);
            break;
        case ExplRowState::SubExploring:
            std::snprintf(r.detail, sizeof(r.detail), "WINS %d/%d", r.v.streakWins,
                          r.v.winsToBoss);
            break;
        case ExplRowState::SubCleared:
            std::snprintf(r.detail, sizeof(r.detail), "RE-ARM TO FARM");
            break;
        case ExplRowState::SubOpen:
            std::snprintf(r.detail, sizeof(r.detail), "BOSS AT %d WINS", r.v.winsToBoss);
            break;
        default: break;                      // locked: the tag says it all
    }
}

// The title line every row kind shares, and the detail line under it.
//
// The "?n" LEAD sits between the name and the state tag: how many moves this zone can
// still teach THIS pet. N things down there it has not seen. The QUESTION MARK is the
// list's own word for that, since "??????" is what it draws a zone the player has not
// reached as; a plus would read as a modifier, which is what a signed number means
// everywhere else on the device. CALM is only emphasis: it says the unknown is a prize
// rather than a lock, the way the combat KIT page's prize gutter does (RivalPrizes,
// core/ui/combat_screen.h). The number is the non-colour channel: a zone with nothing
// left draws no lead at all, which is the state a player is scanning for.
//
// Title and detail are both held to the room their row actually leaves: the tag's and the
// lead's widths both vary by state, so the budget is computed here rather than assumed.
// The focused row scrolls what doesn't fit; the rest clip (widgets.h).
void drawZoneRowText(Framebuffer& fb, const ZoneRow& r) {
    const int titleY = r.twoLine ? r.y + 5 : r.y + (r.pitch - kFontH) / 2;
    char lead[8];
    lead[0] = '\0';
    if (r.learn) std::snprintf(lead, sizeof(lead), "?%d", r.learn);
    const int tagW = r.tag.text[0] ? textWidth(r.tag.text) + kMargin : 0;
    const int leadW = lead[0] ? textWidth(lead) + kMargin : 0;
    drawTextMarquee(fb, {kTextX, titleY, kActiveW - kMargin - tagW - leadW - kTextX},
                    {r.title, r.titleInk}, r.v.beat, scrollWhen(r.focused));
    if (lead[0])
        drawText(fb, kActiveW - kMargin - tagW - textWidth(lead), titleY, lead,
                 palColor(Pal::CALM));
    if (r.tag.text[0])
        drawTextRight(fb, titleY, r.tag.text, r.tag.col);
    if (r.twoLine && r.detail[0])
        drawTextMarquee(fb, {kTextX, r.detailY, kActiveW - kMargin - kTextX},
                        {r.detail, palColor(Pal::INK_DIM)}, r.v.beat, scrollWhen(r.focused));
}

void drawZoneRow(Framebuffer& fb, const ContentRegistry& reg, const ExplListView& v,
                 const ExplWindow& w, int slot) {
    const int row = w.rowOf[slot];
    const ExplRowState st = rowState(row, v);
    const bool focused = (row == v.cursor);
    const int y = kListTop + (slot - w.top) * w.pitch;
    if (focused) {
        fb.fillRect(2, y, kActiveW - 4, w.pitch - 2, palColor(Pal::TRACK));
        drawRowCursor(fb, 3, y + (w.pitch - 7) / 2, palColor(Pal::ACCENT));
    }
    // A focused ZONE title (an area, the area-boss row, the DeepWeb row) pulses
    // INK <-> ACCENT at the ~1Hz care-pip cadence. A zone title reads like a heading, not
    // a thing you can press: most of the ladder is "??????" early on, so the band alone
    // doesn't say "this one is armed and B enters it". The steady cursor caret is still
    // the non-colour channel; the pulse only draws the eye to it.
    const Rgb565 zoneInk =
        (focused && ((v.beat / 2) & 1) == 0) ? palColor(Pal::ACCENT) : palColor(Pal::INK);
    // What this zone can still teach comes FIRST: it decides the lead and whether a beaten
    // row has earned the word DONE, so the tag cannot be settled without it.
    const int learn = rowMovesToLearn(row, st, v);
    ZoneRow r{reg, v, row, explRowArea(row), explRowSub(row), st, y, w.pitch, w.twoLine,
              y + 18, focused, zoneInk, learn};
    r.titleInk = palColor(Pal::INK);
    r.tag = rowTag(st, learn);
    if (const int zone = explRowZone(row); zone >= 0) {
        fillEndlessRow(fb, r, *kEndlessZones[zone], v.bestDepth[zone]);
    } else if (r.sub < 0 && v.navArea < 0) {
        fillAreaRow(fb, r);
    } else if (r.sub < 0) {
        fillGauntletRow(fb, r);
    } else {
        fillSubAreaRow(fb, r);
    }
    drawZoneRowText(fb, r);
}

// The footer names what B does HERE. A category's own level: A cycles the zones; B
// DIVEs/CRAWLs an endless row or ENTERs an area's sub-areas, and C pops back to the
// activity picker. INSIDE an area: B acts on the focused sub/boss and C pops back out to
// the area list.
const char* explListHint(const ExplListView& v) {
    const ExplRowState focus =
        (v.cursor >= 0 && v.cursor < explRowCount())
            ? rowState(v.cursor, v)
            : ExplRowState::AreaProgress;
    if (v.navArea < 0) {
        if (focus == ExplRowState::EndlessOpen || focus == ExplRowState::EndlessRunning)
            return kEndlessZones[explRowZone(v.cursor)]->words.hint;
        return "A ZONE  B OPEN  C BACK";
    }
    switch (focus) {
        case ExplRowState::SubBossReady:
        case ExplRowState::AreaBossReady: return "A NEXT  B FIGHT  C BACK";
        case ExplRowState::AreaCleared:   return "A NEXT  B RERUN  C BACK";
        case ExplRowState::SubCleared:    return "A NEXT  B FARM  C BACK";
        default:                          return "A NEXT  B EXPLORE  C BACK";
    }
}

}  // namespace

void drawExplList(Framebuffer& fb, const ContentRegistry& reg, const ExplListView& v) {
    // No category open -> EXPL's own top level is the ACTIVITY PICKER, and `v.cursor`
    // indexes its four rows rather than the ladder's row space.
    if (v.cat == ExplCat::None) { drawExplCategories(fb, reg, v); return; }
    drawExplCrumb(fb, v);
    const ExplWindow w = explWindow(v);
    for (int slot = w.top; slot < w.top + w.visible && slot < w.rows; ++slot)
        drawZoneRow(fb, reg, v, w, slot);
    // The non-colour "there's more" channel. Only a ladder long enough to outgrow even
    // the packed pitch ever draws it.
    drawScrollbar(fb, kListTop, w.visible * w.pitch, w.rows, w.top, w.visible);
    drawHintBand(fb, explListHint(v));
}

} // namespace mal
