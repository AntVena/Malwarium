// test_achievement_plate.cpp: native gates for the unlock announcement
// (core/ui/achievement_plate.h): what its three lines say, how long they need, and how the
// plate arrives.
//
// One slice of the native suite; see test_gates.h for the shared fixtures and
// test_main.cpp for the roster that runs these.
#include "test_gates.h"

#include "core/ui/achievement_plate.h"
#include "core/ui/widgets.h"

namespace {

const char* const kLong = "A NAME FAR TOO LONG TO FIT ON ANY PLATE";
constexpr int kPlateTop = kLivingTop + 42, kPlateBottom = kPlateTop + 38;

AchPlateCopy copy(const char* name, const char* reward) {
    AchPlateCopy c;
    c.kicker = "ACHIEVEMENT";
    std::snprintf(c.name, sizeof(c.name), "%s", name);
    std::snprintf(c.reward, sizeof(c.reward), "%s", reward);
    return c;
}
Framebuffer plate(const AchPlateCopy& c, int age) {
    return drawn([&](Framebuffer& fb) { drawAchPlate(fb, c, age); });
}
bool rowIs(const Framebuffer& fb, int y, Pal p) {
    for (int x = 0; x < kActiveW; ++x)
        if (fb.get(x, y) != palColor(p)) return false;
    return true;
}
int plateRows(const Framebuffer& fb) {
    int n = 0;
    for (int y = 0; y < kActiveH; ++y) n += fb.get(0, y) != palColor(Pal::PAPER);
    return n;
}

}  // namespace

// --- Gate: the third line names what was paid ---
void test_ach_plate_names_every_reward() {
    const ContentRegistry reg = ContentRegistry::embedded();
    int bitsOnly = 0, itemOnly = 0, both = 0;
    for (int i = 0; i < kAchievementCount; ++i) {
        const AchievementDef& d = kAchievements[i];
        int bits = 0;
        const ItemDef* item = nullptr;
        for (const AchievementReward& r : d.rewards) {
            if (r.kind == AchievementReward::Kind::Bits) bits += r.magnitude;
            if (r.kind == AchievementReward::Kind::Item) item = reg.item(r.id);
        }
        const std::string says = achPlateCopy(d, nullptr, 1, reg).reward;
        CHECK((says.find(fmt("+%d B", bits)) != std::string::npos) == (bits > 0));
        if (item) CHECK(says.find(std::string("+") + (bits ? " " : "") + item->displayName) !=
                        std::string::npos);
        (bits && item ? both : item ? itemOnly : bitsOnly)++;
    }
    CHECK(bitsOnly > 0 && both + itemOnly > 0);

    // An item alone, which no row pays today.
    AchievementDef gift = kAchievements[0];
    for (AchievementReward& r : gift.rewards) r = {};
    gift.rewards[0] = {AchievementReward::Kind::Item, 1, "dyno_nuggets"};
    CHECK(fmt("+%s", reg.item("dyno_nuggets")->displayName) ==
          achPlateCopy(gift, nullptr, 1, reg).reward);
}

// --- Gate: a burst is news, never the held plate, even with an egg line in it ---
void test_ach_plate_burst_is_not_held() {
    const ContentRegistry reg = ContentRegistry::embedded();
    const EggLineDef* line = reg.allEggLines().front();
    const AchPlateCopy one = achPlateCopy(kAchievements[0], line, 1, reg);
    CHECK(one.held && std::strcmp(one.name, line->displayName) == 0);
    const AchPlateCopy many = achPlateCopy(kAchievements[0], line, 9, reg);
    CHECK(!many.held && std::strcmp(many.name, "9 UNLOCKED") == 0);
    CHECK(std::strcmp(one.kicker, "NEW EGG LINE") == 0);
    CHECK(std::strcmp(many.kicker, "ACHIEVEMENT") == 0);
}

// --- Gate: it stays for the longer of its two lines, whichever that is ---
void test_ach_plate_waits_for_its_longest_line() {
    const uint32_t fits = achPlateDwellMs(copy("SHORT", "+40 BITS"));
    const uint32_t name = achPlateDwellMs(copy(kLong, "+40 BITS"));
    CHECK(name > fits);
    CHECK(achPlateDwellMs(copy("SHORT", kLong)) == name);
}

// --- Gate: the plate opens before its words show, and is edged when it has ---
void test_ach_plate_opens_then_speaks() {
    const AchPlateCopy c = copy("SHORT", "+40 BITS");
    int last = 0;
    for (int age = 0; age < kAchPlateOpenBeats; ++age) {
        const Framebuffer fb = plate(c, age);
        CHECK(plateRows(fb) > last && plateRows(fb) < kPlateBottom - kPlateTop);
        CHECK(!finds(fb, "SHORT", palColor(Pal::INK)));
        last = plateRows(fb);
    }
    const Framebuffer open = plate(c, kAchPlateOpenBeats);
    CHECK(plateRows(open) == kPlateBottom - kPlateTop);
    CHECK(rowIs(open, kPlateTop, Pal::INK_DIM) && rowIs(open, kPlateBottom - 1, Pal::INK_DIM));
    CHECK(finds(open, "SHORT", palColor(Pal::INK)));
    CHECK(finds(open, "+40 BITS", palColor(Pal::CALM)));
    // The kicker flashes for its first beats, then settles.
    CHECK(finds(open, "ACHIEVEMENT", palColor(Pal::INK)));
    for (const int after : {2, 4, 8})
        CHECK(finds(plate(c, kAchPlateOpenBeats + after), "ACHIEVEMENT", palColor(Pal::INK_DIM)));
}

// --- Gate: a line too long for the plate starts at its head and travels inside the margins ---
void test_ach_plate_scrolls_what_does_not_fit() {
    const AchPlateCopy c = copy(kLong, "");
    const Framebuffer start = plate(c, kAchPlateOpenBeats);
    CHECK(finds(start, "A NAME FAR TOO", palColor(Pal::INK)));
    const int lastBeat = marqueeCycleBeats(kLong, kActiveW - 2 * kMargin) - 1;
    const Framebuffer end = plate(c, kAchPlateOpenBeats + lastBeat);
    CHECK(finds(end, "FIT ON ANY PLATE", palColor(Pal::INK)));
    for (int y = kPlateTop + 1; y < kPlateBottom - 1; ++y)
        CHECK(start.get(0, y) == palColor(Pal::TRACK));
}
