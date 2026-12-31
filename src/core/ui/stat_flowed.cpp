// stat_flowed.cpp: STAT's pages of flowed rows, TIERS, LOADOUT and BUFFS (stat_pages.h).
#include <cstring>

#include "core/content/defs.h"
#include "core/model/loadout.h"
#include "core/model/move_loadout.h"
#include "core/model/pet.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/prose_page.h"
#include "core/ui/stat_frame.h"
#include "core/ui/stat_pages.h"
#include "core/ui/stat_rows.h"

namespace mal {

namespace {

Stage petStage(const Pet& pet) {
    return pet.creature ? pet.creature->stage : Stage::BootSector;
}

// TIERS, LOADOUT and BUFFS: rows from `rows`, flowed from `rowTop` (core/ui/prose_page.h), B
// stepping a window. The draw and the step measure the window off the same rows, so B neither skips
// nor repeats one. `index` lists the page's INDEX rows, and `emptyText` stands in for an empty
// page.
class ProseStatPage final : public StatPage {
public:
    using Rows = std::vector<ProseRow> (*)(const StatSources&);
    using Index = void (*)(const StatPage&, const StatSources&, const std::vector<ProseRow>&,
                           std::vector<StatIndexRow>&);
    constexpr ProseStatPage(const char* title, Rows rows, int rowTop, Index index,
                            const char* emptyText)
        : title_(title), rows_(rows), rowTop_(rowTop), index_(index), emptyText_(emptyText) {}

    const char* title() const override { return title_; }
    void draw(Framebuffer& fb, const StatSources& s, StatPager pager, int scrollTop,
              int beat) const override {
        const std::vector<ProseRow> rows = rows_(s);
        drawStatHeader(fb, title_, pager);
        if (rows.empty() && emptyText_) {
            drawText(fb, kMargin, 60, emptyText_, palColor(Pal::INK_DIM));
            drawStatHintBand(fb);
            return;
        }
        // The flow draws no band of its own here (nullptr): every STAT page ends with the
        // same one, and it says more than the flow can know to say.
        drawProseRows(fb, {rows, scrollTop, rowTop_, beat, nullptr});
        drawStatHintBand(fb, proseWindowIndex(rows, scrollTop, rowTop_) + 1,
                         proseWindowCount(rows, rowTop_));
    }
    int nextScroll(const StatSources& s, int scrollTop) const override {
        const std::vector<ProseRow> rows = rows_(s);
        return nextWindowTop(scrollTop, proseRowsFitting(rows, scrollTop, rowTop_),
                             static_cast<int>(rows.size()));
    }
    void indexRows(const StatSources& s, std::vector<StatIndexRow>& out) const override {
        index_(*this, s, rows_(s), out);
    }

private:
    const char* title_;
    Rows rows_;
    int rowTop_;
    Index index_;
    const char* emptyText_;
};

// Where the section opened by the header at `from` ends (the next header, or the end).
int sectionEnd(const std::vector<ProseRow>& rows, int from) {
    for (int i = from + 1; i < static_cast<int>(rows.size()); ++i)
        if (isHeading(rows[i].kind)) return i;
    return static_cast<int>(rows.size());
}

std::vector<ProseRow> tierRows(const StatSources& s) {
    // TOTAL points, not earned ones: an Epic dish's off-level grant counts toward a rung
    // exactly as an earned point does (applyLevelStatPoints resolves the tiers from the
    // same sum), so the page has to read the stat the way the fight does.
    int points[kLevelStatCount];
    for (int i = 0; i < kLevelStatCount; ++i) points[i] = s.pet.totalStatPoint(i);
    return buildTierRows(points);
}

// Rungs held in `rows[from..to)`: the TIERS page's own HELD tag counted back, so the
// index reports exactly what the page under it shows and cannot drift from it.
int rungsHeld(const std::vector<ProseRow>& rows, int from, int to) {
    int n = 0;
    for (int i = from; i < to && i < static_cast<int>(rows.size()); ++i)
        if (!isHeading(rows[i].kind) && std::strcmp(rows[i].tag, "HELD") == 0) ++n;
    return n;
}

void tierIndex(const StatPage& page, const StatSources& /*s*/,
               const std::vector<ProseRow>& rows, std::vector<StatIndexRow>& out) {
    int rungTotal = 0;
    for (const ProseRow& r : rows)
        if (!isHeading(r.kind)) ++rungTotal;
    out.push_back(pageIndexRow(page, "%d/%d",
                               rungsHeld(rows, 0, static_cast<int>(rows.size())), rungTotal));
    // One sub-row per stat, anchored at that stat's own heading: choosing MAX HEALTH
    // opens TIERS with MAX HEALTH's rungs already on screen, which on a levelled pet is
    // several scroll steps saved and the reason this page exists.
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        if (!isHeading(rows[i].kind)) continue;
        const int end = sectionEnd(rows, i);
        out.push_back(sectionIndexRow(page, rows[i].label, i, "%d/%d",
                                      rungsHeld(rows, i, end), end - i - 1));
    }
}

std::vector<ProseRow> loadoutRows(const StatSources& s) {
    if (s.pet.inEggPhase()) return eggLoadoutRows();
    std::vector<ProseRow> rows =
        buildLoadoutRows(s.reg, s.pet.moves, s.pet.mods, petStage(s.pet));
    if (s.pet.creature) addLineTrait(rows, s.pet.creature->line);
    return rows;
}

void loadoutIndex(const StatPage& page, const StatSources& s,
                  const std::vector<ProseRow>& rows, std::vector<StatIndexRow>& out) {
    // Counted the way the LOADOUT hub counts them (drawLoadoutHub, core/ui/mods_screen.h):
    // equipped over the slots this stage has actually unlocked, so "4/4" on the index
    // means the same thing it means there.
    const int moveSlots = MoveLoadout::slotsForStage(petStage(s.pet));
    const int movesOn = s.pet.moves.equippedCount(moveSlots);
    const int modsOn = s.pet.mods.equippedCount();

    out.push_back(pageIndexRow(page, "%d/%d", movesOn + modsOn, moveSlots + kModSlots));
    // The sections come off the page's own rows, so an egg (whose page collapses to a
    // single row and carries no headings) offers none of them.
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        if (!isHeading(rows[i].kind)) continue;
        if (std::strcmp(rows[i].label, "LINE") == 0) {
            out.push_back(sectionIndexRow(page, rows[i].label, i, "%s", rows[i + 1].label));
            continue;
        }
        const bool moves = std::strcmp(rows[i].label, "MOVES") == 0;
        out.push_back(sectionIndexRow(page, rows[i].label, i, "%d/%d",
                                      moves ? movesOn : modsOn,
                                      moves ? moveSlots : kModSlots));
    }
}

std::vector<ProseRow> buffRows(const StatSources& s) {
    return buildBuffRows(s.reg, s.pet, s.buffs);
}

void buffIndex(const StatPage& page, const StatSources& /*s*/,
               const std::vector<ProseRow>& rows, std::vector<StatIndexRow>& out) {
    // The count is BUFFS, not its rows: the page's headings are signage and counting
    // them would tell the reader they have two more buffs than they do.
    int armed = 0;
    for (const ProseRow& b : rows)
        if (!isHeading(b.kind)) ++armed;
    out.push_back(armed > 0 ? pageIndexRow(page, "%d", armed) : pageIndexRow(page, "NONE"));
}

// The flowed pages' own row tops. TIERS opens on a section heading, same as LOADOUT.
constexpr int kTierRowTop = 26;
constexpr int kLoadoutRowTop = 26;
constexpr int kBuffRowTop = 28;

const ProseStatPage kTiers{"TIERS", tierRows, kTierRowTop, tierIndex, nullptr};
const ProseStatPage kLoadout{"LOADOUT", loadoutRows, kLoadoutRowTop, loadoutIndex, nullptr};
const ProseStatPage kBuffs{"BUFFS", buffRows, kBuffRowTop, buffIndex, "- NO ACTIVE BUFFS -"};

}  // namespace

const StatPage& kStatTiersPage = kTiers;
const StatPage& kStatLoadoutPage = kLoadout;
const StatPage& kStatBuffsPage = kBuffs;

}  // namespace mal
