#include "core/ui/expl_screen.h"

#include <algorithm>
#include <cstdio>

#include "core/is_index.h"
#include "core/content/registry.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/expl_layout.h"
#include "core/ui/expl_picker.h"   // explCatName: the breadcrumb
#include "core/ui/layout.h"
#include "core/ui/button_hints.h"
#include "core/ui/gauges.h"
#include "core/ui/widgets.h"

namespace mal {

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
        case ExplRowState::AreaCleared:
        case ExplRowState::SubCleared:   return learn ? RowTag{"BEAT", palColor(Pal::INK_DIM)}
                                                     : RowTag{"DONE", palColor(Pal::CALM)};
        case ExplRowState::AreaBossReady:return {"> BOSS",  palColor(Pal::ACCENT)};
        case ExplRowState::AreaProgress: return {"",        palColor(Pal::INK_DIM)};
        case ExplRowState::SubLocked:    return {"LOCKED",  palColor(Pal::INK_DIM)};
        case ExplRowState::SubExploring: return {"EXPLORING", palColor(Pal::ACCENT)};
        case ExplRowState::SubBossReady: return {"> BOSS",  palColor(Pal::ACCENT)};
        case ExplRowState::SubOpen:      return {"OPEN",    palColor(Pal::CALM)};
        case ExplRowState::EndlessLocked:return {"LOCKED",  palColor(Pal::INK_DIM)};
        case ExplRowState::EndlessOpen:                    // the zone words its own
        case ExplRowState::EndlessRunning:return {"",       palColor(Pal::ACCENT)};
    }
    return {"", palColor(Pal::INK_DIM)};
}

// The longest a level gets: every endless zone, every area, or one area's own block.
constexpr int kLevelRowsMax = std::max({kExplLeadRows, kExplSectors, kExplRowsPerArea});
// Every level shares the pitch its longest one leaves room for, so nothing scrolls.
constexpr int kRowPitch = std::min(30, (kExplListBottom - kExplListTop) / kLevelRowsMax);
static_assert(kRowPitch >= 26, "a row is two lines: a longer EXPL level needs a viewport "
                               "(listScrollTop and drawScrollbar)");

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
    if (!isIndex(areaIdx, kExplSectors)) return 0;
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

} // namespace

// The gate-facing half of the row tag: its words, without the emphasis. One body with
// the drawn tag, so a state can never say one thing on the panel and another in a test.
const char* explRowTagWord(ExplRowState s, int movesToLearn) {
    return rowTag(s, movesToLearn).text;
}

namespace {

// Breadcrumb header: the nav level, spelled out on the band's title. ONE crumb, always:
// the open category, or, once inside an area, that area's NAME (which is why the row
// beneath it is the area's boss and not its name again). The separator is a '>', since the row
// cursor's triangle means a selection.
void drawExplCrumb(Framebuffer& fb, const ExplListView& v) {
    drawHeaderBand(fb, "EXPL");
    const char* crumb = v.navArea >= 0 ? explSectorName(v.navArea) : explCatName(v.cat);
    drawText(fb, kMargin + textWidth("EXPL") + 5, kTitleY, ">", palColor(Pal::INK_DIM));
    drawText(fb, kMargin + textWidth("EXPL") + 16, kTitleY, crumb, palColor(Pal::ACCENT));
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
        drawExplIconSlot(fb, r.reg.sprite(z.icon), r.y, kRowPitch);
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
        drawExplIconSlot(fb, explSectorIcon(r.reg, r.areaIdx), r.y, kRowPitch);
    r.title = locked ? "??????" : explSectorName(r.areaIdx);
    r.titleInk = locked ? palColor(Pal::INK_DIM) : r.zoneInk;
    if (locked) return;
    // Drawn here, beside the pips, so the detail line is left empty for drawZoneRowText.
    drawDifficultyPips(fb, kExplTextX, r.detailY, explSectorTier(r.areaIdx), kExplSectors);
    char cleared[40];
    std::snprintf(cleared, sizeof(cleared), "%d/%d CLEARED",
                  explClearedSubs(r.v.progress.subCleared, r.areaIdx), kExplSubAreas);
    drawText(fb, kExplTextX + kExplSectors * 8 + 8, r.detailY, cleared, palColor(Pal::INK_DIM));
}

// INSIDE an area: the header row IS the area gauntlet. The breadcrumb already names the
// area, so this row spends its title on the BOSS: named only once it's reachable, so the
// marquee fight stays a reveal rather than a spoiler on a row you can't press yet.
void fillGauntletRow(Framebuffer& fb, ZoneRow& r) {
    drawExplIconSlot(fb, explSectorIcon(r.reg, r.areaIdx), r.y, kRowPitch);
    const bool named = (r.st == ExplRowState::AreaBossReady || r.st == ExplRowState::AreaCleared);
    r.title = named ? area(r.areaIdx).areaBossName : "AREA GAUNTLET";
    r.titleInk = named ? r.zoneInk : palColor(Pal::INK_DIM);
    fb.fillRect(8, r.y + kRowPitch - 1, kActiveW - 16, 1, palColor(Pal::TRACK));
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
                      explClearedSubs(r.v.progress.subCleared, r.areaIdx), kExplSubAreas);
    }
}

// SUB-AREA: the number takes the glyph column, and the detail line answers "what do I
// get / how far off is it" for whichever state the row is in.
void fillSubAreaRow(Framebuffer& fb, ZoneRow& r) {
    const bool locked = (r.st == ExplRowState::SubLocked);
    char num[4];
    std::snprintf(num, sizeof(num), "%d", r.sub + 1);
    drawText(fb, kExplIconX + (kRowIcon - textWidth(num)) / 2, r.y + (kRowPitch - kFontH) / 2, num,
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
    const int titleY = r.y + 5;
    char lead[8];
    lead[0] = '\0';
    if (r.learn) std::snprintf(lead, sizeof(lead), "?%d", r.learn);
    const int tagW = r.tag.text[0] ? textWidth(r.tag.text) + kMargin : 0;
    const int leadW = lead[0] ? textWidth(lead) + kMargin : 0;
    drawTextMarquee(fb, {kExplTextX, titleY, kActiveW - kMargin - tagW - leadW - kExplTextX},
                    {r.title, r.titleInk}, r.v.beat, scrollWhen(r.focused));
    if (lead[0])
        drawText(fb, kActiveW - kMargin - tagW - textWidth(lead), titleY, lead,
                 palColor(Pal::CALM));
    if (r.tag.text[0])
        drawTextRight(fb, titleY, r.tag.text, r.tag.col);
    if (r.detail[0])
        drawTextMarquee(fb, {kExplTextX, r.detailY, kActiveW - kMargin - kExplTextX},
                        {r.detail, palColor(Pal::INK_DIM)}, r.v.beat, scrollWhen(r.focused));
}

void drawZoneRow(Framebuffer& fb, const ContentRegistry& reg, const ExplListView& v, int row,
                 int y) {
    const ExplRowState st = explRowState(row, v.progress);
    const bool focused = (row == v.cursor);
    if (focused) drawExplRowFocus(fb, y, kRowPitch);
    // What this zone can still teach comes FIRST: it decides the lead and whether a beaten
    // row has earned the word DONE, so the tag cannot be settled without it.
    const int learn = rowMovesToLearn(row, st, v);
    ZoneRow r{reg, v, row, explRowArea(row), explRowSub(row), st, y, y + 18, focused,
              explNameInk(rowFocus(row, v.cursor), v.beat), learn};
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
            ? explRowState(v.cursor, v.progress)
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
    drawExplCrumb(fb, v);
    // THE LEVEL IS THE LIST (explRowInLevel): ENDLESS draws its zones, STORY one row per AREA,
    // and drilling into an area swaps the whole screen for that area's own block.
    int y = kExplListTop;
    for (int row = 0; row < explRowCount(); ++row) {
        if (!explRowInLevel(row, v.cat, v.navArea)) continue;
        drawZoneRow(fb, reg, v, row, y);
        y += kRowPitch;
    }
    drawHintBand(fb, explListHint(v));
}

} // namespace mal
