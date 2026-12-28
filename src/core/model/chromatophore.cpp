#include "core/model/chromatophore.h"

#include "core/is_index.h"
#include "core/model/lcg.h"

namespace mal {

void Chromatophore::reset(uint32_t seed, const ChromaRules& rules) {
    rng_ = seed ? seed : 1u;
    goal_ = rules.rounds < 1 ? 0 : rules.rounds;
    window0_ = rules.windowMs;
    windowStep_ = rules.windowStepMs;
    switching_ = rules.water == ChromaWater::Switching;
    passes_ = 0;
    round_ = 0;
    state_ = State::Running;
    // Settled in skin 0, so the opening round is a real change.
    worn_ = 0;
    leaving_ = 0;
    wearMs_ = kChromaSettleMs;   // settled in what it already is
    beginRound();
}

void Chromatophore::wear(int s) {
    if (state_ != State::Running) return;
    if (!isIndex(s, kChromaSkins) || s == worn_) return;
    leaving_ = worn_;
    worn_ = static_cast<uint8_t>(s);
    wearMs_ = 0;
}

void Chromatophore::tick(uint32_t dtMs) {
    if (state_ != State::Running) return;
    wearMs_ += dtMs;
    if (wearMs_ > kChromaSettleMs) wearMs_ = kChromaSettleMs;
    elapsed_ += dtMs;
    if (switching_ && !switched_ &&
        elapsed_ >= window_ * static_cast<uint32_t>(kChromaSwitchAtPct) / 100u) {
        switched_ = true;
        plate_ = pickSkin(plate_);
    }
    if (elapsed_ < window_) return;
    // It scores what is on the pet RIGHT NOW, so a half-finished change fails.
    if (!hidden()) { state_ = State::Spotted; return; }
    ++passes_;
    ++round_;
    if (goal_ > 0 && round_ >= goal_) { state_ = State::Clean; return; }
    beginRound();
}

void Chromatophore::beginRound() {
    elapsed_ = 0;
    switched_ = false;
    // Never the colour the pet is in, so no round plays itself.
    plate_ = pickSkin(worn_);
    // An endless run settles at the floor, where high scores are played.
    const uint32_t shed = windowStep_ * static_cast<uint32_t>(round_);
    window_ = window0_ > shed + kChromaWindowFloorMs ? window0_ - shed
                                                     : kChromaWindowFloorMs;
}

uint8_t Chromatophore::pickSkin(int avoid) {
    lcgAdvance(rng_);
    int pick = static_cast<int>((rng_ >> 16) % (kChromaSkins - 1));
    if (pick >= avoid) ++pick;
    return static_cast<uint8_t>(pick);
}

}  // namespace mal
