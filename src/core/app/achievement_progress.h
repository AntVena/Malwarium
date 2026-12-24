// achievement_progress.h: how far along the player is toward an achievement, the numerator
// of its ladder. achievement_goals.h owns the denominator.
//
// Adding a PROGRESS SOURCE is an AchSeries, one case here and one in
// achievementSeriesTotal.
#pragma once

#include "core/app/operator.h"
#include "core/content/content_achievements.h"
#include "core/content/registry.h"
#include "core/model/pet.h"

namespace mal {

// Everything progress is counted from.
struct AchievementFacts {
    const Operator& op;
    const Pet& pet;
    const ContentRegistry& reg;
    int peersMet;
};

int achievementProgress(const AchievementDef& d, const AchievementFacts& f);

}  // namespace mal
