#include "core/model/port_knock.h"

#include "core/is_index.h"
#include "core/model/lcg.h"

namespace mal {

namespace {

// Of a step, how much the port is lit. The dark part is what tells two knocks on one port apart.
constexpr uint32_t kLitPct = 60;
// How long the player's own knock lights its port.
constexpr uint32_t kFlashMs = 180;

}  // namespace

uint8_t PortKnock::draw() {
    lcgAdvance(rng_);
    return static_cast<uint8_t>((rng_ >> 16) % kKnockPorts);
}

void PortKnock::reset(uint32_t seed, uint32_t stepMs, KnockOrder order) {
    *this = PortKnock{};
    rng_ = seed ? seed : 1u;
    stepMs_ = stepMs ? stepMs : 1u;
    order_ = order;
    for (uint8_t& port : sequence_) port = draw();
    listen();
}

void PortKnock::listen() {
    state_ = State::Listening;
    elapsed_ = 0;
    answered_ = 0;
}

// The first step is silence, so the eye is back on the ports before the first knock.
int PortKnock::heard() const {
    if (state_ != State::Listening) return length_;
    const int step = static_cast<int>(elapsed_ / stepMs_);
    return step < length_ ? step : length_;
}

int PortKnock::lit() const {
    if (state_ != State::Listening) return flash_ > 0 ? pressed_ : -1;
    if (elapsed_ < stepMs_) return flash_ > 0 ? pressed_ : -1;
    const uint32_t into = elapsed_ % stepMs_;
    return into * 100u < stepMs_ * kLitPct ? sequence_[elapsed_ / stepMs_ - 1] : -1;
}

void PortKnock::tick(uint32_t dtMs) {
    flash_ = flash_ > dtMs ? flash_ - dtMs : 0;
    if (state_ != State::Listening) return;
    elapsed_ += dtMs;
    if (elapsed_ >= stepMs_ * static_cast<uint32_t>(length_ + 1)) state_ = State::Answering;
}

PortKnock::Knock PortKnock::knock(int port) {
    if (state_ != State::Answering || !isIndex(port, kKnockPorts)) return Knock::Ignored;
    pressed_ = port;
    flash_ = kFlashMs;
    if (port != wanted()) {
        missed_ = port;
        state_ = State::Shut;
        return Knock::Wrong;
    }
    if (++answered_ < length_) return Knock::Right;
    best_ = length_;
    if (length_ < kKnockMaxLength) ++length_;
    if (order_ == KnockOrder::Fresh)
        for (int i = 0; i < length_; ++i) sequence_[i] = draw();
    listen();
    return Knock::Opened;
}

}  // namespace mal
