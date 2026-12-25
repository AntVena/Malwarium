// achievement_plate.h: the announcement of an unlocked achievement, as the home screen shows it:
// what its three lines say, how long they take to read, and the plate they stand on. Which row is
// up and since when is core/app/game/achievement_banner.h's.
#pragma once

#include <cstdint>

namespace mal {

class ContentRegistry;
class Framebuffer;
struct AchievementDef;
struct EggLineDef;

struct AchPlateCopy {
    const char* kicker = "";
    bool held = false;      // waits for a button: it is the one with something to go and do
    char name[40] = {0};
    char reward[40] = {0};
};
// `eggLine` is the hatch line this row unlocks, if it unlocks one, and `count` how many unlocks
// the plate speaks for (more than one is a burst, which names one of them).
AchPlateCopy achPlateCopy(const AchievementDef& d, const EggLineDef* eggLine, int count,
                          const ContentRegistry& reg);

// The beats the plate takes to open, before any of its lines show.
inline constexpr int kAchPlateOpenBeats = 3;
// How long it must stay up: long enough for its longest line to finish one marquee pass.
// Derived from the copy, because only a long name can leave mid-scroll.
uint32_t achPlateDwellMs(const AchPlateCopy& c);

// Three centred lines on a filled band. A solid TRACK plate under INK text reads in grayscale on
// shape alone. `age` is the beats since it arrived.
void drawAchPlate(Framebuffer& fb, const AchPlateCopy& copy, int age);

} // namespace mal
