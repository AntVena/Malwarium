#include "core/app/game/stat_picker_screen.h"

#include "tunables.h"
#include "core/model/pet.h"
#include "core/ui/layout.h"
#include "core/ui/stat_points_screen.h"

namespace mal {

void StatPickerScreen::open(const StatPickerHost& host, const ItemDef& item) {
    item_ = &item;
    from_ = -1;
    row_ = nextGiver(host, kLevelStatCount - 1, +1);
}

int StatPickerScreen::nextGiver(const StatPickerHost& host, int cur, int dir) const {
    return stepRow(cur, kLevelStatCount, dir,
                   [&](int s) { return host.petRecord().canGiveUpPoint(s); });
}

int StatPickerScreen::nextTarget(int cur, int dir) const {
    // Every other stat is a legal destination, including one at zero earned points, so
    // the only test is that the point moves somewhere new.
    return stepRow(cur, kLevelStatCount, dir, [&](int s) { return s != from_; });
}

void StatPickerScreen::stepRollback(const StatPickerHost& host, int dir) {
    row_ = nextGiver(host, row_, dir);
}

void StatPickerScreen::stepRepartition(const StatPickerHost& host, int dir) {
    row_ = from_ < 0 ? nextGiver(host, row_, dir) : nextTarget(row_, dir);
}

void StatPickerScreen::onRollback(StatPickerHost& host, const ButtonEvent& ev) {
    if (ev.button == Button::A) {
        stepRollback(host, +1);
    } else if (ev.button == Button::B) {
        host.rollBackStat(*item_, row_);
        host.closeDetail();   // back to the ITEMS list (the item may have run out)
    } else if (ev.button == Button::C) {
        host.openDetail();    // cancel: item untouched, back to its detail
    }
}

void StatPickerScreen::onRepartition(StatPickerHost& host, const ButtonEvent& ev) {
    const bool picking = from_ < 0;   // step one: which stat gives the point
    if (ev.button == Button::A) {
        stepRepartition(host, +1);
    } else if (ev.button == Button::B) {
        if (picking) {
            // The cursor only rests on a stat that can pay. Lock it in and hand the cursor
            // to the destination step, which never rests on the source.
            from_ = row_;
            row_ = nextTarget(row_, +1);
        } else {
            host.moveStatPoint(*item_, from_, row_);
            from_ = -1;
            host.closeDetail();   // back to the ITEMS list (the item may have run out)
        }
    } else if (ev.button == Button::C) {
        // C walks back one step rather than straight out: from the destination step it
        // re-opens the source question (cursor back on the source, so the mis-pick is
        // visible), and from the source step it leaves. Nothing has been spent either way.
        if (picking) {
            host.openDetail();    // cancel: item untouched, back to its detail
        } else {
            row_ = from_;
            from_ = -1;
        }
    }
}

void StatPickerScreen::drawRollback(Framebuffer& fb, const StatPickerHost& host) const {
    const int points[4] = {host.levelStatPoint(0), host.levelStatPoint(1),
                           host.levelStatPoint(2), host.levelStatPoint(3)};
    drawRollbackPicker(fb, points, row_);
}

void StatPickerScreen::drawRepartition(Framebuffer& fb, const StatPickerHost& host) const {
    const int points[4] = {host.levelStatPoint(0), host.levelStatPoint(1),
                           host.levelStatPoint(2), host.levelStatPoint(3)};
    drawRepartitionPicker(fb, points, row_, from_);
}

}  // namespace mal
