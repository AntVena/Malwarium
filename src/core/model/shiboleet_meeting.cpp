#include "core/model/shiboleet_meeting.h"

#include <utility>

#include "tunables.h"
#include "core/model/lcg.h"

namespace mal {

namespace {
// A guardian's own seed. Mixed from the walk's position, so the encounter re-renders
// identically while it is on screen: the cipher is built once, in begin, and
// everything after reads it.
uint32_t cipherSeed(uint32_t rng, int area, int steps) {
    return rng ^ (static_cast<uint32_t>(area) << 24) ^ static_cast<uint32_t>(steps);
}

uint32_t step(uint32_t& rng) { return lcgAdvance(rng); }
}  // namespace

void ShiboleetMeeting::begin(uint32_t& rng, SigilSet sigils, int sector, int steps) {
    // The guardian of wherever the pet is standing. An endless zone has none of its own, so
    // the ladder's last one keeps it, the same one guardianEnemy fields if it comes to a
    // fight.
    area = clampArea(sector);

    // Grade the welcome first. All three bands start with the same hail, because the
    // pet cannot tell which band it is in until the guardian asks, refuses, or talks.
    //
    // A ROLL against fluency, not a threshold on it. The two edge bands are chances that
    // move in opposite directions as the Cant is learned (refusal thins out, a quiet
    // word thickens), so a pet with no sigils is still mostly asked, which gives the
    // ladder its first rung. See tunables.h.
    const int fluency = cantFluencyPct(sigils);
    const int affront = kShiboleetAffrontBasePct * (100 - fluency) / 100;
    const int boon = kShiboleetBoonMaxPct * fluency / 100;
    const int roll = static_cast<int>((step(rng) >> 16) % 100);
    welcome = (roll < affront)       ? ShiboleetWelcome::Affront
            : (roll >= 100 - boon)   ? ShiboleetWelcome::Boon
                                     : ShiboleetWelcome::Riddle;
    reply = ShiboleetReply::Pending;
    flavor[0] = '\0';
    verdictLine[0] = '\0';

    // Which of this guardian's greeting/demeanour pairs it meets the pet with.
    line = static_cast<int>((step(rng) >> 16) % kGuardianLines);

    if (welcome == ShiboleetWelcome::Riddle) {
        riddle = static_cast<int>((step(rng) >> 16) % static_cast<unsigned>(riddleCount()));

        // Shuffle which authored reply sits on which shown row. The pool always
        // authors the true reply first (content_riddles.h), so without this the
        // answer would be row 0 every time, and with it, authoring position carries
        // no information at all.
        for (int i = 0; i < kRiddleReplies; ++i) order[i] = static_cast<uint8_t>(i);
        for (int i = kRiddleReplies - 1; i > 0; --i) {
            const int j = static_cast<int>((step(rng) >> 16) % static_cast<unsigned>(i + 1));
            std::swap(order[i], order[j]);
        }
    }

    // One cipher for the whole meeting: the greeting on the hail, the riddle and its
    // replies, and whatever the guardian says about the answer at the end are all drawn
    // in it, so a letter the pet cannot read is the same letter on every screen. Built
    // for every band and not just the asking one: a refusal is still spoken in the Cant.
    const uint32_t seed = cipherSeed(rng, sector, steps);
    cipher.build(sigils, seed);

    // The BODY, seeded off the same walk position the cipher is, so a guardian
    // re-renders identically while it is on screen and takes a different shape the next
    // time it is met.
    flock.seed(seed | 1u);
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
    // replies[0] is the true one; find where the shuffle put it.
    for (int i = 0; i < kRiddleReplies; ++i)
        if (order[i] == 0) return i;
    return 0;
}

const char* ShiboleetMeeting::guardianName() const { return mal::area(area).guardian.name; }

void ShiboleetMeeting::greeting(char* out, int cap) const {
    // The SAME cipher the riddle is drawn in, deliberately: a letter the pet cannot read
    // has to be unreadable everywhere on the screen, or the greeting would quietly leak
    // the mapping the riddle is asking it to work without.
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
    // The SAME cipher as the greeting and the riddle. The verdict stays in the Cant, so
    // it is exactly as legible as the question was.
    cipher.applyTo(mal::area(area).guardian.outcomes[static_cast<int>(outcome())].cant, out, cap);
}

const char* ShiboleetMeeting::outcomeSeen() const {
    return mal::area(area).guardian.outcomes[static_cast<int>(outcome())].seen;
}

}  // namespace mal
