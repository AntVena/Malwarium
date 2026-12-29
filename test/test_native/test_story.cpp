// test_story.cpp (the STORY chapters): that an authored chapter FITS its page, where prose past the
// cap is silently lost. That a beat fires ONCE, in front of the thing it introduces, and hands that
// back. That a panel turns itself, since a hands-off walk has no thumb to press B. And that
// everything fired lands in the ARCHIVE, the only way back to one nobody was watching.
#include "test_gates.h"

#include "core/content/story.h"
#include "core/ui/story_screen.h"

namespace {

// Walk until the zone's ARRIVAL chapter opens. It sits at the top of an encounter, so a fight that
// got there first is a miss.
bool walkToStory(Game& g) {
    walkUntil(g, [&] { return g.nav() == Game::Nav::Story || g.nav() == Game::Nav::Combat; });
    return g.nav() == Game::Nav::Story;
}

// Page ONE chapter to its end with B, however many windows it turns out to hold. It
// stops when the chapter under the reader changes, because a paired beat opens its
// second half in place, so "read this one out" and "read everything queued" have to be
// two different things for a gate to tell them apart.
void readChapterOut(Game& g) {
    const StoryChapterDef* c = g.currentStoryChapter();
    for (int i = 0; i < 32 && g.nav() == Game::Nav::Story &&
                    g.currentStoryChapter() == c;
         ++i)
        g.onButton(press(Button::B));
}

}  // namespace

// Every authored chapter has to fit the page it is drawn on. Prose past EffectText's
// cap is silently truncated, a heading wider than the flow is cut mid-word, and a panel
// taller than the whole body would draw clipped and never scroll past. The wires are
// the other half: they are persisted bits, so two chapters sharing one would have the
// walk marking a chapter nobody has read.
void test_story_chapters_fit_their_page() {
    bool seenWire[kStoryWireCap] = {};
    int authored = 0;
    for (int i = 0, n = storyEntryCount(); i < n; ++i) {
        const StoryEntry e = storyEntryAt(i);
        if (!e.chapter) continue;
        ++authored;
        const StoryChapterDef& c = *e.chapter;
        // A wire is 1-based, inside this build's set, and its own.
        CHECK(c.wire != kStoryWireNone && c.wire < kStoryWireCap);
        CHECK(!seenWire[c.wire]);
        seenWire[c.wire] = true;
        // The title is the archive row AND the reader's own header line.
        CHECK(c.title[0]);
        CHECK(textWidth(c.title) <= kActiveW - 2 * kMargin);
        for (int p = 0; p < c.panelCount; ++p) {
            const StoryPanelDef& panel = c.panels[p];
            CHECK(panel.heading && panel.heading[0]);
            CHECK(panel.text && panel.text[0]);
            CHECK(textWidth(panel.heading) <= kProseW);
            CHECK(static_cast<int>(std::strlen(panel.text)) <= EffectText::kMaxProse);
        }
    }
    CHECK(authored > 0);                    // something is written, or this gate is inert

    // An endless zone tells its own story, and a sector that is neither tells none.
    for (int z = 0; z < kEndlessZoneCount; ++z)
        CHECK(storyZone(kAreaCount + z) == &kEndlessZones[z]->story);
    CHECK(storyZone(storyZoneCount()) == nullptr && storyZone(-1) == nullptr);
    CHECK(storyChapter(-1, StoryBeat::AreaIntro) == nullptr);

    // ...and the built rows are the chapter, in order, with nothing clipped on the way
    // in, plus every panel fits a window of its own, so the flow can always advance.
    Game g{StartMode::Hatched, "bruinforce"};
    const StoryChapterDef* first = storyChapter(0, StoryBeat::AreaIntro);
    CHECK(first != nullptr);
    g.openStoryChapter(first, nullptr, StoryThen::Walk, -1);
    const auto rows = StoryReader::rows(*g.storyRun());
    CHECK(static_cast<int>(rows.size()) == first->panelCount);
    for (int i = 0; i < first->panelCount; ++i) {
        CHECK(std::strcmp(rows[i].label, first->panels[i].heading) == 0);
        CHECK(std::strcmp(rows[i].body.c_str(), first->panels[i].text) == 0);
        CHECK(!rows[i].body.atCap());
    }
    for (int top = 0; top < static_cast<int>(rows.size()); ++top)
        CHECK(proseRowsFitting(rows, top, kStoryBodyTop) >= 1);
}

// THE ARRIVAL BEAT fires in front of the first wild encounter in a zone, hands that
// encounter back when the chapter is done, and never fires again: a chapter is spent
// on the walk that opened it whether it was read or skipped, which is what the archive
// exists to recover.
void test_story_arrival_fires_once_and_hands_back() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.inventory().add("sinkhole_trap", 60);          // a cheap way out of the fight
    const StoryChapterDef* ch = storyChapter(0, StoryBeat::AreaIntro);
    CHECK(ch && !g.operatorRecord().reveals.chapterRead(ch));
    g.startExplore(0, 0);
    setAutoProgress(g, false);
    CHECK(walkToStory(g));
    CHECK(g.currentStoryChapter() == ch);
    CHECK(g.operatorRecord().reveals.chapterRead(ch));   // spent on OPEN, not on finish
    CHECK(StoryReader::window(*g.storyRun()) == 0 && StoryReader::windows(*g.storyRun()) >= 1);

    // B pages it, and the last B hands back the encounter the chapter stood in front of.
    // An encounter met ON A WALK resolves itself (there is nobody at the intro to press
    // Fight), and a held Sinkhole Trap is what it resolves WITH, so the trap going
    // missing is the evidence that the deferred encounter actually ran.
    const int traps = g.inventory().count("sinkhole_trap");
    readChapterOut(g);
    CHECK(g.currentStoryChapter() == nullptr);
    CHECK(g.inventory().count("sinkhole_trap") == traps - 1);
    CHECK(g.nav() == Game::Nav::Idle);               // ...and the walk has it again

    // Walk on: the same zone never opens the chapter a second time.
    for (int i = 0; i < 40; ++i) {
        if (g.nav() == Game::Nav::Idle) pingExplore(g);
        else if (g.nav() == Game::Nav::Story) { CHECK(false); break; }
        else g.onButton(press(Button::B));
    }
    CHECK(g.nav() != Game::Nav::Story);
}

// A panel TURNS ITSELF OVER after kStoryPanelMs, which is what lets a chapter fire on a
// walk nobody is watching. A press re-arms the clock, so a reader who is reading is
// never overtaken by it.
void test_story_panel_turns_on_its_own_clock() {
    Game g{StartMode::Hatched, "bruinforce"};
    const StoryChapterDef* ch = storyChapter(0, StoryBeat::AreaIntro);
    CHECK(ch != nullptr);
    g.openStoryChapter(ch, nullptr, StoryThen::Walk, -1);
    CHECK(g.nav() == Game::Nav::Story);
    const int windows = StoryReader::windows(*g.storyRun());
    CHECK(windows >= 2);                             // or there is no turn to observe
    uint32_t t = 0;
    // Just short of the deadline, nothing moves.
    g.tick(t += kStoryPanelMs - kHeartbeatMs);
    CHECK(StoryReader::window(*g.storyRun()) == 0);
    // Crossing it turns the page by itself.
    g.tick(t += 2 * kHeartbeatMs);
    CHECK(StoryReader::window(*g.storyRun()) == 1);
    // A press re-arms: the clock that was about to fire is reset by the reader's own B.
    const uint32_t nearly = t + kStoryPanelMs - kHeartbeatMs;
    g.tick(nearly - kHeartbeatMs);
    g.onButton(press(Button::B));                    // window 1 -> 2 (or the chapter ends)
    const int after = g.nav() == Game::Nav::Story ? StoryReader::window(*g.storyRun()) : -1;
    g.tick(nearly);                                  // the OLD deadline, now spent
    if (after >= 0) CHECK(StoryReader::window(*g.storyRun()) == after);

    // And the reading screens are held open against the menu idle collapse: fifteen
    // seconds is shorter than a page of prose.
    Game h{StartMode::Hatched, "bruinforce"};
    h.openStoryChapter(ch, nullptr, StoryThen::Walk, -1);
    uint32_t ht = 0;
    for (int i = 0; i < 3; ++i) h.tick(ht += kAutoDefocusMs / 4);
    CHECK(h.nav() == Game::Nav::Story);
}

// C SKIPS (the whole chapter, not one panel), and the thing the chapter stood in front
// of still happens. A chapter is not a menu, so "cancel" on one means "I am done being
// told", and the walk has to carry on either way.
void test_story_skip_still_runs_what_it_interrupted() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.inventory().add("sinkhole_trap", 60);
    g.startExplore(0, 0);
    setAutoProgress(g, false);
    CHECK(walkToStory(g));
    CHECK(StoryReader::windows(*g.storyRun()) >= 2);                    // there is something left to skip
    const int traps = g.inventory().count("sinkhole_trap");
    tapC(g);
    CHECK(g.currentStoryChapter() == nullptr);
    // Skipped from the FIRST window, and the encounter behind it still resolved: the
    // trap it spent is what says so.
    CHECK(g.inventory().count("sinkhole_trap") == traps - 1);
    CHECK(g.nav() == Game::Nav::Idle);
}

// THE ARCHIVE is the way back to a chapter an auto-progress walk paged through. It
// lists what has been fired and nothing else (so it can spoil nothing), and the
// CHAPTERS category it lives behind is locked until there is something in it.
void test_story_archive_collects_what_the_walk_fired() {
    MemSaveStore store;
    {
        Game g{StartMode::Hatched, "bruinforce", &store};
        CHECK(g.operatorRecord().reveals.chaptersRead() == 0);
        // Nothing written yet -> the category is a "??????" the cursor skips, so the
        // picker's first landable row is still STORY.
        enterSubmenuId(g, SubmenuId::Expl);
        explPickCategory(g, ExplCat::Chapters);
        CHECK(g.explScreen().row() != explCatRow(ExplCat::Chapters));
        tapC(g);

        g.inventory().add("sinkhole_trap", 60);
        g.startExplore(0, 0);
        setAutoProgress(g, false);
        CHECK(walkToStory(g));
        tapC(g);                                     // skipped, and still archived
        CHECK(g.operatorRecord().reveals.chaptersRead() == 1);

        // B on the category opens the list. The walk is put down first, since EXPL RESUMES a
        // running one inside its area.
        while (g.nav() != Game::Nav::Idle && g.nav() != Game::Nav::Cursor) tapC(g);
        stopExplore(g);
        enterSubmenuId(g, SubmenuId::Expl);
        explPickCategory(g, ExplCat::Chapters);
        CHECK(g.explScreen().row() == explCatRow(ExplCat::Chapters));
        g.onButton(press(Button::B));
        CHECK(g.nav() == Game::Nav::StoryArchive);

        // B reads the focused row, and finishing it comes back to the archive rather
        // than to the walk: nothing on the ladder was interrupted to get here.
        g.onButton(press(Button::B));
        CHECK(g.nav() == Game::Nav::Story);
        CHECK(g.currentStoryChapter() == storyChapter(0, StoryBeat::AreaIntro));
        readChapterOut(g);
        CHECK(g.nav() == Game::Nav::StoryArchive);
        // The archive is a ROW LIST and joins the shared cursor (game_listnav.cpp), so
        // a held C walks it backward rather than backing out: the same gesture every
        // other list on the device answers to.
        uint32_t ct = 0;
        g.onButton(press(Button::C));
        g.tick(ct += kListRepeatDelayMs + kHeartbeatMs);
        g.onButton(lift(Button::C));
        CHECK(g.nav() == Game::Nav::StoryArchive);

        // ...and a TAP of C lands back on the CHAPTERS row the archive was opened from.
        tapC(g);
        CHECK(g.nav() == Game::Nav::Submenu);
        CHECK(g.explScreen().row() == explCatRow(ExplCat::Chapters));

        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        CHECK(hasDarkInk(fb, 0, 0, kActiveW, kActiveH));
        g.tick(kSaveAutosaveMs + kHeartbeatMs);      // autosave the read-set
    }
    // The read-set is PLAYER-level and persisted: a reboot still knows the chapter was
    // shown, so it is not told again and the archive still holds it.
    Game g2{StartMode::Hatched, "bruinforce", &store};
    CHECK(g2.operatorRecord().reveals.chapterRead(storyChapter(0, StoryBeat::AreaIntro)));
    CHECK(g2.operatorRecord().reveals.chaptersRead() == 1);
}

// THE GAUNTLET'S OWN BEATS, end to end on a real fight: the threshold chapter stands in
// front of the area boss and hands it back, and the win fires the PAIR (what was just
// beaten, then the place closing behind the pet) read back to back as one sitting
// before the walk gets its habitat back.
void test_story_brackets_the_area_gauntlet() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.addCombatXp(600000);                      // a pet that can take the gauntlet
    for (int s = 0; s < kExplSubAreas; ++s) g.liveOperator().world.subCleared[0][s] = true;
    CHECK(g.operatorRecord().world.areaBossReady(0));

    // Opening the gauntlet opens its chapter instead, and reading that out starts the
    // fight the chapter was the threshold of.
    enterStoryLadder(g);
    g.onButton(press(Button::B));                    // drill into area 0
    g.onButton(press(Button::B));                    // AREA BOSS -> its chapter
    CHECK(g.nav() == Game::Nav::Story);
    CHECK(g.currentStoryChapter() == storyChapter(0, StoryBeat::BossIntro));
    readChapterOut(g);
    CHECK(g.nav() == Game::Nav::Combat);

    // Ride the five rounds out. The clear fires BossOutro, and finishing that opens
    // AreaOutro in place rather than handing back and firing again.
    for (int i = 0; i < 80000 && g.nav() == Game::Nav::Combat; ++i) {
        fightOut(g);
        g.onButton(press(Button::B));                // advance the round / dismiss
    }
    CHECK(g.operatorRecord().world.areaCleared(0));
    CHECK(g.nav() == Game::Nav::Story);
    CHECK(g.currentStoryChapter() == storyChapter(0, StoryBeat::BossOutro));
    readChapterOut(g);
    CHECK(g.nav() == Game::Nav::Story);              // the second half, in place
    CHECK(g.currentStoryChapter() == storyChapter(0, StoryBeat::AreaOutro));
    readChapterOut(g);
    CHECK(g.nav() == Game::Nav::Idle);               // ...and only then the habitat

    // Three of the zone's four beats are spent and archived: the ARRIVAL one is not,
    // because this gate never walked the area, it went straight to its gauntlet. The
    // read-set follows what actually happened, not how far into the zone the player is.
    CHECK(g.operatorRecord().reveals.chaptersRead() == kStoryBeats - 1);
    CHECK(!g.operatorRecord().reveals.chapterRead(storyChapter(0, StoryBeat::AreaIntro)));
}

// EXPL's ACTIVITY PICKER: four rows, one per kind of thing to do, with STORY the one
// that can never be locked. The cursor skips what is locked, B opens a category with
// rows onto its own level and acts outright on one without, and C walks back out a
// level at a time.
void test_expl_categories_are_the_top_level() {
    // The row's own copy first: a name and a blurb that overrun their column travel
    // instead of standing still, which is a cost paid on the one screen whose whole job
    // is to be read at a glance.
    for (int row = 0; row < kExplCatRows; ++row) {
        const ExplCat c = explCatAt(row);
        CHECK(explCatName(c)[0] && explCatBlurb(c)[0]);
        CHECK(textWidth(explCatBlurb(c)) <= kExplCatTextW);
    }

    Game g{StartMode::Hatched, "bruinforce"};
    markEveryStoryRead(g);                          // the archive's own gate covers that
    enterSubmenuId(g, SubmenuId::Expl);
    // Fresh device: only STORY is open, so A round-trips back to it.
    CHECK(g.explScreen().row() == explCatRow(ExplCat::Story));
    for (int i = 0; i < kExplCatRows; ++i) {
        g.onButton(press(Button::A));
        g.onButton(lift(Button::A));     // A arms a repeat on a list; let go of it
    }
    CHECK(g.explScreen().row() == explCatRow(ExplCat::Story));
    // ...and so does the device-wide backward walk, which is a HOLD on C: the picker is
    // a list like any other, so it joins the shared cursor rather than ignoring the
    // gesture (game_listnav.cpp). Stepping back from the first row wraps to the LAST
    // open one, which with the chapters read is CHAPTERS.
    uint32_t t = 0;
    g.onButton(press(Button::C));
    g.tick(t += kListRepeatDelayMs + kHeartbeatMs);
    g.onButton(lift(Button::C));
    CHECK(g.nav() == Game::Nav::Submenu);            // a HOLD walks, it does not cancel
    CHECK(g.explScreen().row() == explCatRow(ExplCat::Chapters));
    explPickCategory(g, ExplCat::Story);

    // B opens STORY onto the AREA list: area 0's header, not its sub-areas.
    g.onButton(press(Button::B));
    CHECK(g.nav() == Game::Nav::Submenu);
    CHECK(explRowArea(g.explScreen().row()) == 0 && explRowSub(g.explScreen().row()) < 0);
    tapC(g);
    CHECK(g.explScreen().row() == explCatRow(ExplCat::Story));   // ...and C comes back to it

    // Reaching The Pirate Bayou opens the ARENA, which has no rows of its own: B on it
    // draws a bracket outright rather than opening a list of one.
    g.liveOperator().world.sectorCleared[0] = true;
    g.addCombatXp(600000);                        // a pet that can stand in a bout
    explPickCategory(g, ExplCat::Arena);
    CHECK(g.explScreen().row() == explCatRow(ExplCat::Arena));
    tapB(g);
    CHECK(g.nav() == Game::Nav::Tourney);
    CHECK(g.tourneyRun());

    // And the two ENDLESS zones live behind one row of their own.
    Game h{StartMode::Hatched, "bruinforce"};
    markEveryStoryRead(h);
    for (int a = 0; a < kExplSectors; ++a) h.liveOperator().world.sectorCleared[a] = true;
    enterSubmenuId(h, SubmenuId::Expl);
    explPickCategory(h, ExplCat::Endless);
    h.onButton(press(Button::B));
    CHECK(explRowZone(h.explScreen().row()) == kDeepWebZone);
    h.onButton(press(Button::B));
    tapB(h);                                      // DIVE PREP's DIVE NOW
    CHECK(h.exploreWalk().active && h.exploreWalk().sector == kDeepWebSector);
}

// The reader's page says which chapter it is, how far in, and what each button does; the
// rule along its foot runs down with the page's clock, and A does nothing.
void test_story_page_says_where_the_reader_is() {
    Game g{StartMode::Hatched, "bruinforce"};
    const StoryChapterDef* ch = storyChapter(0, StoryBeat::AreaIntro);
    g.openStoryChapter(ch, nullptr, StoryThen::Walk, -1);
    const int windows = StoryReader::windows(*g.storyRun());
    CHECK(windows >= 2 && textWidth(ch->title) <= kActiveW - 2 * kMargin);
    const auto place = [&](int window) { return fmt("%d/%d", window, windows); };
    CHECK(says(g, ch->title, Pal::ACCENT) && says(g, place(1).c_str(), Pal::INK_DIM));
    CHECK(hints(g, "B NEXT   C SKIP", Pal::INK));
    CHECK(shows(g, ch->panels[0].heading));

    const auto clockRunsTo = [&] {
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        int x = kMargin;
        while (x < kActiveW && fb.get(x, kStoryClockY) == palColor(Pal::INK_DIM)) ++x;
        return x;
    };
    CHECK(clockRunsTo() == kActiveW - kMargin);
    g.tick(kStoryPanelMs / 2);
    CHECK(std::abs(clockRunsTo() - kActiveW / 2) <= 2);
    CHECK(rendered(g).get(kActiveW - kMargin - 1, kStoryClockY) == palColor(Pal::TRACK));

    tapA(g);
    CHECK(StoryReader::window(*g.storyRun()) == 0);
    for (int i = 1; i < windows; ++i) g.onButton(press(Button::B));
    CHECK(says(g, place(windows).c_str(), Pal::INK_DIM));
    CHECK(hints(g, "B CONTINUE   C SKIP", Pal::INK));
}

// C ends the sitting: the queued half of a pair goes with the half on screen.
void test_story_skip_takes_the_queued_half_too() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.openStoryChapter(storyChapter(0, StoryBeat::BossOutro), storyChapter(0, StoryBeat::AreaOutro),
                       StoryThen::Walk, -1);
    tapC(g);
    CHECK(g.nav() == Game::Nav::Idle);
}

// A threshold chapter hands back the gauntlet of the area it was opened for.
void test_story_hands_back_its_own_gauntlet() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.openStoryChapter(storyChapter(1, StoryBeat::BossIntro), nullptr, StoryThen::AreaBoss, 1);
    tapC(g);
    CHECK(g.nav() == Game::Nav::Combat && g.gauntlet() && g.gauntlet()->sector == 1);
}

// Reading a chapter is worth a save by itself.
void test_story_read_alone_is_saved() {
    MemSaveStore store;
    const StoryChapterDef* ch = storyChapter(2, StoryBeat::AreaIntro);
    {
        Game g{StartMode::Hatched, "bruinforce", &store};
        g.tick(kSaveAutosaveMs + kHeartbeatMs);
        g.markStoryRead(ch);
        g.tick(kSaveAutosaveMs + kHeartbeatMs + kSaveDebounceMs);
    }
    Game back{StartMode::Hatched, "bruinforce", &store};
    CHECK(back.operatorRecord().reveals.chapterRead(ch));
}

// CHAPTERS lists what was fired in journey order, scrolls to keep the cursor on screen, and
// opens the row the cursor is on. C goes back to the row of EXPL it came from.
void test_story_archive_opens_the_row_it_points_at() {
    Game g{StartMode::Hatched, "bruinforce"};
    const int all = kStoryArchiveRows + 2;
    CHECK(storyEntryCount() > all);
    // Every other chapter, so a list of everything written would show itself.
    std::vector<StoryEntry> read;
    for (int i = 0; static_cast<int>(read.size()) < all; i += 2) read.push_back(storyEntryAt(i));
    for (const StoryEntry& e : read) g.markStoryRead(e.chapter);
    enterSubmenuId(g, SubmenuId::Expl);
    explPickCategory(g, ExplCat::Chapters);
    tapB(g);
    CHECK(says(g, fmt("%d", all).c_str(), Pal::INK_DIM));
    CHECK(hints(g, "A NEXT   B READ   C BACK", Pal::INK));

    // The focused row's strip, by the caption standing whole inside it.
    const auto pointsAt = [&](int row) {
        const StoryEntry& e = read[row];
        const std::string where =
            fmt("%s - %s", zoneBadge(e.sector), storyBeatWord(e.beat));
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        int x = 0, y = 0;
        if (!finds(fb, where.c_str(), palColor(Pal::INK_DIM), &x, &y)) return false;
        const auto strip = [&](int at) { return fb.get(3, at) == palColor(Pal::TRACK); };
        return strip(y - 1) && strip(y + kFontH) &&
               painted(fb, [&](Framebuffer& f) {
                   drawRowCursor(f, 3, y - kFontH - 2, palColor(Pal::ACCENT));
               });
    };
    CHECK(pointsAt(0));
    Framebuffer top(kActiveW, kActiveH), end(kActiveW, kActiveH);
    g.render(top);
    for (int i = 1; i < all; ++i) {
        tapA(g);
        CHECK(pointsAt(i));
    }
    g.render(end);
    // The bar's thumb stands at the head of its track, then at the foot.
    const auto thumbAt = [](const Framebuffer& fb, int y) {
        return fb.get(kActiveW - 2, y) == palColor(Pal::INK_DIM);
    };
    constexpr int kTrackFoot = kActiveH - kHintBandH - 1;
    CHECK(thumbAt(top, kRowTop) && !thumbAt(top, kTrackFoot));
    CHECK(!thumbAt(end, kRowTop) && thumbAt(end, kTrackFoot - 1));

    tapB(g);
    CHECK(g.currentStoryChapter() == read[all - 1].chapter);
    tapC(g);
    CHECK(g.nav() == Game::Nav::StoryArchive && pointsAt(all - 1));
    tapA(g);
    CHECK(pointsAt(0));
    // A held C steps back up the list, here off the top and round to the last row.
    g.onButton(press(Button::C));
    g.tick(kListRepeatDelayMs + kHeartbeatMs);
    g.onButton(lift(Button::C));
    CHECK(pointsAt(all - 1));
    tapC(g);
    CHECK(g.nav() == Game::Nav::Submenu && g.explScreen().row() == explCatRow(ExplCat::Chapters));

    // A factory reset shortens the list under the cursor it left behind.
    g.liveOperator().reveals.storyRead = {};
    g.markStoryRead(read[0].chapter);
    tapB(g);
    CHECK(pointsAt(0));
}

// With the boss's half already read, a clear still tells the area's half.
void test_a_clear_tells_the_half_not_read_yet() {
    Game g{StartMode::Hatched, "bruinforce"};
    g.liveOperator().reveals.storyRead.add(storyChapter(0, StoryBeat::BossOutro)->wire);
    g.addCombatXp(600000);                      // a pet that can take the gauntlet
    for (int s = 0; s < kExplSubAreas; ++s) g.liveOperator().world.subCleared[0][s] = true;
    g.startAreaBoss(0);
    readChapterOut(g);
    for (int i = 0; i < 80000 && g.nav() == Game::Nav::Combat; ++i) {
        fightOut(g);
        g.onButton(press(Button::B));
    }
    CHECK(g.operatorRecord().world.areaCleared(0));
    CHECK(g.currentStoryChapter() == storyChapter(0, StoryBeat::AreaOutro));
    readChapterOut(g);
    CHECK(g.nav() == Game::Nav::Idle);
}
