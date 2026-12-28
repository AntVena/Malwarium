#include "core/ui/train_screen.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/content/effect_text.h"
#include "core/content/registry.h"
#include "core/model/combat.h"   // simDummyName for the tier label
#include "core/model/sim_dummy.h"
#include "core/model/move_loadout.h"
#include "core/render/canvas.h"
#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/render/sprite.h"
#include "core/ui/layout.h"
#include "core/ui/spec_sheet.h"
#include "core/ui/button_hints.h"
#include "core/ui/widgets.h"
#include "generated/assets.h"

namespace mal {

namespace {

// The most rows. A shorter list leaves the room to the panel below it.
constexpr int kMovePickerMaxRows = 5;

const SpriteData& familyIcon(MoveFamily f) {
    switch (f) {
        case MoveFamily::Strike: return ASSET_ICON_MOVE_FAMILY_STRIKE;
        case MoveFamily::Guard:  return ASSET_ICON_MOVE_FAMILY_GUARD;
        case MoveFamily::Stun:   return ASSET_ICON_MOVE_FAMILY_STUN;
        case MoveFamily::Dot:    return ASSET_ICON_MOVE_FAMILY_DOT;
        case MoveFamily::Drain:  return ASSET_ICON_MOVE_FAMILY_DRAIN;
    }
    return ASSET_ICON_MOVE_FAMILY_STRIKE;
}

} // namespace

// The move's own, else its line's, else its family's.
const SpriteData* moveIcon(const ContentRegistry& reg, const char* id) {
    if (const SpriteData* own = reg.derivedSprite("ICON_MOVE_", id)) return own;
    const MoveDef* m = reg.move(id);
    if (!m) return nullptr;
    if (m->line)
        if (const SpriteData* line = reg.derivedSprite("ICON_LINE_", m->line)) return line;
    return &familyIcon(moveFamily(*m));
}

namespace {

constexpr int kSlotGlyphX = 36;

// The kind tag is what the row cannot lose, so the name yields to it.
void moveRowText(Framebuffer& fb, const ContentRegistry& reg, const char* id, int y,
                 int beat, RowFocus focus) {
    const MoveDef* m = reg.move(id);
    if (const SpriteData* ic = moveIcon(reg, id)) drawSprite(fb, *ic, 0, kSlotGlyphX, y - 6);
    int nameW = kActiveW - kMargin - (kSlotGlyphX + 22);
    if (m) {
        const int tagX = drawTextRight(fb, y, moveKindTag(m->kind), palColor(Pal::ACCENT));
        nameW = tagX - kMargin - (kSlotGlyphX + 22);
    }
    drawTextMarquee(fb, {kSlotGlyphX + 22, y, nameW},
                    {m ? m->displayName : id, palColor(Pal::INK)}, beat, scrollWhen(focus));
}

} // namespace

std::vector<const MoveDef*> ownedMoveList(const ContentRegistry& reg,
                                          const MoveLoadout& load, const MoveListQuery& q) {
    const auto [requiredKind, petStage, petLine, slot, scope] = q;
    std::vector<const MoveDef*> out;
    for (const MoveDef* m : reg.allMoves()) {
        // An empty slot already falls back to the innate move, so offering it would be offering to
        // waste a slot.
        if (!load.owns(m->id) || load.isInnate(m->id) || m->kind != requiredKind) continue;
        if (scope == MoveListScope::Fitting) {
            if (!moveUnlockedAtStage(*m, petStage)) continue;
            if (!moveAllowedForLine(*m, petLine)) continue;
            const int elsewhere = load.slotOf(m->id);
            if (elsewhere >= 0 && elsewhere != slot) continue;
        }
        out.push_back(m);
    }
    return out;
}

void drawLoadout(Framebuffer& fb, const ContentRegistry& reg, const MoveLoadout& load,
                 const LoadoutView& v) {
    drawHeaderBand(fb, "MOVES");
    const int unlocked = MoveLoadout::slotsForStage(v.stage);

    const int rowH = 20, top = kRowTop + 8;
    constexpr int kSlotLabelX = 20;   // clear of the row cursor at the margin
    constexpr int kSlotTextX = 60;
    for (int i = 0; i < kMaxMoveSlots; ++i) {
        const int y = top + i * rowH;
        const bool unlockedSlot = i < unlocked;
        if (unlockedSlot && i == v.cursor) drawFocusPlate(fb, y - 7, rowH - 4, y - 3);
        char slotLbl[4];
        std::snprintf(slotLbl, sizeof(slotLbl), "%d", i + 1);
        drawText(fb, kSlotLabelX, y, slotLbl, palColor(Pal::INK_DIM));
        if (!unlockedSlot) {
            // What opens it: "AT SCRIPT" alone read as something about the slot.
            drawSprite(fb, ASSET_ICON_MOVE_SLOT_LOCKED, 0, kSlotGlyphX, y - 6);
            char lk[28];
            std::snprintf(lk, sizeof(lk), "UNLOCK: %s",
                          stageName(MoveLoadout::stageUnlockingSlot(i)));
            drawText(fb, kSlotTextX, y, lk, palColor(Pal::INK_DIM));
        } else if (const char* id = load.equipped(i)) {
            moveRowText(fb, reg, id, y, v.beat, rowFocus(i, v.cursor));
        } else {
            // It fights with the innate move, so that is named here, dimmed and under the empty
            // glyph because nobody chose it.
            drawSprite(fb, ASSET_ICON_MOVE_SLOT_EMPTY, 0, kSlotGlyphX, y - 6);
            const MoveDef* def = reg.move(load.defaultMove());
            drawText(fb, kSlotTextX, y, def ? def->displayName : "QUICK JAB",
                     palColor(Pal::INK_DIM));
            // The kind it takes.
            const char* tag = moveKindTag(v.slotKinds[i]);
            drawTextRight(fb, y, tag, palColor(Pal::ACCENT));
        }
    }
    drawHintBand(fb, "A NEXT  B OPEN  HOLD B READ");
}

namespace {

// Why a row cannot be equipped from here. Only the list of ALL owned moves has such rows.
struct MoveRowLock {
    int elsewhere = -1;   // the other slot holding it, or -1
    bool inOtherSlot = false;
    bool aboveStage = false;
    bool any() const { return inOtherSlot || aboveStage; }
};

MoveRowLock moveRowLock(const MoveDef& m, const MoveLoadout& load, const MovePickerView& v) {
    const int elsewhere = load.slotOf(m.id);
    return {elsewhere, elsewhere >= 0 && elsewhere != v.slot,
            !moveUnlockedAtStage(m, v.petStage)};
}

void drawMovePickerRow(Framebuffer& fb, const ContentRegistry& reg, const MoveDef& m,
                       const MoveLoadout& load, const MovePickerView& v, int y, RowFocus focus) {
    const MoveRowLock lock = moveRowLock(m, load, v);
    const char* equippedHere = load.equipped(v.slot);
    // The right column is what the row cannot lose: why it is locked, or its kind. The name scrolls
    // in what is left.
    char lk[20];
    Rgb565 tagCol = palColor(Pal::INK_DIM);
    const char* tag = lk;
    if (lock.inOtherSlot) {
        std::snprintf(lk, sizeof(lk), "SLOT %d", lock.elsewhere + 1);
    } else if (lock.aboveStage) {
        std::snprintf(lk, sizeof(lk), "EVO %s", stageName(m.minStage));
    } else {
        tagCol = palColor(Pal::ACCENT);
        tag = moveKindTag(m.kind);
        if (equippedHere && std::strcmp(equippedHere, m.id) == 0) {
            std::snprintf(lk, sizeof(lk), "ON %s", moveKindTag(m.kind));
            tag = lk;
            tagCol = palColor(Pal::CALM);
        }
    }
    if (const SpriteData* ic = moveIcon(reg, m.id)) drawSprite(fb, *ic, 0, 22, y - 2);
    drawLabelValue(fb, 46, y + 5,
                   {m.displayName,
                    lock.any() ? palColor(Pal::INK_DIM) : palColor(Pal::INK)},
                   {tag, tagCol}, v.beat, scrollWhen(focus));
}

// Worked out before anything draws, so the list can give up rows when the readout needs the room.
struct MovePanel {
    MoveRowLock lock;
    const MoveDef* swapOut;   // the move the pick would replace, or null
    SpecRows spec;
    // What has to fit. The prose takes what is left.
    int fixedHeight() const {
        return (lock.any() ? 12 : 0) + (swapOut ? 12 : 0) +
               gridLines(kActiveW - 2 * kMargin, spec) * kLineH;
    }
};

MovePanel movePanel(const ContentRegistry& reg, const MoveDef& m, const MoveLoadout& load,
                    const MovePickerView& v) {
    const MoveRowLock lock = moveRowLock(m, load, v);
    // A swap shows every number that changes as NOW -> NEXT.
    const char* equippedHere = load.equipped(v.slot);
    const MoveDef* current = equippedHere ? reg.move(equippedHere) : nullptr;
    const MoveDef* swapOut = current && current != &m && !lock.any() ? current : nullptr;
    return {lock, swapOut,
            swapOut ? specRowsVersus(specRows(*swapOut), specRows(m)) : specRows(m)};
}

void drawMovePickerPanel(Framebuffer& fb, const MoveDef& m, const MovePanel& panel, int y,
                         int bottom) {
    const MoveRowLock& lock = panel.lock;
    // Why, and then still what it does: that is what makes evolving worth waiting for.
    if (lock.any()) {
        char buf[36];
        if (lock.inOtherSlot)
            std::snprintf(buf, sizeof(buf), "LOCKED - IN SLOT %d", lock.elsewhere + 1);
        else
            std::snprintf(buf, sizeof(buf), "LOCKED - EVOLVE TO %s", stageName(m.minStage));
        drawText(fb, kMargin, y, buf, palColor(Pal::ACCENT));
        y += 12;
    }
    if (panel.swapOut) {
        char vs[40];
        std::snprintf(vs, sizeof(vs), "SWAPS OUT %s", panel.swapOut->displayName);
        drawText(fb, kMargin, y, vs, palColor(Pal::INK_DIM));
        y += 12;
    }
    drawSpecSheet(fb, {kMargin, y, kActiveW - 2 * kMargin}, bottom, panel.spec,
                  effectText(m).c_str());
}

// Row 0. It names the move, so nobody has to remember what was in the slot.
void drawRemoveRow(Framebuffer& fb, const ContentRegistry& reg, const MoveLoadout& load,
                   const MovePickerView& v, int y, RowFocus focus) {
    const char* id = load.equipped(v.slot);
    const MoveDef* m = id ? reg.move(id) : nullptr;
    char lbl[40];
    if (m) std::snprintf(lbl, sizeof(lbl), "REMOVE %s", m->displayName);
    else std::snprintf(lbl, sizeof(lbl), "- SLOT EMPTY -");
    drawTextMarquee(fb, {22, y + 5, kActiveW - kMargin - 22}, {lbl, palColor(Pal::INK_DIM)}, v.beat,
                    scrollWhen(focus));
}

void drawRemovePanel(Framebuffer& fb, const ContentRegistry& reg, const MoveLoadout& load,
                     const MovePickerView& v, int y) {
    const MoveDef* def = reg.move(load.defaultMove());
    char fallback[40];
    std::snprintf(fallback, sizeof(fallback), "EMPTY SLOT USES %s",
                  def ? def->displayName : "QUICK JAB");
    drawText(fb, kMargin, y, load.equipped(v.slot) ? "REMOVE THE EQUIPPED MOVE." : "NOTHING EQUIPPED.",
             palColor(Pal::INK));
    drawText(fb, kMargin, y + 12, fallback, palColor(Pal::INK_DIM));
}

void drawMoveReplaceConfirm(Framebuffer& fb, const ContentRegistry& reg,
                            const MovePickerView& v) {
    fb.fillRect(4, 96, kActiveW - 8, 44, palColor(Pal::TRACK));
    const MoveDef* pend = v.pendingId ? reg.move(v.pendingId) : nullptr;
    char q[34];
    std::snprintf(q, sizeof(q), "REPLACE WITH %s?", pend ? pend->displayName : "MOVE");
    drawText(fb, kMargin, 104, q, palColor(Pal::INK));
    drawCancelConfirm(fb, 122, v.confirmChoice);
}

}  // namespace

void drawMovePicker(Framebuffer& fb, const ContentRegistry& reg, const MoveLoadout& load,
                    const MovePickerView& v) {
    // The kind is in the header, since it is why the list shows only one.
    char title[20];
    std::snprintf(title, sizeof(title), "SLOT %d - %s%s", v.slot + 1,
                  moveKindTag(v.requiredKind), v.showAll ? " ALL" : "");

    const MoveListScope scope = v.showAll ? MoveListScope::AllOwned : MoveListScope::Fitting;
    const std::vector<const MoveDef*> owned = ownedMoveList(
        reg, load, {v.requiredKind, v.petStage, v.petLine, v.slot, scope});
    const int rows = 1 + static_cast<int>(owned.size());   // [0] = unequip

    char position[24] = "";
    if (rows > kMovePickerMaxRows)
        std::snprintf(position, sizeof(position), "%d/%d", v.pick + 1, rows);
    drawHeaderBand(fb, title, position);

    const int rowH = 20, rowTop = 26;
    const int panelBottom = kActiveH - kHintBandH - 2;
    const MoveDef* focus =
        v.pick > 0 && v.pick - 1 < static_cast<int>(owned.size()) ? owned[v.pick - 1] : nullptr;
    const MovePanel panel = focus ? movePanel(reg, *focus, load, v) : MovePanel{};
    // A swap's readout can be taller than a full list leaves room for, so the list gives up rows to
    // it, down to three: one each side of the cursor.
    const int roomForList = panelBottom - 10 - panel.fixedHeight() - rowTop;
    const int listCap = std::max(3, std::min(kMovePickerMaxRows, roomForList / rowH));
    const int visibleRows = std::min(rows, listCap);
    const int scrollTop = listScrollTop(v.pick, rows, listCap);
    for (int slot = 0; slot < visibleRows && scrollTop + slot < rows; ++slot) {
        const int i = scrollTop + slot;
        const int y = rowTop + slot * rowH;
        if (i == v.pick) drawFocusPlate(fb, y - 1, rowH - 2, y + 5);
        const RowFocus focus = rowFocus(i, v.pick);
        if (i == 0) drawRemoveRow(fb, reg, load, v, y, focus);
        else drawMovePickerRow(fb, reg, *owned[i - 1], load, v, y, focus);
    }
    drawScrollbar(fb, rowTop, listCap * rowH, rows, scrollTop, listCap);

    const int listEnd = rowTop + visibleRows * rowH;
    fb.fillRect(kMargin, listEnd + 4, kActiveW - 2 * kMargin, 1, palColor(Pal::TRACK));
    const int panelY = listEnd + 10;
    if (focus) drawMovePickerPanel(fb, *focus, panel, panelY, panelBottom);
    else
        drawRemovePanel(fb, reg, load, v, panelY);

    if (v.confirmActive) drawMoveReplaceConfirm(fb, reg, v);
    // The hold takes C's place, as on the MOVES slots: C is BACK everywhere, and the hold is found
    // nowhere else.
    drawHintBand(fb, v.confirmActive ? "A TOGGLE  B CONFIRM  C BACK"
                                     : "A NEXT  B OPEN  HOLD B ALL");
}

namespace {
constexpr int kDetailPanelTop = 66;
constexpr int kDetailPanelBottom = kActiveH - 34;
}  // namespace

int moveDetailProseLines(const MoveDef& m) {
    return specProseRoom(kActiveW - 2 * kMargin, kDetailPanelTop, kDetailPanelBottom, specRows(m));
}

void drawMoveDetail(Framebuffer& fb, const ContentRegistry& reg, const MoveDef& m,
                    const MoveDetailView& v) {
    const bool equippedHere = v.equippedHere;
    drawHeaderBand(fb, "MOVE");

    const SpriteData* ic = moveIcon(reg, m.id);
    if (ic) drawSprite(fb, *ic, 0, kMargin, 30);
    drawLabelValue(fb, ic ? kMargin + 26 : kMargin, 36, {m.displayName, palColor(Pal::INK)},
                   {moveKindTag(m.kind), palColor(Pal::ACCENT)}, v.beat, Overflow::Scroll);
    const bool locked = !moveUnlockedAtStage(m, v.petStage);

    drawSpecSheet(fb, {kMargin, kDetailPanelTop, kActiveW - 2 * kMargin}, kDetailPanelBottom,
                  specRows(m), effectText(m).c_str());

    // Why B does nothing here, or what EQUIP would take out.
    const int footY = kActiveH - 30;
    char foot[48] = "";
    Pal footInk = Pal::INK_DIM;
    if (locked) {
        std::snprintf(foot, sizeof(foot), "LOCKED - EVOLVE TO %s", stageName(m.minStage));
        footInk = Pal::HOT;
    } else if (equippedHere) {
        std::snprintf(foot, sizeof(foot), "EQUIPPED");
        footInk = Pal::CALM;
    } else if (v.replaces) {
        std::snprintf(foot, sizeof(foot), "SWAPS OUT %s", v.replaces->displayName);
    }
    drawTextMarquee(fb, {kMargin, footY, kActiveW - 2 * kMargin}, {foot, palColor(footInk)},
                    v.beat, scrollWhen(true));

    drawHintBand(fb, locked || equippedHere ? "C BACK" : "B EQUIP   C BACK");
}

void drawSimTier(Framebuffer& fb, int tier, int tierCount) {
    drawHeaderBand(fb, "SIM-BATTLE");
    char line[28];
    std::snprintf(line, sizeof(line), "< %s >", simDummyName(tier));
    drawText(fb, kMargin, 40, "DUMMY TIER:", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 56, line, palColor(Pal::INK));
    drawText(fb, kMargin, 80, "SAFE - NO INJURY.", palColor(Pal::INK_DIM));
    drawText(fb, kMargin, 92, "BUILDS COMBAT STATS.", palColor(Pal::INK_DIM));
    char tc[20];
    std::snprintf(tc, sizeof(tc), "TIER %d/%d", tier + 1, tierCount);
    drawTextRight(fb, 40, tc, palColor(Pal::INK_DIM));
    drawHintBand(fb, "A TIER  B START  C BACK");
}

} // namespace mal
