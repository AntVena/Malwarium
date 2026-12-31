// idle_mimic.h: a resting trick of a shapeshifting line (RestingTrick::Shapeshift). A scanline
// wipes down the pet and leaves another family's creature in its place, and a second gives it back.
// The Trojan passes as something harmless, and this as other malware.
//
// This half decides when, how far and which slot; the habitat resolves the slot to a creature
// (restingCamoSprite). It takes turns with the vanish and the colour drift, starting half a rest
// ahead.
#pragma once

#include <cstdint>

namespace mal {

// In heartbeats (~4 per second).
constexpr int kIdleMimicRestBeats = 400;
constexpr int kIdleMimicWipeBeats = 4;
constexpr int kIdleMimicHoldBeats = 16;

enum class MimicStage : uint8_t { Rest, WipeIn, Hold, WipeOut };

class IdleMimic {
public:
    void step(bool shifter) {
        if (!shifter) { beat_ = kFirstBeat; slot_ = 0; return; }
        if (++beat_ >= kCycleBeats) beat_ = 0;
        if (beat_ == kWipeInFrom) ++slot_;
    }

    // On the next step, without waiting out the rest. Nothing while it is already on.
    void start() { if (!active()) beat_ = kWipeInFrom - 1; }

    MimicStage stage() const {
        if (beat_ < kWipeInFrom) return MimicStage::Rest;
        if (beat_ < kHoldFrom) return MimicStage::WipeIn;
        if (beat_ < kWipeOutFrom) return MimicStage::Hold;
        return MimicStage::WipeOut;
    }
    bool active() const { return stage() != MimicStage::Rest; }

    // How far down the pet a wipe has come, 1..kIdleMimicWipeBeats of kIdleMimicWipeBeats.
    // Meaningless outside the wipes.
    int wipe() const {
        return beat_ - (stage() == MimicStage::WipeIn ? kWipeInFrom : kWipeOutFrom) + 1;
    }

    // Which turn of the rotation is up, counting from the first mimic. The habitat takes
    // it modulo the families there are.
    int slot() const { return slot_; }

private:
    static constexpr int kWipeInFrom = kIdleMimicRestBeats;
    static constexpr int kHoldFrom = kWipeInFrom + kIdleMimicWipeBeats;
    static constexpr int kWipeOutFrom = kHoldFrom + kIdleMimicHoldBeats;
    static constexpr int kCycleBeats = kWipeOutFrom + kIdleMimicWipeBeats;
    static constexpr int kFirstBeat = kIdleMimicRestBeats / 2;

    int beat_ = kFirstBeat;
    int slot_ = 0;
};

}  // namespace mal
