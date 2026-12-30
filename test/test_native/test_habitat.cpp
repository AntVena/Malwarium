// test_habitat.cpp: native gates for what the resting pet's tricks draw
// (core/app/game/home_habitat.h and its habitat_<trick>.cpp files). When each trick comes
// round is held beside its clock in test_persistence.cpp.
#include "test_gates.h"

#include <algorithm>
#include <functional>
#include <vector>

#include "core/app/game/home_habitat.h"
#include "core/ui/worm_replicas.h"

namespace {

// Hands every borrowed form the same sheet, so a test knows whose it is looking for.
class OneFormHost : public HomeHost {
public:
    explicit OneFormHost(const SpriteData* s) : sheet_(s) {}
    const SpriteData* idleCamoSprite(int) const override { return sheet_; }

private:
    const SpriteData* sheet_;
};

// A habitat stepped by hand under one creature that never leaves its spot, so any
// difference between two frames on one beat is the trick's.
struct Shelf {
    CreatureDef creature;
    OneFormHost host{&ASSET_SPR_PET_KALICO};
    HabitatBeat pet;
    HomeHabitat habitat;
    int ceiling = kLivingTop;
    const SpriteData* sheet = &ASSET_SPR_PET_PAYPUP;   // null: only what stands around it

    explicit Shelf(RestingTrick trick, const char* id = "paypup")
        : creature(*ContentRegistry::embedded().creature(id)) {
        creature.locomotion = Locomotion::Static;
        pet.creature = &creature;
        pet.trick = trick;
        pet.inView = true;
    }
    // Step until `there`, or fail after more than any trick's whole cycle.
    bool runTo(const std::function<bool(const HomeHabitat&)>& there) {
        for (int i = 0; i < 1000; ++i) {
            habitat.step(pet, host);
            if (there(habitat)) return true;
        }
        return false;
    }
    Framebuffer frame(int beat = 0) const {
        Framebuffer fb(kActiveW, kActiveH);
        fb.clear(palColor(Pal::PAPER));
        HabitatView v;
        v.pet = pet;
        v.sprite = sheet;
        v.beat = beat;
        v.markCeiling = ceiling;
        habitat.draw(fb, v);
        return fb;
    }
};

Framebuffer plainPet() { return Shelf(RestingTrick::None).frame(); }

// `s` standing on the shelf by itself, centred and facing the way an unmoved pet does.
Framebuffer alone(const SpriteData& s, int frame) {
    Framebuffer fb(kActiveW, kActiveH);
    fb.clear(palColor(Pal::PAPER));
    const int w = s.frameW * kScaleNum / kScaleDen, h = s.h * kScaleNum / kScaleDen;
    drawSpriteUpscaled(fb, {s, frame, (kActiveW - w) / 2, kLivingBottom - h, kScaleNum, kScaleDen,
                            /*row=*/0, spriteMirrorToFace(s, Facing::Right)});
    return fb;
}

// Rows [y0, y1) hold nothing but the paper the shelf was cleared to.
bool blankRows(const Framebuffer& fb, int y0, int y1) {
    for (int y = y0; y < y1; ++y)
        for (int x = 0; x < kActiveW; ++x)
            if (fb.get(x, y) != palColor(Pal::PAPER)) return false;
    return true;
}

}  // namespace

// A disguised pet is gone from the shelf and a prop stands there in its place, a different
// one next time round.
void test_habitat_disguise_stands_a_prop_in_the_pets_place() {
    Shelf s(RestingTrick::Disguise);
    CHECK(sameFrame(s.frame(), plainPet()));
    const auto hidden = [](const HomeHabitat& h) {
        return h.disguise().stage() == DisguiseStage::Hidden && h.disguise().propFrame() == 0;
    };
    CHECK(s.runTo(hidden));
    CHECK(sameFrame(s.frame(), alone(ASSET_SPR_DISGUISE_FILE, 0)));
    CHECK(s.runTo([](const HomeHabitat& h) { return h.disguise().slot() == 1; }));
    CHECK(sameFrame(s.frame(), plainPet()));
    CHECK(s.runTo(hidden));
    CHECK(sameFrame(s.frame(), alone(ASSET_SPR_DISGUISE_FLOPPY, 0)));
}

// A tear shows on the pet going in and on the prop coming out.
void test_habitat_disguise_tears_on_the_way_in_and_out() {
    Shelf s(RestingTrick::Disguise);
    CHECK(s.runTo([](const HomeHabitat& h) { return h.disguise().torn(); }));
    CHECK(!s.habitat.disguise().showsProp());
    CHECK(!sameFrame(s.frame(3), Shelf(RestingTrick::None).frame(3)));
    CHECK(s.runTo([](const HomeHabitat& h) {
        return h.disguise().stage() == DisguiseStage::GlitchOut && h.disguise().showsProp();
    }));
    CHECK(!sameFrame(s.frame(3), alone(ASSET_SPR_DISGUISE_FILE, 0)));
}

// A mimic holds the borrowed creature alone on the shelf, and a wipe shows some of each.
void test_habitat_mimic_wipes_into_the_borrowed_creature() {
    Shelf s(RestingTrick::Shapeshift);
    // An odd beat, when the pose is off its bob and on its second frame.
    const Framebuffer borrowed = alone(ASSET_SPR_PET_KALICO, 1);
    CHECK(s.runTo([](const HomeHabitat& h) {
        return h.mimic().stage() == MimicStage::WipeIn && h.mimic().wipe() == 2;
    }));
    const Framebuffer wiping = s.frame(1);
    CHECK(!sameFrame(wiping, Shelf(RestingTrick::None).frame(1)));
    CHECK(!sameFrame(wiping, borrowed));
    CHECK(!regionDiffers(wiping, borrowed, 0, kLivingTop, kActiveW,
                         kLivingBottom - ASSET_SPR_PET_KALICO.h * kScaleNum / kScaleDen / 2 - 2));
    // The bright line stands between them, with the pet itself still below it.
    int line = -1;
    for (int y = 0; y < kLivingBottom && line < 0; ++y)
        if (wiping.get(kActiveW / 2, y) == palColor(Pal::ACCENT)) line = y;
    CHECK(line > 0);
    CHECK(!regionDiffers(wiping, borrowed, 0, 0, kActiveW, line));
    CHECK(!regionDiffers(wiping, Shelf(RestingTrick::None).frame(1), 0, line + 2, kActiveW,
                         kLivingBottom));
    CHECK(s.runTo([](const HomeHabitat& h) { return h.mimic().stage() == MimicStage::Hold; }));
    CHECK(sameFrame(s.frame(1), borrowed));
}

// A vanishing pet fades from its own colours towards the shelf behind it.
void test_habitat_vanish_thins_the_pet() {
    Shelf s(RestingTrick::Shapeshift);
    CHECK(s.runTo([](const HomeHabitat& h) { return h.vanish().active(); }));
    CHECK(s.runTo([](const HomeHabitat& h) { return h.vanish().amount() > 200; }));
    CHECK(!sameFrame(s.frame(), plainPet()));
}

// A drift repaints the pet in place: its colours change and its shape does not.
void test_habitat_drift_recolours_the_pet() {
    Shelf s(RestingTrick::None);
    s.pet.wearsBorrowedColours = true;
    CHECK(s.runTo([](const HomeHabitat& h) { return h.camo().level() == 255; }));
    const Framebuffer worn = s.frame(), plain = plainPet();
    CHECK(!sameFrame(worn, plain));
    const Rgb565 paper = palColor(Pal::PAPER);
    int moved = 0;
    for (int y = kLivingTop; y < kLivingBottom; ++y)
        for (int x = 0; x < kActiveW; ++x)
            moved += plain.get(x, y) == paper && worn.get(x, y) != paper;
    CHECK(moved == 0);
}

// A harvest draws its strands around the pet, then a silhouette in place of it, and
// neither the strands nor a skimmer's falling mail or bait reaches the words above.
void test_habitat_tricks_stay_under_the_words() {
    Shelf s(RestingTrick::Harvest);
    CHECK(s.runTo([](const HomeHabitat& h) {
        return h.harvest().stage() == HarvestStage::Stream && h.harvest().beatInStage() == 6;
    }));
    const int words = kLivingTop + 44;
    CHECK(!blankRows(s.frame(), kLivingTop, words));
    s.ceiling = words;
    CHECK(blankRows(s.frame(), kLivingTop, words));
    CHECK(!sameFrame(s.frame(), plainPet()));
    CHECK(s.runTo([](const HomeHabitat& h) { return h.harvest().stage() == HarvestStage::Hold; }));
    CHECK(!sameFrame(s.frame(), plainPet()));

    Shelf skim(RestingTrick::Skim);
    bool mailHigh = false, baitHigh = false;
    for (int i = 0; i < 2 * kIdleFeedRestBeats; ++i) {
        skim.habitat.step(skim.pet, skim.host);
        const bool mail = skim.habitat.feeding().feeding(), bait = skim.habitat.lure().active();
        if (!mail && !bait) continue;
        skim.ceiling = kLivingTop;
        const bool high = !blankRows(skim.frame(i), kLivingTop, words);
        mailHigh |= mail && high;
        baitHigh |= bait && high;
        skim.ceiling = words;
        CHECK(blankRows(skim.frame(i), kLivingTop, words));
    }
    CHECK(mailHigh);
    CHECK(baitHigh);
}

// A shapeshifter does one trick at a time, however long it rests.
void test_habitat_shapeshifter_takes_turns() {
    Shelf s(RestingTrick::Shapeshift);
    s.pet.wearsBorrowedColours = true;
    int drifts = 0, vanishes = 0, mimics = 0;
    for (int i = 0; i < 40000; ++i) {
        s.habitat.step(s.pet, s.host);
        const int drift = s.habitat.camo().level() > 0, vanish = s.habitat.vanish().active(),
                  mimic = s.habitat.mimic().active();
        CHECK(drift + vanish + mimic <= 1);
        drifts += drift;
        vanishes += vanish;
        mimics += mimic;
    }
    CHECK(drifts > 0 && vanishes > 0 && mimics > 0);
}

// Whose colours or shape a trick borrows is asked once as it begins, and is the next family's
// each time round.
void test_habitat_borrows_from_the_next_family_each_time() {
    struct AskedHost : HomeHost {
        mutable std::vector<int> slots;
        const SpriteData* idleCamoSprite(int slot) const override {
            slots.push_back(slot);
            return &ASSET_SPR_PET_KALICO;
        }
    };
    for (const bool drifts : {true, false}) {
        Shelf s(drifts ? RestingTrick::None : RestingTrick::Shapeshift);
        s.pet.wearsBorrowedColours = drifts;
        AskedHost asked;
        for (int i = 0; i < 6000 && asked.slots.size() < 3; ++i) s.habitat.step(s.pet, asked);
        CHECK(asked.slots.size() == 3);
        for (size_t i = 1; i < asked.slots.size(); ++i)
            CHECK(asked.slots[i] == asked.slots[i - 1] + 1);
    }
}

// The pet swallows a strand's digits at its edge: none is drawn across its middle.
void test_habitat_harvest_digits_end_at_the_pet() {
    Shelf s(RestingTrick::Harvest), still(RestingTrick::None);
    const int cx = kActiveW / 2, cy = kLivingBottom - logicalToActive(s.sheet->h) / 2;
    int streamed = 0;
    for (int i = 0; i < 1000 && s.habitat.harvest().stage() != HarvestStage::Hold; ++i) {
        s.habitat.step(s.pet, s.host);
        still.habitat.step(still.pet, still.host);
        if (s.habitat.harvest().stage() != HarvestStage::Stream) continue;
        const Framebuffer fb = s.frame(1), pet = still.frame(1);
        CHECK(!regionDiffers(fb, pet, cx - 3, cy - 3, cx + 4, cy + 4));
        streamed += !sameFrame(fb, pet);
    }
    CHECK(streamed > 0);
}

// A gesture is drawn under the words at the top of the screen, however tall the pet.
void test_habitat_gesture_stays_under_the_words() {
    Shelf s(RestingTrick::None);
    s.habitat.emote(Emote::Question);
    const int words = kLivingTop + 44;
    CHECK(!blankRows(s.frame(), kLivingTop, words));
    s.ceiling = words;
    CHECK(blankRows(s.frame(), kLivingTop, words));
}

// The prize tags are readable once they have settled, and one is lit while it is clicked.
void test_habitat_bait_reads_and_answers_a_click() {
    Shelf s(RestingTrick::Skim);
    CHECK(s.runTo([](const HomeHabitat& h) { return h.lure().stage() == LureStage::Dangle; }));
    const Rgb565 ink = palColor(Pal::INK), hot = palColor(Pal::HOT);
    for (const char* prize : {"WIN!", "FREE", "$$$"}) CHECK(finds(s.frame(), prize, ink));
    CHECK(s.runTo([](const HomeHabitat& h) { return h.lure().stage() == LureStage::Click; }));
    const char* const prizes[] = {"WIN!", "FREE", "$$$"};
    const int hit = s.habitat.lure().target();
    for (int i = 0; i < kIdleLureTags; ++i)
        CHECK(finds(s.frame(), prizes[i], ink) == (i != hit));
    int lit = 0;
    const Framebuffer fb = s.frame();
    for (int y = kLivingTop; y < kLivingBottom; ++y)
        for (int x = 0; x < kActiveW; ++x) lit += fb.get(x, y) == hot;
    CHECK(lit > 100);
}

// The pet bites down on its catch: its lower half, clear of the cursor, leaves the idle pose.
void test_habitat_pet_bites_what_it_reels_in() {
    Shelf s(RestingTrick::Skim, "tadpoll"), idle(RestingTrick::None, "tadpoll");
    s.sheet = idle.sheet = &ASSET_SPR_PET_TADPOLL;
    const auto lowerHalfDiffers = [&](int beat) {
        return regionDiffers(s.frame(beat), idle.frame(beat), 0, kLivingBottom - 24, kActiveW,
                             kLivingBottom);
    };
    CHECK(!lowerHalfDiffers(1));
    CHECK(s.runTo([](const HomeHabitat& h) { return h.lure().stage() == LureStage::Eat; }));
    CHECK(lowerHalfDiffers(0) || lowerHalfDiffers(1));
}

// A pet in profile is turned to the way it last walked.
void test_habitat_pet_faces_the_way_it_walked() {
    const SpriteData& sheet = ASSET_SPR_PET_TADPOLL;
    CHECK(spriteMirrorToFace(sheet, Facing::Left) != spriteMirrorToFace(sheet, Facing::Right));
    for (const Facing way : {Facing::Left, Facing::Right}) {
        Shelf s(RestingTrick::None, "tadpoll");
        s.creature.locomotion = Locomotion::Walk;
        s.sheet = &sheet;
        CHECK(s.runTo([&](const HomeHabitat& h) {
            return h.wander().offsetX() != 0 && !h.wander().travelling() &&
                   h.wander().heading() == way;
        }));
        const AnimClip* idle = s.creature.clip("idle");
        const int w = sheet.frameW * kScaleNum / kScaleDen, h = sheet.h * kScaleNum / kScaleDen;
        Framebuffer want(kActiveW, kActiveH);
        want.clear(palColor(Pal::PAPER));
        drawSpriteUpscaled(want, {sheet, idle ? idle->frameAt(1) : idleFrame(sheet, 1),
                                  (kActiveW - w) / 2 +
                                      logicalToActive(s.habitat.wander().offsetX()),
                                  kLivingBottom - h, kScaleNum, kScaleDen, idle ? idle->row : 0,
                                  spriteMirrorToFace(sheet, way)});
        CHECK(sameFrame(s.frame(1), want));
    }
}

// The copies stand beside the pet, one more for each, and a fork's extras join them.
void test_habitat_copies_stand_beside_the_pet() {
    Shelf s(RestingTrick::None);
    s.pet.replicates = true;
    int last = 0;
    for (int copies = 0; copies <= kWormReplicaSlots; ++copies) {
        s.pet.companions = copies;
        const Framebuffer fb = s.frame(), bare = plainPet();
        int changed = 0;
        for (int y = kLivingTop; y < kLivingBottom; ++y)
            for (int x = 0; x < kActiveW; ++x) changed += fb.get(x, y) != bare.get(x, y);
        CHECK(copies == 0 ? changed == 0 : changed > last);
        last = changed;
    }
    s.pet.companions = 0;
    CHECK(s.runTo([](const HomeHabitat& h) { return h.fork().stage() == ForkStage::Look; }));
    CHECK(!sameFrame(s.frame(), plainPet()));
}

// The byte the copies pass along shows while it is in the air.
void test_habitat_byte_flies_between_the_copies() {
    Shelf s(RestingTrick::None);
    s.pet.companions = 2;
    const Framebuffer still = s.frame();
    CHECK(s.runTo([](const HomeHabitat& h) {
        return h.relay().hop() == 1 && h.relay().chomping() < 0;
    }));
    CHECK(!sameFrame(s.frame(), still));
}

// The copy that catches the byte chomps with its attack frames, and the rest go on idling.
void test_habitat_copy_chomps_what_it_catches() {
    Shelf s(RestingTrick::None);
    s.sheet = nullptr;
    s.pet.companions = 2;
    CHECK(s.runTo([](const HomeHabitat& h) {
        return h.relay().hop() < 0 && h.relay().chomping() == 1;   // the last to catch it
    }));
    for (int beat : {0, 1}) {
        Framebuffer want(kActiveW, kActiveH);
        want.clear(palColor(Pal::PAPER));
        const int seat = kReplicaSlotW, mid = kActiveW / 2;
        drawReplica(want, {ASSET_SPR_WORM_REPLICA_ATTACK, kReplicaIdleFrame + beat, mid + seat,
                           kLivingBottom});
        drawReplica(want, {ASSET_SPR_WORM_REPLICA_DEFEND, kReplicaAttackFrame + beat, mid - seat,
                           kLivingBottom});
        CHECK(sameFrame(s.frame(beat), want));
    }
}

// The byte is a block on an arc over the shelf, with smaller dots behind it, and it is not drawn
// flying to a copy that has gone.
void test_habitat_byte_is_a_block_with_a_trail() {
    const auto inkOver = [](const Framebuffer& fb) {
        const int top = kLivingBottom - ASSET_SPR_WORM_REPLICA_ATTACK.h * kScaleNum / kScaleDen;
        int n = 0;
        for (int y = kLivingTop; y < top - 6; ++y)
            for (int x = 0; x < kActiveW; ++x) n += fb.get(x, y) == palColor(Pal::INK);
        return n;
    };
    for (int hop : {0, 1}) {
        Shelf s(RestingTrick::None);
        s.sheet = nullptr;
        s.pet.companions = 2;
        CHECK(s.runTo([&](const HomeHabitat& h) {
            return h.relay().hop() == hop && h.relay().beatInHop() == 1;   // the top of the arc
        }));
        const int block = 6 * 6, dot = 2 * 2;
        CHECK(inkOver(s.frame()) >= block && inkOver(s.frame()) <= block + 3 * dot);
        s.pet.companions = hop;
        CHECK(inkOver(s.frame()) == 0);
    }
}

// A burst's extras crawl out from the pet to seats either side of it.
void test_habitat_extras_crawl_out_from_the_pet() {
    Shelf s(RestingTrick::None);
    s.sheet = nullptr;
    s.pet.replicates = true;
    CHECK(blankRows(s.frame(), kLivingTop, kLivingBottom));
    const auto spread = [&] {
        const Framebuffer fb = s.frame();
        int x0 = kActiveW, x1 = 0;
        for (int y = kLivingTop; y < kLivingBottom; ++y)
            for (int x = 0; x < kActiveW; ++x)
                if (fb.get(x, y) != palColor(Pal::PAPER)) {
                    x0 = std::min(x0, x);
                    x1 = std::max(x1, x);
                }
        return x1 - x0;
    };
    CHECK(s.runTo([](const HomeHabitat& h) { return h.fork().stage() == ForkStage::Spawn; }));
    const int early = spread();
    CHECK(early > 0);
    int late = 0;
    while (s.habitat.fork().stage() == ForkStage::Spawn) {
        late = spread();
        s.habitat.step(s.pet, s.host);
    }
    CHECK(late > early);
}

// Two copies wander apart rather than marching in step.
void test_habitat_copies_walk_their_own_ways() {
    Shelf s(RestingTrick::None);
    s.creature.locomotion = Locomotion::Walk;
    s.pet.companions = 2;
    const auto firstLit = [](const Framebuffer& fb, int x0, int x1) {
        for (int x = x0; x < x1; ++x)
            for (int y = kLivingTop; y < kLivingBottom; ++y)
                if (fb.get(x, y) != palColor(Pal::PAPER)) return x;
        return x1;
    };
    s.sheet = nullptr;
    constexpr int kMid = kActiveW / 2;
    int least = kActiveW, most = 0;
    for (int i = 0; i < kIdleRelayRestBeats - 1; ++i) {
        s.habitat.step(s.pet, s.host);
        const Framebuffer fb = s.frame();
        // Only while each keeps to its own half, clear of the edges that would stop it.
        if (firstLit(fb, kMid - 2, kMid + 2) != kMid + 2 || firstLit(fb, 0, 4) != 4 ||
            firstLit(fb, kActiveW - 4, kActiveW) != kActiveW)
            continue;
        const int gap = firstLit(fb, kMid, kActiveW) - firstLit(fb, 0, kMid);
        least = std::min(least, gap);
        most = std::max(most, gap);
    }
    CHECK(most > least);
}

// The fake login goes up on the caption row, so it waits for that row and the ones under it.
void test_home_login_gag_needs_the_caption_row() {
    Game g{StartMode::Hatched, "tadpoll"};
    g.setCareAlerts(false);
    tapA(g);   // the first summon retires the nudge that would hold the row
    tapC(g);
    uint32_t t = 0;
    const auto typed = [&] {
        const IdleFeeding& f = g.home().feeding();
        return f.stage() == FeedStage::Login && f.loginStep() == LoginStep::Granted;
    };
    for (int i = 0; i < 1000 && !typed(); ++i) g.tick(t += kHeartbeatMs);
    CHECK(typed());
    const auto shown = [&] {
        Framebuffer fb(kActiveW, kActiveH);
        g.render(fb);
        return finds(fb, "TADP0LL", palColor(Pal::INK));
    };
    CHECK(g.nav() == Game::Nav::Idle);
    CHECK(shown());
    // On a device whose menu was never opened the row says how to open it.
    const auto seen = g.operatorRecord().reveals.tipsSeen;
    g.liveOperator().reveals.tipsSeen = {};
    CHECK(!shown() && shows(g, "PRESS A FOR MENU"));
    g.liveOperator().reveals.tipsSeen = seen;
    g.livePet().grants.restorePoint = RestorePoint::Armed;
    CHECK(!shown());
    g.livePet().grants.restorePoint = RestorePoint::Spent;
    CHECK(shown());
    tapA(g);
    CHECK(g.nav() == Game::Nav::Cursor);
    CHECK(!shown());

    // The capture badge stands beside the box, so it holds the login off too.
    Game hot{StartMode::Hatched, "tadpoll"};
    hot.setCareAlerts(false);
    tapA(hot);
    for (t = 0; !hot.home().feeding().squatted() && t < 1000u * kHeartbeatMs;)
        hot.tick(t += kHeartbeatMs);
    const auto squats = [&] {
        Framebuffer fb(kActiveW, kActiveH);
        hot.render(fb);
        return finds(fb, "TADP0LL", palColor(Pal::HOT)) || finds(fb, "0", palColor(Pal::HOT));
    };
    CHECK(squats());
    const uint8_t bssid[6] = {1, 2, 3, 4, 5, 6};
    hot.setAuditMode(AuditMode::ScanCapture);
    hot.registerHandshake(bssid);
    CHECK(!squats());
}
