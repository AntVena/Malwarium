// content_riddles.h: the riddles a guardian asks, in plain words. The CANT enciphers them as they
// are asked (core/model/cant.h). One row each:
//
//     {"I AM THE ONLY PART OF A WALL THAT AGREES WITH YOU.",
//      {"A DOOR", "A WINDOW", "A CRACK"}},
//
// A RIDDLE, NOT A DEFINITION. The imagery points somewhere else, and every line turns out to be
// literally true once you have the answer. If it can be answered without re-reading, it is not
// finished.
//
// ITS ANSWER IS A WORD ANYONE KNOWS: a door, an echo, a name. Never a nonce or an off-by-one, which
// would beat somebody who had solved it. Each wrong reply is a plain word the imagery could
// honestly have meant.
//
// THE FIRST REPLY IS THE TRUE ONE. They are shuffled as it is asked.
//
// It has to wrap into kRiddleBodyLines, and hold nothing outside plain ASCII: a curly quote draws
// as a hole. test_shiboleet.cpp checks both. The save keeps the sigils and never the riddles, so a
// row may be changed or dropped freely.
#pragma once

namespace mal {

// The whole difficulty before the first sigil.
constexpr int kRiddleReplies = 3;

// In columns, since content does not reach into the UI. A reply sits two in, past its cursor.
constexpr int kRiddleBodyCols = 26;
constexpr int kRiddleBodyLines = 4;
constexpr int kRiddleReplyIndentCols = 2;
constexpr int kRiddleReplyCols = kRiddleBodyCols - kRiddleReplyIndentCols;

struct RiddleDef {
    const char* text;
    // [0] is the true one.
    const char* replies[kRiddleReplies];
};

const RiddleDef* riddles();
int riddleCount();

}  // namespace mal
