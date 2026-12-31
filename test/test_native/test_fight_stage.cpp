// test_fight_stage.cpp: native gates for the bodies on the fight's stage and what is drawn
// round them (core/ui/combat_stage.h): who stands where, in which pose, wearing what.
//
// A body is checked against the same sprite drawn by hand at the seat the gate names, so a wrong
// frame, mirror, offset or ink fails as itself.
#include "fight_bout.h"

#include "core/render/absorb.h"
#include "core/render/camo.h"
#include "core/render/glitch.h"
#include "core/render/shred.h"
#include "core/model/flock.h"
#include "core/ui/combat_cues.h"
#include "core/ui/swarm_view.h"
#include "core/ui/theme.h"
#include "core/ui/worm_replicas.h"
#include "generated/assets.h"

namespace {

constexpr int kShelf = kCombatSpriteShelf;
constexpr int kSwingLunge = 12;   // how far a swing steps in on the beat it lands

bool alike(const Framebuffer& got, const Framebuffer& want, int x0, int x1,
           int y0 = kShelf - 64, int y1 = kShelf) {
    return !regionDiffers(got, want, std::max(0, x0), y0, std::min<int>(kActiveW, x1), y1);
}
CombatStage stageOf(const Bout& b) { return combatStage(b.v.playerSprite, b.v.enemySprite); }

// `s` at 1/1 on the shelf, its drawing starting at `x`, mirrored if `flipped`.
PlacedSprite standing(const SpriteData& s, int x, int frame = 0, int row = 0,
                      bool flipped = false) {
    const Mirror m = flipped ? Mirror::Flipped : Mirror::None;
    return {s, frame, x - spriteContentX0(s, m), kShelf - s.h, 1, 1, row, m};
}
bool strikeBy(Combat& c, bool player) {
    for (int i = 0; i < 80; ++i) {
        c.step();
        if (c.lastWasStrike() && c.lastByPlayer() == player && c.lastDamage() > 0) return true;
    }
    return false;
}
Bout pairOf(const char* pet, const char* rival) {
    Bout b;
    b.v.playerSprite = content().sprite(pet);
    b.v.enemySprite = content().sprite(rival);
    b.player.maxHealth = b.player.health = b.enemy.maxHealth = b.enemy.health = 900;
    b.v.hitBeat = 30;   // nothing has just landed
    return b;
}
int count(const Framebuffer& fb, Pal p, int x0, int x1) {
    int n = 0;
    for (int y = kShelf - 128; y < kShelf; ++y)
        for (int x = std::max(0, x0); x < std::min<int>(kActiveW, x1); ++x)
            n += fb.get(x, y) == palColor(p);
    return n;
}

}  // namespace

// --- Gate: every fighter in the game stands whole on the stage, against any other ---
void test_stage_fits_any_two_fighters() {
    std::vector<const SpriteData*> pets{nullptr}, all{nullptr};
    int bosses = 0;
    for (const auto& a : kAssetTable) {
        const std::string name = a.name;
        const bool pet = name.rfind("SPR_PET_", 0) == 0, boss = name.rfind("SPR_BOSS_", 0) == 0;
        if (pet) pets.push_back(a.data);
        if (pet || boss || name.rfind("SPR_MALBEAST_", 0) == 0) all.push_back(a.data);
        bosses += boss;
    }
    CHECK(pets.size() > 20 && bosses > 10);
    int roomy = 0;
    for (const SpriteData* l : pets)
        for (const SpriteData* r : all) {
            const CombatStage st = combatStage(l, r);
            CHECK(st.localX >= 2 && st.rivalX + st.rivalW <= kActiveW - 2);
            CHECK(st.localX + st.localW == st.laneX && st.laneX + st.laneW == st.rivalX);
            CHECK(st.laneW >= ASSET_UI_STRIKE_COMMON.frameW);
            CHECK(st.laneW <= 84);
            roomy += st.laneW == 84;
        }
    CHECK(roomy > 0);
}

// --- Gate: a fighter at rest stands in its seat, in its own idle, looking at the other ---
void test_stage_idle_bodies_face_each_other() {
    // One sheet drawn looking each way in each seat, so each seat turns one and not the other.
    for (const char* pet : {"goliauth", "leatherbackdoor"})
        for (const char* rival : {"leatherbackdoor", "goliauth"}) {
            const CreatureDef* mine = content().creature(pet);
            const CreatureDef* theirs = content().creature(rival);
            Bout b = pairOf("SPR_PET_PAYPUP", "SPR_PET_PINGCUB");
            b.v.playerSprite = content().creatureSprite(*mine);
            b.v.enemySprite = content().creatureSprite(*theirs);
            b.player.creature = mine;
            b.enemy.creature = theirs;
            const CombatStage st = stageOf(b);
            const Combat c = b.fight();
            for (int beat : {0, 1, 2, 5}) {
                b.v.animBeat = beat;
                const AnimClip* lp = mine->clip("idle");
                const AnimClip* rp = theirs->clip("idle");
                CHECK(lp && rp);
                const SpriteData &ls = *b.v.playerSprite, &rs = *b.v.enemySprite;
                const Framebuffer want = drawn([&](Framebuffer& f) {
                    drawSpriteUpscaled(f, standing(ls, st.localX, lp->frameAt(beat), lp->row,
                                                   ls.facing == Facing::Left));
                    drawSpriteUpscaled(f, standing(rs, st.rivalX, rp->frameAt(beat), rp->row,
                                                   rs.facing == Facing::Right));
                });
                CHECK(alike(b.draw(c), want, 0, kActiveW));
            }
        }
}

// --- Gate: a blow steps its striker in, its target back, and lights the target alone ---
void test_stage_blow_moves_both_bodies() {
    for (const bool byPet : {true, false}) {
        Bout b = pairOf("SPR_PET_CROAKEN", "SPR_PET_CLICKBAIT");
        b.player.creature = content().creature("croaken");
        b.enemy.creature = content().creature("clickbait");
        CHECK(b.player.creature && b.enemy.creature);
        Combat c = b.fight();
        CHECK(strikeBy(c, byPet));
        b.v.hitBeat = 0;
        const CombatStage st = stageOf(b);
        const int dir = byPet ? kSwingLunge : -kSwingLunge;
        const auto body = [&](bool pet) {
            const bool strikes = pet == byPet;
            const Combatant& who = pet ? b.player : b.enemy;
            const SpriteData& s = pet ? *b.v.playerSprite : *b.v.enemySprite;
            const AnimClip* pose = who.creature->clip(strikes ? "attack" : "idle");
            if (!pose) pose = who.creature->clip("idle");
            const PlacedSprite at =
                standing(s, (pet ? st.localX : st.rivalX) + dir, pose->frameAt(0), pose->row,
                         s.facing == (pet ? Facing::Left : Facing::Right));
            return drawn([&](Framebuffer& f) {
                if (strikes) drawSpriteUpscaled(f, at);
                else drawSpriteFlash(f, at, {palColor(Pal::INK), 200});
            });
        };
        const Framebuffer got = b.draw(c);
        // Up to the lane, where the strike mark is drawn over whoever has stepped into it.
        // Under the head, where the damage is written.
        CHECK(alike(got, body(true), 0, st.laneX, kShelf - 40));
        CHECK(alike(got, body(false), st.rivalX, kActiveW, kShelf - 40));
    }
}

// --- Gate: a wild and a boss tear in bursts; a pet and the training dummy never do ---
void test_stage_only_the_corrupted_tear() {
    struct Case { const char* sprite; bool tears; };
    for (const Case& k : {Case{"SPR_MALBEAST_FUZZARD", true}, Case{"SPR_BOSS_NIMDA", true},
                          Case{"SPR_DUMMY", false}, Case{"SPR_PET_PINGCUB", false}}) {
        Bout b = pairOf("SPR_PET_PAYPUP", k.sprite);
        b.enemy.spriteName = k.sprite;
        const SpriteData& s = *b.v.enemySprite;
        const CombatStage st = stageOf(b);
        const PlacedSprite at = standing(s, st.rivalX, 0, 0, s.facing == Facing::Right);
        const Combat c = b.fight();
        int torn = 0;
        for (int beat = 0; beat < kGlitchBurstPeriod; beat += s.rows > 1 ? 1 : 2) {
            b.v.animBeat = beat;
            const bool burst = k.tears && glitchBurst(beat);
            torn += burst;
            const Framebuffer want = drawn([&](Framebuffer& f) {
                if (burst)
                    drawSpriteGlitch(f, at, palColor(Pal::INK), palColor(Pal::HOT),
                                     static_cast<uint8_t>(beat * 32));
                else if (idleFrame(s, beat) == 0 || s.rows > 1) drawSpriteUpscaled(f, at);
            });
            if (s.rows > 1 || idleFrame(s, beat) == 0)
                CHECK(alike(b.draw(c), want, st.rivalX, kActiveW));
        }
        CHECK((torn > 0) == k.tears);
    }
}

// --- Gate: a disguised pet that is hit flashes in the colours it borrowed ---
void test_stage_hit_shows_through_a_disguise() {
    Bout b = pairOf("SPR_PET_PAYPUP", "SPR_PET_PINGCUB");
    b.v.camo.level = 255;
    b.v.camo.ramp = camoRampFrom(*b.v.enemySprite);
    CHECK(!b.v.camo.ramp.empty());
    Combat c = b.fight();
    const CombatStage st = stageOf(b);
    CHECK(strikeBy(c, false));
    b.v.hitBeat = 0;
    const Framebuffer want = drawn([&](Framebuffer& f) {
        drawSpriteCamo(f, standing(*b.v.playerSprite, st.localX - kSwingLunge),
                       {b.v.camo.ramp, 255, &b.v.camo.leaving}, {palColor(Pal::INK), 200});
    });
    CHECK(alike(b.draw(c), want, 0, st.laneX, kShelf - 40));
}

// --- Gate: a new ransom flares dark, white, green, for six beats, and never leaves the screen ---
void test_stage_worked_up_swells_and_settles() {
    for (const bool pet : {true, false}) {
        Bout b = pairOf("SPR_PET_GOLIAUTH", "SPR_PET_GOLIAUTH");
        Combatant& holder = pet ? b.player : b.enemy;
        Combatant& victim = pet ? b.enemy : b.player;
        holder = mkCombatant(content(), "HOLDER", 400, 10, {"aes_lockbox"});
        holder.setLine(content(), "ransomware");
        holder.stage = Stage::Daemon;
        victim = mkCombatant(content(), "VICTIM", 400, 13, {"packet_storm"});
        Combat c = b.fight();
        for (int i = 0; i < 60 && !c.lastProvoked().happened; ++i) c.step();
        CHECK(c.lastProvoked().happened && c.lastProvoked().onPlayer == pet);
        const Pal tones[] = {Pal::INK_DIM, Pal::DECRYPTION_WHITE, Pal::DECRYPTION_GREEN,
                             Pal::DECRYPTION_WHITE, Pal::DECRYPTION_GREEN,
                             Pal::DECRYPTION_WHITE};
        const int own = pet ? 0 : kActiveW / 2;
        for (int beat = 0; beat < 6; ++beat) {
            b.v.hitBeat = beat;
            const Framebuffer fb = b.draw(c);
            CHECK(count(fb, tones[beat], own, own + kActiveW / 2) > 500);
            CHECK(count(fb, tones[beat], 0, 2) == 0);
            CHECK(count(fb, tones[beat], kActiveW - 2, kActiveW) == 0);
        }
        b.v.hitBeat = 6;
        const Framebuffer after = b.draw(c);
        CHECK(count(after, Pal::DECRYPTION_GREEN, 0, kActiveW) == 0);
    }
}

// --- Gate: a flock that is struck lights up ---
void test_stage_struck_flock_lights_up() {
    Bout b = pairOf("SPR_PET_PAYPUP", "SPR_PET_PINGCUB");
    b.v.enemySprite = nullptr;
    Flock flock;
    flock.reset(kFlockMax, kSwarmSeatW, kSwarmSeatH);
    const SwarmView body = swarmViewOf(flock);
    b.v.rivalSwarm = &body;
    const CombatStage st = stageOf(b);
    Combat c = b.fight();
    CHECK(strikeBy(c, true));
    const auto flockIn = [&](Pal ink, int push) {
        return drawn([&](Framebuffer& f) {
            drawSwarm(f, body, {st.rivalX + push, kShelf - kSwarmSeatH, kSwarmSeatW, kSwarmSeatH},
                      {palColor(ink), palColor(Pal::INK_DIM)});
        });
    };
    CHECK(alike(b.draw(c), flockIn(Pal::ACCENT, 0), st.rivalX, kActiveW));
    b.v.hitBeat = 0;
    CHECK(alike(b.draw(c), flockIn(Pal::INK, kSwingLunge), st.rivalX, kActiveW, kShelf - 40,
                kShelf - 17));
}

// --- Gate: the beaten rival comes apart by the outro's own clock, into the pet or away ---
void test_stage_outro_takes_the_rival_apart() {
    Bout b = pairOf("SPR_PET_PAYPUP", "SPR_PET_PINGCUB");
    const CombatStage st = stageOf(b);
    const SpriteData& mine = *b.v.playerSprite;
    const PlacedSprite rival = standing(*b.v.enemySprite, st.rivalX);
    const Combat c = b.fight();
    for (int beat = 0; beat < kAbsorbLeadBeats + kAbsorbBeats; ++beat) {
        const AbsorbPhase phase = absorbPhase(beat, kAbsorbLeadBeats, kAbsorbBeats);
        b.v.outro = {CombatOutro::Kind::Shred, beat};
        CHECK(alike(b.draw(c), drawn([&](Framebuffer& f) {
                        drawShred(f, rival, palColor(Pal::INK), phase.progress);
                    }), st.laneX, kActiveW));
        // Drawn into the middle of the pet, which stands in front of what it eats and glows.
        b.v.outro = {CombatOutro::Kind::Absorb, beat};
        CHECK(alike(b.draw(c), drawn([&](Framebuffer& f) {
                        drawAbsorb(f, rival, {st.localX + st.localW / 2, kShelf - mine.h / 2,
                                              palColor(Pal::ACCENT), phase.progress, 255});
                        drawSpriteFlash(f, standing(mine, st.localX),
                                        {palColor(Pal::ACCENT), phase.flash});
                    }), 0, kActiveW));
    }
    // A pet mid-charge keeps its glow until the meal's is the brighter.
    b.player = mkCombatant(content(), "PET", 900, 30, {"runaway_fork"});
    Combat charging = b.fight();
    for (int i = 0; i < 30 && charging.player().channelMoveIdx < 0; ++i) charging.step();
    CHECK(charging.player().channelMoveIdx >= 0);
    b.v.outro = {CombatOutro::Kind::Absorb, 0};
    b.v.animBeat = 6;
    CHECK(alike(b.draw(charging), drawn([&](Framebuffer& f) {
                    drawSpriteFlash(f, standing(mine, st.localX),
                                    {palColor(Pal::WARN), 180 * 7 / 8});
                }), 0, st.laneX, kShelf - mine.h));
}

// --- Gate: a worm's defenders stand before it, its attackers are on the rival, and both chomp with it ---
void test_stage_copies_rank_up_before_their_worm() {
    const SpriteData &fang = ASSET_SPR_WORM_REPLICA_ATTACK, &wall = ASSET_SPR_WORM_REPLICA_DEFEND;
    for (const char* body : {"", "SPR_PET_GOLIAUTH"})
        for (const bool pet : {true, false}) {
            Bout b = pairOf(body, body);
            (pet ? b.player : b.enemy).wormReplicaCount = 2;
            (pet ? b.player : b.enemy).wormReplicas[0] = {false, 9, 9, 0};
            (pet ? b.player : b.enemy).wormReplicas[1] = {true, 9, 9, 0};
            const CombatStage st = stageOf(b);
            // A rank is a sixth of the parent, and never so little that two copies merge.
            const int span = std::max(st.localW / 6, 9);
            const int front = pet ? st.laneX : st.rivalX, back = pet ? -1 : 1;
            const auto expect = [&](int frame) {
                Bout alone = b;
                alone.player.wormReplicaCount = alone.enemy.wormReplicaCount = 0;
                Framebuffer f = alone.draw();
                drawReplica(f, {wall, frame, front + back * (span / 2), kShelf, 1, 1});
                const int across = st.localW * 30 / 100;
                drawReplica(f, {fang, frame, pet ? st.rivalX + across : st.laneX - across, kShelf,
                                1, 1});
                return f;
            };
            CHECK(alike(b.draw(), expect(kReplicaIdleFrame), 0, kActiveW));
            b.v.animBeat = 1;
            CHECK(alike(b.draw(), expect(kReplicaIdleFrame + 1), 0, kActiveW));
        }

    // The parent's swing is its copies' swing.
    Bout b = pairOf("", "");
    b.player.wormReplicas[0] = {true, 900, 900, 0};
    b.player.wormReplicaCount = 1;
    Combat c = b.fight();
    CHECK(strikeBy(c, true) && c.player().wormReplicaCount == 1);
    const CombatStage st = stageOf(b);
    b.v.hitBeat = 0;
    const Framebuffer want = drawn([&](Framebuffer& f) {
        drawReplica(f, {wall, kReplicaAttackFrame, st.laneX - 4, kShelf, 1, 1});
    });
    CHECK(alike(b.draw(c), want, 0, st.laneX - 2, kShelf - 8));
}

// What the swarm took, floated over the worm of an empty seat.
static void writeSwarmed(Framebuffer& f, const Combat& c, const CombatStage& st, int beat) {
    const std::string took = fmt("SWARM %d", c.lastDamage());
    if (beat < 6)
        drawText(f, st.localX + st.localW / 2 - textWidth(took.c_str()) / 2, kShelf - 6 - 2 * beat,
                 took.c_str(), palColor(Pal::ACCENT));
}

// --- Gate: a destroyed copy dissolves as the kind it was, for the length of the hit ---
void test_stage_lost_copy_dissolves_as_itself() {
    for (const bool wall : {true, false}) {
        Bout b = pairOf("", "");
        b.player = mkCombatant(content(), "PET", 400, 10, {"checksum_guard"});
        b.player.setLine(content(), "worm");
        b.player.stage = Stage::Daemon;
        b.player.wormReplicas[b.player.wormReplicaCount++] = {wall, 1, 1, 4};
        b.enemy = mkCombatant(content(), "RIVAL", 400, 13, {"buffer_overflow"});
        Combat c = b.fight();
        for (int i = 0; i < 80 && !c.lastWormKill().happened(); ++i) c.step();
        CHECK(c.lastWormKill().happened() && (c.lastWormKill().defenders > 0) == wall);
        CHECK(c.player().wormReplicaCount == 0);
        const CombatStage st = stageOf(b);
        const SpriteData& s = wall ? ASSET_SPR_WORM_REPLICA_DEFEND
                                   : ASSET_SPR_WORM_REPLICA_ATTACK;
        const int cx = wall ? st.laneX - 4 : st.rivalX + st.rivalW * 30 / 100;
        for (int beat = 0; beat < 6; ++beat) {
            b.v.hitBeat = b.v.animBeat = beat;
            const Framebuffer want = drawn([&](Framebuffer& f) {
                if (beat < 4)
                    drawReplica(f, {s, kReplicaDeathFrame + (beat & 1), cx, kShelf, 1, 1});
                writeSwarmed(f, c, st, beat);
            });
            CHECK(alike(b.draw(c), want, cx - 4, cx + 4, kShelf - 8));
        }
    }
}

// --- Gate: a copy lost beside another dissolves at the back of the rank, and only it ---
void test_stage_lost_copy_leaves_the_rest_standing() {
    Bout b = pairOf("", "");
    b.player = mkCombatant(content(), "PET", 4000, 10, {"checksum_guard"});
    b.player.stage = Stage::Daemon;
    b.player.wormReplicas[0] = {true, 9000, 9000, 0};
    b.player.wormReplicas[1] = {false, 1, 1, 4};
    b.player.wormReplicaCount = 2;
    b.enemy = mkCombatant(content(), "RIVAL", 400, 13, {"buffer_overflow"});
    Combat c = b.fight();
    for (int i = 0; i < 200 && !c.lastWormKill().happened(); ++i) c.step();
    CHECK(c.lastWormKill().happened() && c.player().wormReplicaCount == 1);
    CHECK(c.player().wormReplicas[0].defender);
    const CombatStage st = stageOf(b);
    const Framebuffer rank = drawn([&](Framebuffer& f) {
        drawReplica(f, {ASSET_SPR_WORM_REPLICA_DEFEND, kReplicaIdleFrame + 1, st.laneX - 4, kShelf,
                        1, 1});
    });
    b.v.animBeat = 1;
    b.v.hitBeat = -1;                               // the blow has been shown
    CHECK(alike(b.draw(c), rank, st.laneX - 26, st.laneX, kShelf - 8));
    b.v.hitBeat = 1;                                // ...and while it is, the one behind goes
    const Framebuffer standing = drawn([&](Framebuffer& f) {
        drawReplica(f, {ASSET_SPR_WORM_REPLICA_DEFEND, kReplicaIdleFrame + 1, st.laneX - 4, kShelf,
                        1, 1});
        writeSwarmed(f, c, st, 1);
    });
    CHECK(alike(b.draw(c), standing, 0, st.laneX, kShelf - 8));
    const int lost = st.rivalX + st.rivalW * 30 / 100;
    CHECK(!alike(b.draw(c), standing, lost - 4, lost + 4, kShelf - 8));
}

// --- Gate: the strike mark crosses the lane, fading, turned the way the blow goes ---
void test_stage_strike_mark_crosses_and_fades() {
    for (const bool byPet : {true, false}) {
        Bout b = pairOf("", "");   // empty seats, so the lane holds the mark alone
        Combat c = b.fight();
        const CombatStage st = stageOf(b);
        int frames = 0;
        for (int blow = 0; blow < 2; ++blow) {
            CHECK(strikeBy(c, byPet));
            const StrikeMark mark =
                strikeMark(content(), byPet ? c.player() : c.enemy(), c.strikeCount());
            const SpriteData& s = *mark.sheet;
            frames |= 1 << mark.variant;
            const int far = st.laneW - s.frameW;
            for (int beat = 0; beat < 9; ++beat) {
                b.v.hitBeat = beat;
                const int x = st.laneX + (byPet ? far * beat / 3 : far - far * beat / 3);
                const Framebuffer want = drawn([&](Framebuffer& f) {
                    if (beat < 4)
                        drawSpriteTinted(
                            f, {s, mark.variant, x, kShelf - 26 - s.h / 2, 1, 1, 0,
                                spriteMirrorToFace(s, byPet ? Facing::Right : Facing::Left)},
                            palColor(Pal::INK), static_cast<uint8_t>(255 * (4 - beat) / 4));
                });
                CHECK(alike(b.draw(c), want, st.laneX, st.rivalX, kShelf - 48));
                if (beat >= 4) CHECK(alike(b.draw(c), want, 0, kActiveW, kShelf - 48, kShelf - 17));
            }
        }
        CHECK(frames != 0);
    }
}

// --- Gate: a turn nobody swings in draws no strike mark ---
void test_stage_no_mark_without_a_swing() {
    Bout b = pairOf("", "");
    b.player = mkCombatant(content(), "PET", 900, 20, {"checksum_guard"});
    b.enemy = mkCombatant(content(), "RIVAL", 900, 1, {"checksum_guard"});
    Combat c = b.fight();
    c.step();
    CHECK(!c.lastWasStrike());
    const CombatStage st = stageOf(b);
    b.v.hitBeat = 0;
    CHECK(alike(b.draw(c), drawn([](Framebuffer&) {}), st.laneX, st.rivalX));
}

// --- Gate: a number over a thin fighter at either edge stays on the screen ---
void test_stage_damage_stays_on_the_screen() {
    for (const bool petHit : {true, false}) {
        Bout b = petHit ? pairOf("SPR_PET_CACHEMUTT", "SPR_BOSS_MIRAI")
                        : pairOf("SPR_PET_BREECHEETAH", "SPR_PET_CACHEMUTT");
        Combatant& hit = petHit ? b.player : b.enemy;
        Combatant& hitter = petHit ? b.enemy : b.player;
        hit = mkCombatant(content(), "THIN", 9000, 1, {"checksum_guard"});
        hitter = mkCombatant(content(), "WIDE", 9000, 20, {"buffer_overflow"});
        hitter.powerMultPct = 9000;
        Combat c = b.fight();
        CHECK(strikeBy(c, !petHit) && c.lastDamage() >= 100);
        b.v.hitBeat = 0;
        const std::string dmg = fmt("-%d", c.lastDamage());
        int x = 0;
        CHECK(finds(b.draw(c), dmg.c_str(), palColor(Pal::HOT), &x));
        CHECK(x >= kMargin && x + textWidth(dmg.c_str()) <= kActiveW - kMargin);
    }
}

// --- Gate: conditions line up under their fighter, and a rival's brace is not given away ---
void test_stage_conditions_line_up_in_their_inks() {
    Bout b = pairOf("SPR_PET_GOLIAUTH", "SPR_PET_GOLIAUTH");
    b.player.dotTurnsLeft = 3;
    b.player.dotPerTurn = 2;
    b.player.guard = 5;
    b.enemy.guard = 5;
    const CombatStage st = stageOf(b);
    const CombatStatusStrip strip = combatStatusStrip(b.player, StripBrace::Shown);
    CHECK(strip.n == 2 && combatVsColor(strip.k[0]) != combatVsColor(strip.k[1]));
    const Framebuffer want = drawn([&](Framebuffer& f) {
        for (int i = 0; i < strip.n; ++i)
            if (const SpriteData* g = combatVsGlyph(strip.k[i]))
                drawSpriteTinted(f, *g, 0, st.localX + i * kFontAdvance, kCombatStatusY,
                                 combatVsColor(strip.k[i]));
    });
    CHECK(alike(b.draw(), want, 0, kActiveW, kCombatStatusY, kCombatStatusY + 8));
}
