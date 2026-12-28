#include "core/ui/mods_screen.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "tunables.h"
#include "core/content/effect_text.h"
#include "core/content/registry.h"
#include "core/model/loadout.h"
#include "core/model/mod_fit.h"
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
#include "core/render/ascii.h"

namespace mal {

namespace {

// The most rows. A shorter list leaves the room to the panel below it.
constexpr int kModPickerMaxRows = 6;

const SpriteData* modIcon(const ContentRegistry& reg, const char* id) {
    return reg.derivedSprite("ICON_MOD_", id);
}

constexpr int kDetailProseLines = 5;
// The footer says whether this can go on, and where, so its lines keep one pitch. It follows the
// end of the panel, but never so low that a fourth line would reach the hint band.
constexpr int kDetailFooterPitch = kFontH + 4;
constexpr int kDetailFooterGap = 14;
constexpr int kDetailSlotY = 160;

} // namespace

std::vector<const ModDef*> ownedModList(const ContentRegistry& reg, const ModHoldings& load,
                                        int petLevel, const char* petLine, int slot) {
    std::vector<const ModDef*> out;
    for (const ModDef* m : reg.allMods())
        if (load.pool.owns(m->id)) out.push_back(m);
    // Those that fit come first, and each half keeps the table's order, so one more mod does not
    // move the rest.
    const auto locked = [&](const ModDef* m) {
        return modFit(*m, petLevel, petLine, load.slots, slot).locked();
    };
    std::stable_sort(out.begin(), out.end(), [&](const ModDef* a, const ModDef* b) {
        return locked(a) < locked(b);
    });
    return out;
}

void drawLoadoutHub(Framebuffer& fb, const ModHoldings& load, const MoveLoadout& moves,
                    const LoadoutHubView& v) {
    drawHeaderBand(fb, "LOADOUT");

    const SpriteData* icons[kLoadoutHubRows] = {
        &ASSET_ICON_MODS_SLOT, &ASSET_ICON_LOADOUT_MOVES, &ASSET_ICON_TRAIN_SIM};
    const char* labels[kLoadoutHubRows] = {"MODS", "MOVES", "PRACTISE"};

    const int modsOn = load.slots.equippedCount();
    const int moveSlots = MoveLoadout::slotsForStage(v.stage);
    const int movesOn = moves.equippedCount(moveSlots);

    // PRACTISE has nothing to count, so it says what is at stake.
    char status[kLoadoutHubRows][16];
    std::snprintf(status[0], sizeof(status[0]), "%d/%d", modsOn, kModSlots);
    std::snprintf(status[1], sizeof(status[1]), "%d/%d", movesOn, moveSlots);
    std::snprintf(status[2], sizeof(status[2]), "SAFE");

    for (int i = 0; i < kLoadoutHubRows; ++i)
        drawIconRow(fb, kRowTop + i * kRowH, rowFocus(i, v.cursor), icons[i], labels[i],
                    {status[i], palColor(Pal::INK_DIM)}, v.beat);
    drawHintBand(fb, "A NEXT  B OPEN  C BACK");
}

void drawModsList(Framebuffer& fb, const ContentRegistry& reg,
                  const ModHoldings& load, int cursor, int beat) {
    drawHeaderBand(fb, "MODS");
    constexpr int kNumX = 20;   // clear of the row cursor at the margin
    constexpr int kIconX = 32;
    constexpr int kNameX = kIconX + kRowIcon + 6;
    for (int i = 0; i < kModSlots; ++i) {
        const int y = kRowTop + i * kRowH;
        const int textY = y + (kRowH - kFontH) / 2;
        if (i == cursor) drawRowSelection(fb, y, kRowH);
        char num[4];
        std::snprintf(num, sizeof(num), "%d", i + 1);
        drawText(fb, kNumX, textY, num, palColor(Pal::INK_DIM));
        const int iconY = y + (kRowH - kRowIcon) / 2;
        if (const char* id = load.slots.equipped(i)) {
            const ModDef* m = reg.mod(id);
            if (const SpriteData* icon = modIcon(reg, id)) drawSprite(fb, *icon, 0, kIconX, iconY);
            drawLabelValue(fb, kNameX, textY, {m ? m->displayName : id, palColor(Pal::INK)},
                           {m ? m->effectTag : nullptr, palColor(Pal::ACCENT)}, beat,
                           scrollWhen(i == cursor));
        } else {
            drawSprite(fb, ASSET_ICON_MODS_SLOT_EMPTY, 0, kIconX, iconY);
            drawText(fb, kNameX, textY, "- EMPTY -", palColor(Pal::INK_DIM));
        }
    }
    drawHintBand(fb, "A NEXT  B OPEN  C BACK");
}

namespace {

// The right column is what the row cannot lose: why it is locked, or what it does. The name scrolls
// in what is left.
void drawModPickerRow(Framebuffer& fb, const ModDef& m, const ModHoldings& load,
                      const ModPickerView& v, int y, RowFocus focus) {
    const ModFit fit = modFit(m, v.petLevel, v.petLine, load.slots, v.slot);
    char name[40];
    const int qty = load.pool.countOf(m.id);
    if (qty > 1) std::snprintf(name, sizeof(name), "%s x%d", m.displayName, qty);
    else std::snprintf(name, sizeof(name), "%s", m.displayName);
    char rl[20];
    Rgb565 tagCol = palColor(Pal::ACCENT);
    const char* tag = m.effectTag;
    if (fit.otherSlot >= 0) {
        std::snprintf(rl, sizeof(rl), "SLOT %d", fit.otherSlot + 1);
        tag = rl;
        tagCol = palColor(Pal::HOT);
    } else if (fit.locked()) {
        if (fit.wrongLine) std::snprintf(rl, sizeof(rl), "LINE");
        else std::snprintf(rl, sizeof(rl), "L%d", modEquipLevel(m));
        tag = rl;
        tagCol = palColor(Pal::HOT);
    } else if (load.slots.slotOf(m.id) == v.slot) {
        std::snprintf(rl, sizeof(rl), "ON %s", m.effectTag ? m.effectTag : "");
        tag = rl;
        tagCol = palColor(Pal::CALM);
    }
    drawLabelValue(fb, 22, y + 4, {name, palColor(fit.locked() ? Pal::INK_DIM : Pal::INK)},
                   {tag, tagCol}, v.beat, scrollWhen(focus));
}

// Its panel from `y`, and what fitting it takes on a line at the foot.
void drawModPickerPanel(Framebuffer& fb, const ContentRegistry& reg, const ModDef& fm,
                        const ModHoldings& load, const ModPickerView& v, int y) {
    // A swap shows what it discards, which is for good, and every number that changes as NOW ->
    // NEXT.
    const char* inSlot = load.slots.equipped(v.slot);
    const ModDef* current = inSlot ? reg.mod(inSlot) : nullptr;
    const ModFit fit = modFit(fm, v.petLevel, v.petLine, load.slots, v.slot);
    const bool swap = current && current != &fm && !fit.locked();
    if (swap) {
        char out[40];
        std::snprintf(out, sizeof(out), "DISCARDS %s", current->displayName);
        drawText(fb, kMargin, y, out, palColor(Pal::INK_DIM));
        y += 12;
    }
    const SpecRows spec = swap ? specRowsVersus(specRows(*current), specRows(fm)) : specRows(fm);
    const int afterProse = drawSpecSheet(fb, {kMargin, y, kActiveW - 2 * kMargin},
                                         kActiveH - kHintBandH - 2, spec, effectText(fm).c_str());
    const int req = modEquipLevel(fm);
    char rl[40];
    if (fit.otherSlot >= 0) {
        std::snprintf(rl, sizeof(rl), "LOCKED - IN SLOT %d", fit.otherSlot + 1);
    } else if (fit.wrongLine) {
        char up[16];
        asciiUpperCopy(up, sizeof(up), fm.requiresLine);
        std::snprintf(rl, sizeof(rl), "LOCKED - REQUIRES %s LINE", up);
    } else if (fit.underLevel) {
        std::snprintf(rl, sizeof(rl), "LOCKED - NEEDS LVL %d", req);
    } else {
        std::snprintf(rl, sizeof(rl), "EQUIP LVL %d - OK", req);
    }
    drawText(fb, kMargin, std::min(afterProse + 2, kActiveH - kHintBandH - 8), rl,
             palColor(fit.locked() ? Pal::HOT : Pal::INK_DIM));
}

// Only over a DIFFERENT mod. The one there is lost for good, so it is named.
void drawModReplaceConfirm(Framebuffer& fb, const ContentRegistry& reg, const ModHoldings& load,
                           const ModPickerView& v) {
    fb.fillRect(4, 88, kActiveW - 8, 64, palColor(Pal::TRACK));
    const ModDef* pend = v.pendingId ? reg.mod(v.pendingId) : nullptr;
    const ModDef* curMod = reg.mod(load.slots.equipped(v.slot));
    char q[40];
    std::snprintf(q, sizeof(q), "EQUIP %s", pend ? pend->displayName : "MOD");
    drawText(fb, kMargin, 94, q, palColor(Pal::INK));
    char w[40];
    std::snprintf(w, sizeof(w), "DISCARDS %s", curMod ? curMod->displayName : "CURRENT");
    drawText(fb, kMargin, 108, w, palColor(Pal::HOT));
    drawText(fb, kMargin, 120, "- PERMANENT -", palColor(Pal::HOT));
    drawCancelConfirm(fb, 136, v.confirmChoice);
}

}  // namespace

void drawModPicker(Framebuffer& fb, const ContentRegistry& reg, const ModHoldings& load,
                   const ModPickerView& v) {
    char title[20];
    std::snprintf(title, sizeof(title), "SLOT %d", v.slot + 1);

    const std::vector<const ModDef*> owned =
        ownedModList(reg, load, v.petLevel, v.petLine, v.slot);
    const int rows = static_cast<int>(owned.size());       // available spares to install

    char position[24] = "";
    if (rows > kModPickerMaxRows)
        std::snprintf(position, sizeof(position), "%d/%d", v.pick + 1, rows);
    drawHeaderBand(fb, title, position);

    const int rowH = 18;
    if (rows == 0)
        drawText(fb, 22, kRowTop + 4, "- NO MODS HELD -", palColor(Pal::INK_DIM));
    const int visibleRows = std::max(1, std::min(rows, kModPickerMaxRows));
    const int scrollTop = listScrollTop(v.pick, rows, kModPickerMaxRows);
    for (int slot = 0; slot < visibleRows && scrollTop + slot < rows; ++slot) {
        const int i = scrollTop + slot;
        const int y = kRowTop + slot * rowH;
        if (i == v.pick) drawFocusPlate(fb, y - 1, rowH - 2, y + 4);
        drawModPickerRow(fb, *owned[i], load, v, y, rowFocus(i, v.pick));
    }
    drawScrollbar(fb, kRowTop, kModPickerMaxRows * rowH, rows, scrollTop, kModPickerMaxRows);

    const int listEnd = kRowTop + visibleRows * rowH;
    fb.fillRect(kMargin, listEnd + 4, kActiveW - 2 * kMargin, 1, palColor(Pal::TRACK));
    if (rows > 0 && v.pick >= 0 && v.pick < rows)
        drawModPickerPanel(fb, reg, *owned[v.pick], load, v, listEnd + 10);

    if (v.confirmActive) drawModReplaceConfirm(fb, reg, load, v);
    drawHintBand(fb, v.confirmActive ? "A TOGGLE  B CONFIRM  C BACK"
                                     : "A NEXT  B OPEN  C BACK");
}

int modDetailProseLines() {
    return (kDetailProseLines * kLineH - kSpecBlockGap) / kLineH;
}

namespace {

void drawModHeading(Framebuffer& fb, const ContentRegistry& reg, const ModDef& mod, int beat) {
    const SpriteData* icon = modIcon(reg, mod.id);
    if (icon) drawSprite(fb, *icon, 0, kMargin, 30);
    const int nameX = icon ? kMargin + kRowIcon + 6 : kMargin;
    drawLabelValue(fb, nameX, 36, {mod.displayName, palColor(Pal::INK)},
                   {mod.effectTag, palColor(Pal::ACCENT)}, beat, Overflow::Scroll);
}

// Returns the y it ends at.
int drawModSheet(Framebuffer& fb, const ModDef& mod) {
    const SpecRows spec = specRows(mod);
    constexpr int kTop = 56, kW = kActiveW - 2 * kMargin;
    const int bottom = kTop + (gridLines(kW, spec) + kDetailProseLines) * kLineH;
    const int afterStats =
        drawSpecSheet(fb, {kMargin, kTop, kW}, bottom, spec, effectText(mod).c_str());

    // Part of the description and so in plain ink. HOT is for the gate that is stopping you.
    if (!mod.oneShot) return afterStats;
    drawText(fb, kMargin, afterStats + 4, "ONE-SHOT: CONSUMED ON USE", palColor(Pal::INK));
    return afterStats + 4 + kFontH;
}

// What EQUIP would discard, against the spares held.
void drawModSlotLine(Framebuffer& fb, const ContentRegistry& reg, const ModHoldings& load,
                     const ModDef& mod, const ModDetailView& v, int y) {
    // Out of the cap, so a player who has reached it can see why the count stopped (MOD STORAGE).
    const bool equippedHere = load.slots.slotOf(mod.id) == v.slot;
    char have[16];
    const int held = load.pool.countOf(mod.id);
    std::snprintf(have, sizeof(have), "HAVE %d/%d", held, v.storageCap);
    const char* inSlot = equippedHere ? nullptr : load.slots.equipped(v.slot);
    const ModDef* current = inSlot ? reg.mod(inSlot) : nullptr;
    char slotLbl[48];
    if (current)
        std::snprintf(slotLbl, sizeof(slotLbl), "SLOT %d: %s %s", v.slot + 1,
                      current->displayName, current->effectTag ? current->effectTag : "");
    else if (equippedHere)
        std::snprintf(slotLbl, sizeof(slotLbl), "SLOT %d", v.slot + 1);
    else
        std::snprintf(slotLbl, sizeof(slotLbl), "SLOT %d: EMPTY", v.slot + 1);
    drawLabelValue(fb, kMargin, y, {slotLbl, palColor(Pal::INK_DIM)},
                   {have,
                    held >= v.storageCap ? palColor(Pal::WARN) : palColor(Pal::INK_DIM)},
                   v.beat, Overflow::Scroll);
}

// Returns the y under them.
int drawModGates(Framebuffer& fb, const ModDef& mod, const ModFit& fit, int y) {
    char req[24];
    std::snprintf(req, sizeof(req), "REQUIRES LVL %d", modEquipLevel(mod));
    drawText(fb, kMargin, y, req, palColor(fit.underLevel ? Pal::HOT : Pal::INK_DIM));
    y += kDetailFooterPitch;
    if (mod.requiresLine) {
        char up[16];
        asciiUpperCopy(up, sizeof(up), mod.requiresLine);
        char lineReq[32];
        std::snprintf(lineReq, sizeof(lineReq), "REQUIRES %s LINE", up);
        drawText(fb, kMargin, y, lineReq,
                 palColor(fit.wrongLine ? Pal::HOT : Pal::INK_DIM));
        y += kDetailFooterPitch;
    }
    return y;
}

// Why B does nothing. A level or a line lock says only LOCKED, since its row above is already lit,
// and the mod being in another slot has no row to light.
void drawModGateReason(Framebuffer& fb, const ModFit& fit, bool equippedHere, int y) {
    if (equippedHere) {
        drawText(fb, kMargin, y, "EQUIPPED HERE", palColor(Pal::INK_DIM));
    } else if (fit.locked()) {
        char lk[40];
        if (fit.otherSlot >= 0)
            std::snprintf(lk, sizeof(lk), "LOCKED - IN SLOT %d", fit.otherSlot + 1);
        else std::snprintf(lk, sizeof(lk), "LOCKED");
        drawText(fb, kMargin, y, lk, palColor(Pal::HOT));
    }
}

}  // namespace

void drawModDetail(Framebuffer& fb, const ContentRegistry& reg, const ModHoldings& load,
                   const ModDef& mod, const ModDetailView& v) {
    drawHeaderBand(fb, "MODS");
    drawModHeading(fb, reg, mod, v.beat);
    const int slotY = std::min(kDetailSlotY, drawModSheet(fb, mod) + kDetailFooterGap);
    drawModSlotLine(fb, reg, load, mod, v, slotY);

    const ModFit fit = modFit(mod, v.petLevel, v.petLine, load.slots, v.slot);
    const bool equippedHere = load.slots.slotOf(mod.id) == v.slot;
    const int reasonY = drawModGates(fb, mod, fit, slotY + kDetailFooterPitch);
    drawModGateReason(fb, fit, equippedHere, reasonY);
    drawHintBand(fb, equippedHere || fit.locked() ? "C BACK" : "B EQUIP  C BACK");
}

} // namespace mal
