// stat_picker_screen.h: the ROLLBACK and REPARTITION pickers, opened by using either item. Both are
// the pet's four earned stats as a table: ROLLBACK sheds one point and its level, and REPARTITION
// moves one, FROM and then TO. Nothing is spent until the commit, which is the game's
// (StatPickerHost).
#pragma once

#include "core/app/game/screen_host.h"
#include "core/device/platform.h"

namespace mal {

class Framebuffer;
struct ItemDef;

// What the pickers need from the game. Game implements it; a test can too.
class StatPickerHost : public virtual ScreenHost {
public:
    virtual void rollBackStat(const ItemDef& item, int stat) = 0;
    virtual void moveStatPoint(const ItemDef& item, int from, int to) = 0;

protected:
    ~StatPickerHost() = default;
};

class StatPickerScreen {
public:
    // Either picker opens parked on the first stat with a point to give up. Using either
    // item already required one (itemGate), so there always is one.
    void open(const StatPickerHost& host, const ItemDef& item);

    void onRollback(StatPickerHost& host, const ButtonEvent& ev);
    void onRepartition(StatPickerHost& host, const ButtonEvent& ev);
    // The cursor's step by `dir`: over the stats with a point to give, or on
    // REPARTITION's TO step over every stat but the source.
    void stepRollback(const StatPickerHost& host, int dir);
    void stepRepartition(const StatPickerHost& host, int dir);
    void drawRollback(Framebuffer& fb, const StatPickerHost& host) const;
    void drawRepartition(Framebuffer& fb, const StatPickerHost& host) const;

private:
    // The next stat `dir` way (wrapping) with a point to give up; `cur` if it is the only
    // one.
    int nextGiver(const StatPickerHost& host, int cur, int dir) const;
    // The TO step's next row: any stat but the source, since a move onto the stat the
    // point is already on is a no-op the picker should never offer.
    int nextTarget(int cur, int dir) const;

    const ItemDef* item_ = nullptr;   // what the commit spends
    int row_ = 0;
    int from_ = -1;                   // REPARTITION's source; -1 while that is the question
};

}  // namespace mal
