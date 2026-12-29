#include "core/ui/button_hints.h"

#include <algorithm>
#include <string>
#include <string_view>

#include "core/render/font.h"
#include "core/render/framebuffer.h"
#include "core/render/palette.h"
#include "core/ui/layout.h"
#include "core/ui/widgets.h"   // drawTextRight

namespace mal {

namespace {
// A word of a hint that names what to press: HOLD, or buttons alone or joined (A+C, A/C).
bool namesButtons(std::string_view word) {
    if (word == "HOLD") return true;
    for (size_t i = 0; i < word.size(); ++i) {
        const char c = word[i];
        const bool fits = i % 2 == 0 ? c >= 'A' && c <= 'C' : c == '+' || c == '/';
        if (!fits) return false;
    }
    return true;
}
}  // namespace

void drawButtonHint(Framebuffer& fb, int x, int y, const char* hint, Rgb565 verbs) {
    std::string_view rest(hint);
    while (!rest.empty()) {
        const size_t len = std::min(rest.find(' '), rest.size());
        const std::string word(rest.substr(0, len));
        x = drawText(fb, x, y, word.c_str(),
                     namesButtons(word) ? palColor(Pal::ACCENT) : verbs);
        const size_t next = std::min(rest.find_first_not_of(' ', len), rest.size());
        x += static_cast<int>(next - len) * textWidth(" ");
        rest.remove_prefix(next);
    }
}

void drawButtonHintCentered(Framebuffer& fb, int y, const char* hint, Rgb565 verbs) {
    // Centred, but never started left of the canvas: the leading character is a button letter, so a
    // hint too wide loses its tail. tools/check_hint_bands.py keeps one from shipping.
    drawButtonHint(fb, std::max(0, (kActiveW - textWidth(hint)) / 2), y, hint, verbs);
}

void drawHintBand(Framebuffer& fb, const char* hint) {
    fb.fillRect(0, kActiveH - kHintBandH, kActiveW, kHintBandH, palColor(Pal::TRACK));
    drawButtonHintCentered(fb, kActiveH - kHintBandH + 4, hint, palColor(Pal::INK));
}

void drawHeaderHold(Framebuffer& fb, const char* hint) {
    drawButtonHint(fb, kActiveW - kMargin - textWidth(hint), kTitleY, hint, palColor(Pal::INK_DIM));
}

void drawHackerHint(Framebuffer& fb, const char* secondary, const char* primary,
                    VerbState state) {
    const int textY = kHackerHintRuleY + 6;
    fb.fillRect(0, kHackerHintRuleY, kActiveW, 1, palColor(Pal::TRACK));
    if (secondary) drawButtonHint(fb, kMargin, textY, secondary, palColor(Pal::INK_DIM));
    drawTextRight(fb, textY, primary,
                  palColor(state == VerbState::Ready ? Pal::ACCENT : Pal::INK_DIM));
}

}  // namespace mal
