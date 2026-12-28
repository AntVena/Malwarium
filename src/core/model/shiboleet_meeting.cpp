#include "core/model/shiboleet_meeting.h"

#include <cstdarg>
#include <cstdio>
#include <utility>

#include "tunables.h"
#include "core/model/lcg.h"

namespace mal {

namespace {
// The cipher's and the body's, off the walk's position: another shape at the next meeting.
uint32_t meetingSeed(uint32_t rng, int area, int steps) {
    return rng ^ (static_cast<uint32_t>(area) << 24) ^ static_cast<uint32_t>(steps);
}

uint32_t draw(uint32_t& rng, uint32_t below) { return (lcgAdvance(rng) >> 16) % below; }
}  // namespace

ShiboleetWelcome welcomeFor(int roll, SigilSet sigils) {
    const int fluency = cantFluencyPct(sigils);
    const int affront = kShiboleetAffrontBasePct * (100 - fluency) / 100;
    const int boon = kShiboleetBoonMaxPct * fluency / 100;
    if (roll < affront) return ShiboleetWelcome::Affront;
    if (roll >= 100 - boon) return ShiboleetWelcome::Boon;
    return ShiboleetWelcome::Riddle;
}

void ShiboleetMeeting::begin(uint32_t& rng, SigilSet sigils, int sector, int steps) {
    area = clampArea(sector);   // an endless zone borrows the ladder's last guardian
    welcome = welcomeFor(static_cast<int>(draw(rng, 100)), sigils);
    reply = ShiboleetReply::Pending;
    line = static_cast<int>(draw(rng, kGuardianLines));

    if (welcome == ShiboleetWelcome::Riddle) {
        riddle = static_cast<int>(draw(rng, static_cast<uint32_t>(riddleCount())));
        // The pool authors the true reply first (content_riddles.h), so the rows are shuffled.
        for (int i = kRiddleReplies - 1; i > 0; --i)
            std::swap(order[i], order[draw(rng, static_cast<uint32_t>(i + 1))]);
    }

    // Every word the guardian says goes through the one cipher, a refusal's included: a letter
    // readable on one screen and not on the next would give the riddle's mapping away.
    const uint32_t seed = meetingSeed(rng, sector, steps);
    cipher.build(sigils, seed);
    flock.seed(seed | 1u);
}

void ShiboleetMeeting::say(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(flavor, sizeof(flavor), fmt, args);
    va_end(args);
}

void ShiboleetMeeting::setLedger(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(verdictLine, sizeof(verdictLine), fmt, args);
    va_end(args);
}

GuardianOutcome ShiboleetMeeting::outcome() const {
    if (welcome == ShiboleetWelcome::Affront) return GuardianOutcome::Affront;
    if (welcome == ShiboleetWelcome::Boon) return GuardianOutcome::Boon;
    return reply == ShiboleetReply::Answered ? GuardianOutcome::Pleased
                                             : GuardianOutcome::Displeased;
}

bool ShiboleetMeeting::verdictFights() const {
    const GuardianOutcome o = outcome();
    return o == GuardianOutcome::Displeased || o == GuardianOutcome::Affront;
}

int ShiboleetMeeting::trueRow() const {
    // Wherever the shuffle put replies[0].
    for (int i = 0; i < kRiddleReplies; ++i)
        if (order[i] == 0) return i;
    return 0;
}

const char* ShiboleetMeeting::guardianName() const { return mal::area(area).guardian.name; }

void ShiboleetMeeting::greeting(char* out, int cap) const {
    cipher.applyTo(mal::area(area).guardian.lines[line].cant, out, cap);
}

const char* ShiboleetMeeting::demeanour() const {
    return mal::area(area).guardian.lines[line].seen;
}

void ShiboleetMeeting::riddleText(char* out, int cap) const {
    cipher.applyTo(riddles()[riddle].text, out, cap);
}

void ShiboleetMeeting::replyText(int row, char* out, int cap) const {
    cipher.applyTo(riddles()[riddle].replies[order[row]], out, cap);
}

void ShiboleetMeeting::outcomeSpeech(char* out, int cap) const {
    cipher.applyTo(mal::area(area).guardian.outcomes[static_cast<int>(outcome())].cant, out, cap);
}

const char* ShiboleetMeeting::outcomeSeen() const {
    return mal::area(area).guardian.outcomes[static_cast<int>(outcome())].seen;
}

}  // namespace mal
