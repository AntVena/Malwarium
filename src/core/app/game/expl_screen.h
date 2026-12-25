// expl_screen.h: the EXPL slot's list, as a feature that owns its own state.
//
// Three levels behind one list: the ACTIVITY PICKER (STORY, ENDLESS, the arena, the
// chapters), a category's own rows, and the inside of one STORY area. The screen holds
// the cursor, the open category and the open area, and decides which rows the cursor
// stops on. The world it reads (what is cleared, the walk, the bracket) and what a row
// starts are the game's, reached through ExplHost.
//
// This header names no core/ui type beyond ui_state.h, so game.h can hold an ExplScreen
// by value.
#pragma once

#include <cstdint>

#include "core/app/game/screen_host.h"
#include "core/device/platform.h"
#include "core/ui/ui_state.h"   // ExplCat

namespace mal {

class Framebuffer;
struct TourneyRun;
struct ExploreWalk;

// What EXPL needs from the game. Game implements it; a test can too.
class ExplHost : public virtual ScreenHost {
public:
    virtual const ExploreWalk& exploreWalk() const = 0;   // the walk armed, if any
    virtual const TourneyRun* tourneyRun() const = 0;   // the bracket in play, or null
    virtual int storyChapterCount() const = 0;
    virtual int areaMovesToLearn(int area) const = 0;
    virtual int areaGauntletMovesToLearn(int area) const = 0;
    virtual int subAreaMovesToLearn(int area, int sub) const = 0;
    virtual int endlessMovesToLearn(int zone) const = 0;

    virtual void startExplore(int sector, int sub) = 0;
    virtual void explainFirstWalk() = 0;   // the walk's tip card, the first time one is armed
    virtual void startAreaBoss(int area) = 0;
    virtual void startSubAreaBoss(int area, int sub) = 0;
    virtual void enterEndlessZone(int zone) = 0;
    virtual void openTourney() = 0;
    virtual void openStoryArchive() = 0;

protected:
    ~ExplHost() = default;
};

class ExplScreen {
public:
    // A running walk resumes where the pet is, at the level it stands on, so the picker
    // adds no press to returning to it. Otherwise the picker opens on its first open row.
    void open(const ExplHost& host);

    void onButton(ExplHost& host, const ButtonEvent& ev);
    void stepList(const ExplHost& host, int dir);
    void draw(Framebuffer& fb, const ExplHost& host) const;
    // The open category's rows; draw() shows the activity picker when none is open.
    void drawLevel(Framebuffer& fb, const ExplHost& host) const;

    // The picker's four rows while no category is open, else the ladder's row space.
    int row() const { return row_; }

private:
    // Back on the picker, on `cat`'s row: where leaving a category lands.
    void parkOnCategory(ExplCat cat);

    void onCategories(ExplHost& host, const ButtonEvent& ev);
    void onRows(ExplHost& host, const ButtonEvent& ev);
    // The cursor onto the first row it can stop on at the current level.
    void parkOnFirstRow(const ExplHost& host);
    // Does the cursor stop on `row` at the current level? On picker row `catRow`?
    bool rowLandable(const ExplHost& host, int row) const;
    bool catLandable(const ExplHost& host, int catRow) const;

    int row_ = 0;
    ExplCat cat_ = ExplCat::None;
    int navArea_ = -1;   // inside a STORY area, or -1 at a category's own rows
};

}  // namespace mal
