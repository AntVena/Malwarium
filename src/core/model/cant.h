// cant.h: the CANT, the language a guardian asks its riddle in. A letter the pet has a SIGIL for is
// drawn as itself and every other as some other letter, so a riddle becomes readable in place as
// they are learned. Three replies, drawn the same way, so a blind pick is one in three.
//
// One letter for one letter keeps a riddle the same width however much is known, and needs no
// second font. The cipher is rolled anew each time, so it cannot be memorised in place of learning.
#pragma once

#include <cstdint>

namespace mal {

// Digits, spaces and punctuation are never enciphered, which keeps the shape of the words.
constexpr int kCantSigils = 26;

// Bit i = the letter 'A'+i reads plain.
using SigilSet = uint32_t;

// Commonest first over the riddles' own English, so each one buys the most reading. The same on
// every device, so two operators can compare.
const char* cantRevealOrder();

// '\0' once they are all known.
char nextSigil(SigilSet learned);

// Unchanged once they are all known.
SigilSet learnSigil(SigilSet learned);

int sigilCount(SigilSet learned);

// 0 to 100, for a guardian's welcome.
int cantFluencyPct(SigilSet learned);

// Made as a guardian speaks and never saved.
struct CantCipher {
    // The letter drawn for 'A'+i.
    char map[kCantSigils] = {};

    // No unlearned letter is drawn as itself, so one that is means a sigil. The exception is a Cant
    // short of a single letter, which has nothing to swap with.
    void build(SigilSet learned, uint32_t seed);

    // Lower case is folded up.
    char apply(char c) const;

    // Cut to fit `cap`, the terminator included.
    void applyTo(const char* text, char* out, int cap) const;
};

}  // namespace mal
