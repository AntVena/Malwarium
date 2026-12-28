#include "core/model/disk_decryption.h"

#include "core/model/lcg.h"

namespace mal {

void DiskDecryption::reset(uint32_t seed, DecryptKey key) {
    rng_ = seed ? seed : 1u;
    duplicates_ = key == DecryptKey::MayRepeat;
    played_ = 0;
    cursor_ = 0;
    state_ = State::Running;
    for (int i = 0; i < kDecryptionSlots; ++i) { guess_[i] = 0; locked_[i] = false; }
    for (int s = 0; s < kDecryptionSlots; ++s) {
        for (int guard = 0; guard < 64; ++guard) {
            const uint8_t c = static_cast<uint8_t>(next() % kDecryptionColours);
            if (!duplicates_ && usedInCode(c, s)) continue;
            code_[s] = c;
            break;
        }
    }
}

void DiskDecryption::stepBack() {
    if (state_ != State::Running) return;
    cursor_ = static_cast<uint8_t>((cursor_ + kDecryptionSlots - 1) % kDecryptionSlots);
    locked_[cursor_] = false;
}

void DiskDecryption::lockIn() {
    if (state_ != State::Running) return;
    locked_[cursor_] = true;
    for (int i = 1; i <= kDecryptionSlots; ++i) {
        const int s = (cursor_ + i) % kDecryptionSlots;
        if (!locked_[s]) { cursor_ = static_cast<uint8_t>(s); return; }
    }
    commit();
}

int DiskDecryption::score() const {
    if (state_ != State::Cracked) return 0;
    const int on = played_ > kDecryptionFreeAttempts ? played_
                                                     : kDecryptionFreeAttempts + 1;
    return kDecryptionAttempts - on + 1;
}

int DiskDecryption::corruption(int i) const {
    const int wrongPlace = kDecryptionSlots - rows_[i].exact;
    const int wrongColour = wrongPlace - rows_[i].colour;
    return wrongPlace + (wrongColour > 0 ? wrongColour : 0);
}

void DiskDecryption::commit() {
    Row r;
    bool codeUsed[kDecryptionSlots] = {false};
    bool guessUsed[kDecryptionSlots] = {false};
    for (int s = 0; s < kDecryptionSlots; ++s) {
        r.slots[s] = guess_[s];
        if (guess_[s] == code_[s]) {
            ++r.exact;
            codeUsed[s] = guessUsed[s] = true;
        }
    }
    for (int g = 0; g < kDecryptionSlots; ++g) {
        if (guessUsed[g]) continue;
        for (int c = 0; c < kDecryptionSlots; ++c) {
            if (codeUsed[c] || guess_[g] != code_[c]) continue;
            codeUsed[c] = true;
            ++r.colour;
            break;
        }
    }
    rows_[played_++] = r;

    if (r.exact == kDecryptionSlots) { state_ = State::Cracked; return; }
    if (played_ >= kDecryptionAttempts) { state_ = State::Locked; return; }
    // The next attempt opens on this row's colours, since a useful guess is a small edit of the
    // last.
    cursor_ = 0;
    for (int i = 0; i < kDecryptionSlots; ++i) locked_[i] = false;
}

uint32_t DiskDecryption::next() {
    lcgAdvance(rng_);
    return rng_ >> 16;
}

}  // namespace mal
