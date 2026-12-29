// test_scene.cpp: what a gate can hold about an engine-drawn BACKDROP. Whether a place READS is for
// tools/dump_frame.cpp's `scene:<name>` and a pair of eyes.
//
// * PORTABILITY. Screens' floors are 44 rows apart, so every scene composes at BOTH.
// * CONTRAST. Rows are drawn at `ink` straight over this, so a scene stays a long way under it.
// * THE ANCHOR RAIL. `accent` means focus and a status hue a state, so sceneTint refuses both.
#include "test_gates.h"

#include "core/content/areas/area_defs.h"
#include "core/content/content_achievements.h"
#include "core/content/content_backgrounds.h"
#include "core/content/content_homes.h"
#include "core/content/creatures/creature_lines.h"
#include "core/render/scene.h"
#include "core/render/scenes.h"

namespace {

// The two floors in play, and the whole reason a scene is composed against a ground
// rather than against the canvas: fighters stand on one and a resting pet on the other.
constexpr int kFloors[] = {kCombatSpriteShelf, kLivingBottom};

// How much brighter than the wide ceiling (sceneCeiling, which is the rule itself
// rather than a restatement of it) a scene is allowed in total. Accents (a lit window,
// a via, a rack lamp) are a few pixels each and there are a handful per scene; the
// budget is what tells those from a scene that has quietly painted a bright band
// across itself.
constexpr int kAccentBudget = 160;

// How much darker than `ink` the brightest scene pixel has to stay. Text drawn over a
// backdrop is the case this whole ramp exists to survive, and a delta is the checkable
// half of it: the rest is the grayscale contact sheet.
constexpr float kInkDelta = 0.30f;

// Every scene the catalogue holds, which is what stops a new one from being added
// without one. SceneId::None draws nothing and is skipped by the loop itself.
int sceneCount() { return static_cast<int>(SceneId::Count); }

}  // namespace

// Every place at both floors, IN EVERY THEME: it paints something, and stays under the tone ceiling
// but for a few accents. A LIGHT paper puts every anchor on the page's side of it, so each measure
// is a DISTANCE and never a direction.
void test_scene_composes_at_both_floors() {
    for (int t = 0; t < kPalThemeCount; ++t) {
        setPalTheme(t);
        const float inkLum = luminance(palColor(Pal::INK));
        const Rgb565 paper = palColor(Pal::PAPER);
        const float paperLum = luminance(paper);
        const float ceilReach = std::fabs(luminance(sceneCeiling()) - paperLum);
        for (int i = 1; i < sceneCount(); ++i) {
            const SceneId id = static_cast<SceneId>(i);
            CHECK(sceneFor(id) != nullptr);
            CHECK(sceneName(id)[0] != '\0');
            CHECK(sceneByName(sceneName(id)) == id);
            for (int floorY : kFloors) {
                Framebuffer fb(kActiveW, kActiveH);
                CHECK(drawScene(fb, id, /*beat=*/3, sceneGround(floorY)));

                int accents = 0;
                float nearestInk = 99.0f;
                // A scene that composed itself off the top of the canvas is a scene whose
                // sky band came out empty, so the band above the horizon is counted
                // separately from the whole.
                bool skyPainted = false, groundPainted = false;
                const int horizonY = sceneGround(floorY).horizonY;
                for (int y = 0; y < kActiveH; ++y) {
                    for (int x = 0; x < kActiveW; ++x) {
                        const Rgb565 c = fb.get(x, y);
                        if (c != paper) (y < horizonY ? skyPainted : groundPainted) = true;
                        const float l = luminance(c);
                        const float toInk = std::fabs(l - inkLum);
                        if (toInk < nearestInk) nearestInk = toInk;
                        if (std::fabs(l - paperLum) > ceilReach) ++accents;
                    }
                }
                CHECK(groundPainted);
                CHECK(skyPainted);
                CHECK(accents <= kAccentBudget);
                CHECK(nearestInk >= kInkDelta);
            }
        }
    }
    setPalTheme(0);
}

// `ink` text drawn over a scene's sky keeps its separation. Drawn for real rather than
// reasoned about, because the question is whether the GLYPHS land apart from what they
// land on, and a glyph is a handful of pixels in a row of mostly background.
void test_scene_keeps_ink_legible() {
    for (int t = 0; t < kPalThemeCount; ++t) {
        setPalTheme(t);
        const float inkLum = luminance(palColor(Pal::INK));
        for (int i = 1; i < sceneCount(); ++i) {
            const SceneId id = static_cast<SceneId>(i);
            for (int floorY : kFloors) {
                Framebuffer fb(kActiveW, kActiveH);
                drawScene(fb, id, /*beat=*/0, sceneGround(floorY));
                const int rowY = sceneGround(floorY).horizonY / 2;
                // The sky under the row, taken as the pixel that comes CLOSEST to the
                // text it is about to be written under: on a light set that is the
                // darkest one, not the brightest.
                float under = 99.0f;
                for (int x = 0; x < kActiveW; ++x)
                    for (int y = rowY; y < rowY + kFontH; ++y) {
                        const float d = std::fabs(luminance(fb.get(x, y)) - inkLum);
                        if (d < under) under = d;
                    }
                CHECK(under >= kInkDelta);
                // ...and the glyphs really do land, which is what stops this passing on
                // a scene that painted nothing at all up there.
                drawText(fb, 8, rowY, "ROUND 3/3  CHAMPION", palColor(Pal::INK));
                bool lit = false;
                for (int x = 8; x < kActiveW - 8 && !lit; ++x)
                    for (int y = rowY; y < rowY + kFontH; ++y)
                        if (fb.get(x, y) == palColor(Pal::INK)) { lit = true; break; }
                CHECK(lit);
            }
        }
    }
    setPalTheme(0);
}

// The anchor rail: a scene cannot borrow a colour that already means something. Asking
// for one hands back the plain value ramp instead, so the rule holds in the build and
// not only in review.
void test_scene_tint_refuses_interface_colours() {
    const Pal kForbidden[] = {Pal::ACCENT, Pal::CALM, Pal::WARN, Pal::HOT};
    for (Pal p : kForbidden) CHECK(sceneTint(150, p) == sceneTone(150));
    // ...and the fragmentation pair, which no interface state has claimed, is let
    // through, otherwise the rail would be indistinguishable from a broken function.
    CHECK(sceneTint(150, Pal::FRAG_HI) != sceneTone(150));
    CHECK(sceneTint(0, Pal::FRAG_HI) == palColor(Pal::PAPER));

    // On every set, a ramp ends on its own token's hue: whichever channel leads the token
    // leads the tint, so a blue place is never a green one on a light page.
    for (int t = 0; t < kPalThemeCount; ++t) {
        setPalTheme(t);
        const Rgb565 token = palColor(Pal::NEON_LO), far = sceneTint(255, Pal::NEON_LO);
        CHECK(b8(token) > g8(token) && b8(token) > r8(token));
        CHECK(b8(far) > g8(far) && b8(far) > r8(far));
    }
    setPalTheme(0);
}

// A line on the floor runs straight to the vanishing point: there on the horizon, half way
// out half way down, and at its own column at the foot of the canvas.
void test_scene_perspective_is_a_straight_line() {
    const SceneGround g = sceneGround(kLivingBottom);
    const int midX = kActiveW / 2, midY = (g.horizonY + kActiveH) / 2;
    CHECK(sceneConverge(g, 0, g.horizonY) == midX);
    CHECK(sceneConverge(g, 0, midY) == midX / 2);
    CHECK(sceneConverge(g, 0, kActiveH) == 0);
}

// The dusk sun is cut in rows, each deeper than the last, and stops at the horizon.
void test_scene_sun_is_cut_deeper_going_down() {
    const SceneGround g = sceneGround(kLivingBottom);
    const int cx = 100, r = 40, gap = 6;
    const Framebuffer fb = drawn([&](Framebuffer& f) {
        sceneSunset(f, g, {cx, g.horizonY, r, gap}, 200, Pal::FRAG_HI);
    });
    const Rgb565 sun = sceneTint(200, Pal::FRAG_HI), paper = palColor(Pal::PAPER);
    std::vector<int> cuts;
    int depth = 0;
    for (int y = g.horizonY - r + 1; y < g.horizonY; ++y) {
        const Rgb565 c = fb.get(cx, y);
        CHECK(c == sun || c == paper);
        if (c == paper) ++depth;
        else if (depth) { cuts.push_back(depth); depth = 0; }
    }
    CHECK(cuts == (std::vector<int>{1, 2, 3, 4}));
    for (int y = g.horizonY; y < kActiveH; ++y) CHECK(fb.get(cx, y) == paper);
}

// What hangs reaches down by its own column's depth, and what stands reaches up.
void test_scene_strips_hang_and_stand() {
    static const uint8_t rows[] = {4, 9};
    const Rgb565 tone = sceneTone(150);
    const Framebuffer hung =
        drawn([&](Framebuffer& f) { sceneOverhang(f, rows, 50, 150); });
    const Framebuffer stood =
        drawn([&](Framebuffer& f) { sceneSilhouette(f, rows, 50, 150); });
    for (int i = 0; i < 2; ++i) {
        const int x = kActiveW / 4 + i * kActiveW / 2;
        for (int y = 30; y < 70; ++y) {
            CHECK((hung.get(x, y) == tone) == (y >= 50 && y < 50 + rows[i]));
            CHECK((stood.get(x, y) == tone) == (y < 50 && y >= 50 - rows[i]));
        }
    }
}

// The floor grid fans out from the vanishing point, its rows tightening toward the horizon.
void test_scene_grid_fans_and_tightens() {
    const SceneGround g = sceneGround(kLivingBottom);
    const Rgb565 tone = sceneTone(150);
    const Framebuffer fb = drawn([&](Framebuffer& f) { sceneGrid(f, g, 3, 0, 150); });
    std::vector<int> rows;
    for (int y = g.horizonY; y < kActiveH; ++y) {
        CHECK(fb.get(kActiveW / 2, y) == tone);           // the middle line falls straight
        bool across = true;
        for (int x = 0; x < kActiveW; ++x) across &= fb.get(x, y) == tone;
        if (across) rows.push_back(y);
    }
    CHECK(rows.size() > 3 && rows.front() == g.horizonY);
    for (std::size_t i = 2; i < rows.size(); ++i)
        CHECK(rows[i] - rows[i - 1] >= rows[i - 1] - rows[i - 2]);
    const int below = rows[1] + 1;
    int fan = 0;
    for (int x = 0; x < kActiveW; ++x) fan += fb.get(x, below) == tone;
    CHECK(fan >= 3 && fan < kActiveW);                    // ...and the outer two run aside
}

// Every area either names a place that exists or says it has none. This is what makes
// AreaDef::scene a fact the build checks rather than a field somebody remembers to set.
void test_every_area_names_a_real_scene() {
    for (int i = 0; i < kAreaCount; ++i) {
        const AreaDef& a = area(i);
        const int id = static_cast<int>(a.scene);
        CHECK(id >= 0 && id < sceneCount());
        if (a.scene != SceneId::None) CHECK(sceneFor(a.scene) != nullptr);
    }
    // The ladder's first area is the one every operator walks, so it is the one place
    // where "not authored yet" would actually be noticed.
    CHECK(area(0).scene != SceneId::None);
}

// Every creature on the roster is somewhere. The chain in content/content_homes.h ends
// in a locomotion, and every Locomotion answers, so this is a total function and the
// gate is what says it stayed one when a line or a mover was added.
void test_every_creature_has_a_home() {
    int homed = 0;
    for (const CreatureLine& l : kCreatureLines)
        for (int i = 0; i < l.count; ++i) {
            const SceneId s = sceneForCreature(l.rows[i]);
            CHECK(s != SceneId::None);
            CHECK(sceneFor(s) != nullptr);
            ++homed;
        }
    CHECK(homed > 0);
    // The two facts the chain is built on, stated directly: a line with a place of its
    // own overrides how its creatures move, and a line without one falls through to it.
    // Phishing walks and swims in equal measure, which is exactly why it is the override
    // that earns its keep.
    for (const LineHome& h : kLineHomes) CHECK(sceneFor(h.scene) != nullptr);
    CHECK(sceneForLocomotion(Locomotion::Swim) != sceneForLocomotion(Locomotion::Fly));
    CHECK(sceneForLocomotion(Locomotion::Ground) != sceneForLocomotion(Locomotion::Walk));
}

// A screen's own choice of place: the habitat stands the pet where it lives, and a
// fight with no area behind it is fought in the same spot. Both are what makes the
// backdrop reachable at all: a catalogue nothing draws from is a catalogue.
void test_screens_choose_a_place() {
    Game g{StartMode::Hatched, "cuttlefork"};
    CHECK(g.habitatScene() == sceneForCreature(*g.pet()));
    CHECK(g.stageScene() == g.habitatScene());   // no walk armed: fought where it lives

    // ...and the habitat actually paints it, rather than a plain field.
    Framebuffer fb(kActiveW, kActiveH);
    g.tick(0);
    g.render(fb);
    Framebuffer bare(kActiveW, kActiveH);
    drawScene(bare, g.habitatScene(), 0, sceneGround(kLivingBottom));
    // A row of the living band that no chrome and no creature reaches: the far left,
    // just under the top track, is backdrop and nothing else.
    CHECK(!regionDiffers(fb, bare, 0, kLivingTop + 2, 6, kLivingTop + 18));
}

// A fresh device owns the two it is handed and nothing else. This is the shape of the
// whole economy in one assertion: everything but the starting pair is something to go
// and get, and the picker is what says so.
void test_backgrounds_start_with_two() {
    Game g{StartMode::Hatched};
    for (const BackgroundDef& b : kBackgrounds)
        CHECK(g.backgroundOwned(b.scene) == (b.source == BackgroundSource::Start));
    // ...and the one every operator's first pet actually stands in is one of them, which
    // is what stops the starting grant being an arbitrary pair.
    CHECK(g.backgroundOwned(g.habitatScene()));
    CHECK(g.operatorRecord().backgroundPick == SceneId::None);   // AUTO until somebody chooses
}

// The four ways one is come by, each driven through the state it is derived from.
// Ownership is not written down anywhere, so what these check is the derivation.
void test_backgrounds_are_earned_by_playing() {
    Game g{StartMode::Hatched};

    // RAISE: a creature that lives there. Phishing's own place answers to the line;
    // the swimmers' answers to how they move, and both come off the same list.
    CHECK(!g.backgroundOwned(SceneId::BaitShallows));
    g.markCreatureRaised("tadpoll");
    CHECK(g.backgroundOwned(SceneId::BaitShallows));
    CHECK(!g.backgroundOwned(SceneId::KelpDrift));
    g.markCreatureRaised("cuttlefork");
    CHECK(g.backgroundOwned(SceneId::KelpDrift));

    // CLEAR: the area itself, and only the one cleared.
    CHECK(!g.backgroundOwned(area(0).scene));
    g.liveOperator().world.sectorCleared[0] = true;
    CHECK(g.backgroundOwned(area(0).scene));
    CHECK(!g.backgroundOwned(SceneId::CastleRapidscare));

    // BRACKET: one per rung, so a second win is worth something the first was not.
    CHECK(!g.backgroundOwned(SceneId::GridHorizon));
    ++g.liveOperator().tallies.tourneyWins;
    CHECK(g.backgroundOwned(SceneId::GridHorizon));
    CHECK(!g.backgroundOwned(SceneId::MainframeRow));
    ++g.liveOperator().tallies.tourneyWins;
    CHECK(g.backgroundOwned(SceneId::MainframeRow));

    // ACHIEVE: the source that scales, since every ladder on the device is a candidate
    // to pay one out. Driven through the unlock rather than through the bit, so what is
    // checked is the derivation and not the storage; and the row next to it stays shut,
    // which is what says a row is keyed on ITS achievement rather than on any of them.
    CHECK(!g.backgroundOwned(SceneId::CrtBench));
    g.unlockAchievement("RIG_ALL");
    CHECK(g.backgroundOwned(SceneId::CrtBench));
    CHECK(!g.backgroundOwned(SceneId::TheLine));
}

// A pick is refused rather than clamped, and it is what the habitat draws once taken.
// The stage is deliberately NOT the same question: an area is a fact about where the
// walk is, so it outranks an opinion about home.
void test_background_pick_drives_the_habitat() {
    Game g{StartMode::Hatched};
    CHECK(!g.setBackgroundPick(SceneId::GridHorizon));   // not earned: refused
    CHECK(g.operatorRecord().backgroundPick == SceneId::None);

    CHECK(g.setBackgroundPick(SceneId::ServerYard));     // owned from the start
    CHECK(g.habitatScene() == SceneId::ServerYard);
    CHECK(g.stageScene() == SceneId::ServerYard);        // no walk armed: home wins

    CHECK(g.setBackgroundPick(SceneId::None));           // AUTO hands it back to the pet
    CHECK(g.habitatScene() == sceneForCreature(*g.pet()));
}

// A fight on a walk is staged where the walk is, over any background picked for home: the
// area's own place, or an endless zone's.
void test_fight_on_a_walk_is_staged_where_it_is() {
    Game g{StartMode::Hatched};
    CHECK(g.setBackgroundPick(SceneId::ServerYard));
    enterWalk(g);
    CHECK(g.stageScene() == area(g.exploreWalk().sector).scene);
    CHECK(g.stageScene() != g.habitatScene());

    Game deep{StartMode::Hatched, "bruinforce"};
    CHECK(deep.setBackgroundPick(SceneId::ServerYard));
    markEveryStoryRead(deep);
    for (bool& cleared : deep.liveOperator().world.sectorCleared) cleared = true;
    enterSubmenuId(deep, SubmenuId::Expl);
    explPickCategory(deep, ExplCat::Endless);
    deep.onButton(press(Button::B));
    deep.onButton(press(Button::B));
    tapB(deep);                                      // DIVE PREP's DIVE NOW
    const EndlessZoneDef* zone = deep.exploreWalk().zone();
    CHECK(zone && zone->scene != SceneId::None && deep.stageScene() == zone->scene);
    CHECK(deep.habitatScene() == SceneId::ServerYard);
}

// The one byte this feature costs a save, and the two ways it can arrive wrong.
void test_background_pick_survives_a_reboot() {
    MemSaveStore store;
    {
        Game g{StartMode::Hatched, "paypup", &store};
        CHECK(g.setBackgroundPick(SceneId::ServerYard));
        CHECK(g.saveNow());
    }
    {
        Game g{StartMode::FreshHatch, "paypup", &store};
        CHECK(g.operatorRecord().backgroundPick == SceneId::ServerYard);
        // The picker opens on the row in use, so B alone keeps it.
        enterCfgTarget(g, CfgScreen::Background);
        tapB(g);
        CHECK(g.operatorRecord().backgroundPick == SceneId::ServerYard);
    }
    // A pick is VALIDATED on the way in, not trusted. Ownership is derived from the rest
    // of the blob, so a save naming a background this device has not earned (an edited
    // blob, or one from a device that had) lands on AUTO rather than somewhere its
    // owner has never been.
    {
        SaveData d;
        CHECK(deserializeSave(store.bytes(), d));
        d.op.backgroundPick = 10;                      // GRID HORIZON: an arena prize
        store.save(serializeSave(d));
        Game g{StartMode::FreshHatch, "paypup", &store};
        CHECK(g.operatorRecord().backgroundPick == SceneId::None);
        // ...and once the brackets that pay it have actually been taken, the same blob
        // loads as what it says, because ownership is derived.
        d.op.tourneyWins = 1;
        store.save(serializeSave(d));
        Game g2{StartMode::FreshHatch, "paypup", &store};
        CHECK(g2.operatorRecord().backgroundPick == SceneId::GridHorizon);
    }
}

// A blob from before the choice existed reads as AUTO, which is what every device drew then.
void test_background_absent_from_an_older_save_reads_as_auto() {
    SaveData d;
    std::snprintf(d.active.id, sizeof(d.active.id), "paypup");
    d.op.backgroundPick = 4;
    std::vector<uint8_t> blob = serializeSave(d);
    // Rewrite the version stamp in place, behind the 4-byte magic: the tail is still there and is
    // not read, which is what an older build does with this blob after a failed trial boot.
    blob[4] = 57; blob[5] = 0;
    SaveData back;
    CHECK(deserializeSave(blob, back));
    CHECK(back.op.backgroundPick == 0);
}

// Every row names a place that exists, and every wire is its own. A duplicate wire is
// the one mistake in this table that would silently hand somebody another background.
void test_background_rows_are_well_formed() {
    for (int i = 0; i < kBackgroundCount; ++i) {
        const BackgroundDef& b = kBackgrounds[i];
        CHECK(sceneFor(b.scene) != nullptr);
        CHECK(b.wire != 0);                        // 0 is AUTO's, and belongs to nobody
        CHECK(backgroundByWire(b.wire) == &b);
        CHECK(backgroundFor(b.scene) == &b);
        CHECK(b.name[0] != '\0' && b.earnedBy[0] != '\0');
        for (int j = 0; j < i; ++j) CHECK(kBackgrounds[j].wire != b.wire);
        // An Achieve row names a real achievement, and nothing else names one at all.
        // The first half is what stops a renamed row leaving a background nobody can
        // ever earn: there is no other way to find out, since the picker would go on
        // drawing it as LOCKED forever.
        if (b.source == BackgroundSource::Achieve) {
            CHECK(b.earnedById != nullptr);
            CHECK(achievementById(b.earnedById) != nullptr);
        } else {
            CHECK(b.earnedById == nullptr);
        }
    }
    // The picker's ownership mask is one bit per row (ui/cfg_pickers.h). A table that
    // outgrew it would fail by drawing its last rows permanently locked rather than by
    // not building, so the width is asserted here where the table is.
    CHECK(kBackgroundCount <= 32);
    CHECK(backgroundFor(SceneId::None) == nullptr);
    CHECK(backgroundByWire(0) == nullptr);
}
