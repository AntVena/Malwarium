// test_widgets.cpp: native gates for the drawing pieces every screen is built from
// (core/ui/widgets.h, gauges.h, button_hints.h, prose_page.h, spec_sheet.h), held to what a
// reader has to be able to tell from them.
#include "test_gates.h"

#include "core/ui/gauges.h"
#include "core/ui/prose_page.h"
#include "core/ui/spec_sheet.h"
#include "core/ui/widgets.h"

namespace {

const Rgb565 kInk = rgb565(0, 255, 0);
const Rgb565 kOther = rgb565(255, 0, 0);

Framebuffer blank() {
    Framebuffer fb(kActiveW, kActiveH);
    fb.clear(0);
    return fb;
}

// How many pixels of `r` are colour `c`.
int countIn(const Framebuffer& fb, const Rect& r, Rgb565 c) {
    int n = 0;
    for (int y = r.y; y < r.y + r.h; ++y)
        for (int x = r.x; x < r.x + r.w; ++x) n += fb.get(x, y) == c;
    return n;
}

// How many pixels of the whole canvas are anything but the blank.
int inked(const Framebuffer& fb) {
    return kActiveW * kActiveH - countIn(fb, {0, 0, kActiveW, kActiveH}, 0);
}

bool same(const Framebuffer& a, const Framebuffer& b) {
    for (int y = 0; y < kActiveH; ++y)
        for (int x = 0; x < kActiveW; ++x)
            if (a.get(x, y) != b.get(x, y)) return false;
    return true;
}

ProseRow proseRow(const char* label, const char* body) {
    ProseRow r;
    r.label = label;
    std::snprintf(r.body.buf, sizeof(r.body.buf), "%s", body);
    return r;
}

}  // namespace

// --- Gate: a header's title never runs under the label opposite it ---
void test_header_title_yields_to_its_label() {
    const char* kLong = "A NAME FAR TOO LONG FOR THE BAND IT OPENS";
    Framebuffer fb = blank();
    drawHeaderBandOver(fb, kLong, "RIGHT", kOther, kInk);
    const int rightX = kActiveW - kMargin - textWidth("RIGHT");
    CHECK(countIn(fb, {rightX - kMargin, 0, kActiveW - rightX + kMargin, kHeaderRule}, kInk) == 0);
    CHECK(countIn(fb, {rightX, 0, kActiveW - rightX, kHeaderRule}, kOther) > 0);
    CHECK(countIn(fb, {kMargin, 0, rightX - 2 * kMargin, kHeaderRule}, kInk) > 0);
    // Marked as cut, in its own bold face, the way any clipped line is.
    Framebuffer cut = blank();
    drawTextMarquee(cut, {kMargin, kTitleY, rightX - 2 * kMargin}, {kLong, kInk, FontFace::Bold},
                    0, Overflow::Clip);
    const Rect title{0, 0, rightX - kMargin, kHeaderRule};
    CHECK(countIn(cut, title, kInk) == countIn(fb, title, kInk));
}

// --- Gate: a travelling line stays in its column and shows all of itself ---
//
// It opens on its head and, on the last beat before it starts again, stands on its tail:
// the beats marqueeCycleBeats promises are the ones the line needs.
void test_marquee_reads_from_head_to_tail() {
    const char* kLine = "ABCDEFGHIJKLMNOP";
    const int w = 5 * kFontAdvance - 1;   // an odd number of pixels to travel
    const TextLine at{40, 50, w};
    const int cycle = marqueeCycleBeats(kLine, w);
    const auto frame = [&](int beat) {
        Framebuffer fb = blank();
        drawTextMarquee(fb, at, {kLine, kInk, FontFace::Bold}, beat, Overflow::Scroll);
        return fb;
    };
    for (int beat = 0; beat <= cycle; ++beat) {
        const Framebuffer fb = frame(beat);
        CHECK(countIn(fb, {at.x, at.y, w, kFontH}, kInk) == inked(fb));
    }
    Framebuffer head = blank(), tail = blank();
    head.setClip(at.x, at.y, w, kFontH);
    drawText(head, at.x, at.y, kLine, kInk, 1, FontFace::Bold);
    tail.setClip(at.x, at.y, w, kFontH);
    drawText(tail, at.x + w - textWidth(kLine), at.y, kLine, kInk, 1, FontFace::Bold);
    for (int beat = 0; beat < kMarqueeHoldBeats; ++beat) {
        CHECK(same(frame(beat), head));
        CHECK(same(frame(cycle - 1 - beat), tail));
    }
    CHECK(same(frame(cycle), head));
}

// --- Gate: a scrollbar's thumb is in its track, and reaches both ends of it ---
void test_scrollbar_thumb_stays_in_its_track() {
    const int top = 30, h = 100, x = kActiveW - 3;
    const Rgb565 thumb = palColor(Pal::INK_DIM);
    for (const int total : {7, 40, 400}) {
        for (int scroll = 0; scroll <= total - 6; ++scroll) {
            Framebuffer fb = blank();
            drawScrollbar(fb, top, h, total, scroll, 6);
            const int shown = countIn(fb, {x, top, 1, h}, thumb);
            CHECK(shown >= 8);
            CHECK(countIn(fb, {0, 0, kActiveW, kActiveH}, thumb) == 2 * shown);
            if (scroll == 0) CHECK(fb.get(x, top) == thumb);
            if (scroll == total - 6) CHECK(fb.get(x, top + h - 2) == thumb);
        }
    }
    Framebuffer fits = blank();
    drawScrollbar(fits, top, h, 6, 0, 6);
    CHECK(inked(fits) == 0);
}

// --- Gate: a gauge's Critical pulse and its fragmentation edge ---
//
// Only a Critical reading dims. A fragmented disk's part-filled cell is a scatter that
// moves with the beat and averages out near the figure it stands for.
void test_gauge_pulse_and_fragmented_edge() {
    const Rect box{20, 20, 100, 9};
    const auto draw = [&](const GaugeReading& g, int beat) {
        Framebuffer fb = blank();
        drawGauge(fb, box, g, beat);
        return fb;
    };
    for (const Zone z : {Zone::Ok, Zone::Caution, Zone::Critical}) {
        const bool pulses = !same(draw({50, z, GaugeInk::Zone, PulsePhase::Bright}, 0),
                                  draw({50, z, GaugeInk::Zone, PulsePhase::Dim}, 0));
        CHECK(pulses == (z == Zone::Critical));
    }
    // The last few read as nearly nothing, still pulsing, and only nothing reads as empty.
    const auto last = [&](int value, PulsePhase p) {
        return draw({value, Zone::Critical, GaugeInk::Zone, p}, 0);
    };
    CHECK(same(last(1, PulsePhase::Bright), last(10, PulsePhase::Bright)));
    CHECK(!same(last(1, PulsePhase::Bright), last(1, PulsePhase::Dim)));
    CHECK(!same(last(0, PulsePhase::Bright), last(1, PulsePhase::Bright)));

    // The part-filled cell of a 45 and of a 42, its ink summed over many beats.
    const Rect edge{box.x + 4 * 10, box.y, 9, box.h};
    const auto edgeInk = [&](int value) {
        int ink = 0;
        for (int beat = 0; beat < 200; ++beat)
            ink += edge.w * edge.h -
                   countIn(draw({value, Zone::Ok, GaugeInk::FragRamp}, beat), edge, 0);
        return ink / 200;
    };
    const int whole = edge.w * edge.h;
    CHECK(edgeInk(42) > whole / 9 && edgeInk(42) < edgeInk(45));
    CHECK(edgeInk(45) < whole * 5 / 9 && edgeInk(49) > edgeInk(45));
    // A disk's last few are its scatter's to say: never a whole cell of 5.
    CHECK(countIn(draw({5, Zone::Ok, GaugeInk::FragRamp}, 0), {box.x, box.y, 9, box.h}, 0) > 0);
    CHECK(!same(draw({45, Zone::Ok, GaugeInk::FragRamp}, 1),
                draw({45, Zone::Ok, GaugeInk::FragRamp}, 2)));

    // Rolls that land on one another are owed back as holes in the solid cell behind.
    const Rect behind{edge.x - 10, edge.y, edge.w, edge.h};
    bool bled = false, solid = false;
    for (int beat = 0; beat < 50; ++beat) {
        const int holes = countIn(draw({45, Zone::Ok, GaugeInk::FragRamp}, beat), behind, 0);
        (holes ? bled : solid) = true;
        CHECK(holes < whole / 2);          // a few, out of a cell that is still there
    }
    CHECK(bled && solid);

    // No rolls light nothing, whatever the pattern held before.
    bool lit[9] = {true, true, true, true, true, true, true, true, true};
    CHECK(fragDitherPattern(lit, 0, 7) == 0 && std::count(lit, lit + 9, true) == 0);

    // Every ninth of a box that does not divide by three, lit, is the box.
    const bool all[9] = {true, true, true, true, true, true, true, true, true};
    Framebuffer sub = blank();
    drawSubGrid(sub, 10, 10, 11, 8, all, kInk);
    CHECK(countIn(sub, {10, 10, 11, 8}, kInk) == 11 * 8 && inked(sub) == 11 * 8);
    // Row by row: the second is the one to the right of the first.
    Framebuffer second = blank();
    const bool one[9] = {false, true};
    drawSubGrid(second, 10, 10, 9, 9, one, kInk);
    CHECK(countIn(second, {13, 10, 3, 3}, kInk) == 9 && inked(second) == 9);
}

// --- Gate: the care budget says which mistakes were the bad ones ---
void test_care_pips_colour_and_pulse() {
    const auto draw = [](int mistakes, PulsePhase pulse) {
        Framebuffer fb = blank();
        drawCarePips(fb, 20, 20, mistakes, pulse);
        return fb;
    };
    const Rect all{0, 0, kActiveW, kActiveH};
    constexpr int kPip = 9 * 9;
    for (int m = 0; m <= 5; ++m) {
        const Framebuffer fb = draw(m, PulsePhase::Bright);
        CHECK(countIn(fb, all, palColor(Pal::CALM)) == std::min(m, kCareGoodMax) * kPip);
        CHECK(countIn(fb, all, palColor(Pal::HOT)) == std::max(0, m - kCareGoodMax) * kPip);
        CHECK(same(fb, draw(m, PulsePhase::Dim)) == (m < kCareDying));
    }
}

// --- Gate: a bar's fill stays inside its frame, whatever fraction it is handed ---
void test_bars_stay_in_their_frame() {
    const Rect bar{30, 40, 80, 7};
    for (const float t : {-1.0f, 0.0f, 0.5f, 1.0f, 3.0f}) {
        Framebuffer plain = blank(), churn = blank();
        drawProgressBar(plain, bar, t, kInk);
        drawChurningBar(churn, bar, t, kInk, 3);
        const int want = t <= 0 ? 0 : t >= 1 ? bar.w - 2 : (bar.w - 2) / 2;
        CHECK(countIn(plain, {bar.x + 1, bar.y + 1, want, bar.h - 2}, kInk) ==
              countIn(plain, {0, 0, kActiveW, kActiveH}, kInk));
        CHECK(countIn(plain, {bar.x + 1, bar.y + 1, want, bar.h - 2}, kInk) == want * (bar.h - 2));
        // The flecks are on the fill, so an empty bar has none.
        CHECK(same(plain, churn) == (want == 0));
        CHECK(countIn(churn, bar, 0) == countIn(plain, bar, 0));
        CHECK(barFillW(bar, t) == want);
        // They ride its leading edge, and the rest of it is left solid.
        const Rect solid{bar.x + 1, bar.y + 1, std::max(0, want - 6), bar.h - 2};
        CHECK(countIn(churn, solid, kInk) == solid.w * solid.h);
    }
}

// --- Gate: the cursor stands beside the answer it will give ---
void test_cancel_confirm_points_at_the_choice() {
    Framebuffer cancel = blank(), confirm = blank();
    drawCancelConfirm(cancel, 100, 0);
    drawCancelConfirm(confirm, 100, 1);
    // The cursor is the seven pixel arrow in the 12px ahead of each word.
    const auto arrowAt = [](const Framebuffer& fb, const char* word) {
        Framebuffer text = blank();
        drawText(text, 0, 0, word, kInk);
        for (int x = 12; x + textWidth(word) < kActiveW; ++x) {
            bool here = true;
            for (int y = 0; y < kFontH && here; ++y)
                for (int i = 0; i < textWidth(word) && here; ++i)
                    here = (text.get(i, y) != 0) == (fb.get(x + i, 100 + y) != 0);
            if (here) return countIn(fb, {x - 12, 100, 11, 7}, 0) < 11 * 7;
        }
        return false;
    };
    CHECK(arrowAt(cancel, "CANCEL") && !arrowAt(cancel, "CONFIRM"));
    CHECK(arrowAt(confirm, "CONFIRM") && !arrowAt(confirm, "CANCEL"));
    // The word under the cursor is lit and the other is not.
    const Rect no{24, 100, textWidth("CANCEL"), kFontH};
    const Rect yes{120, 100, textWidth("CONFIRM"), kFontH};
    CHECK(countIn(cancel, no, palColor(Pal::ACCENT)) > 0);
    CHECK(countIn(cancel, yes, palColor(Pal::ACCENT)) == 0);
    CHECK(countIn(confirm, yes, palColor(Pal::ACCENT)) > 0);
    CHECK(countIn(confirm, no, palColor(Pal::ACCENT)) == 0);
}

// --- Gate: scaled text is centred by the width it is drawn at ---
void test_centred_text_is_centred_at_any_scale() {
    Framebuffer nothing = blank();
    drawTextCentered(nothing, 50, nullptr, kInk);
    CHECK(inked(nothing) == 0);
    CHECK(marqueeCycleBeats(nullptr, 10) == marqueeCycleBeats("", 10));
    for (const int scale : {1, 2}) {
        Framebuffer fb = blank();
        drawTextCentered(fb, 50, "HHHH", kInk, scale);
        int left = kActiveW, right = 0;
        for (int x = 0; x < kActiveW; ++x)
            if (countIn(fb, {x, 0, 1, kActiveH}, kInk)) { left = std::min(left, x); right = x; }
        CHECK(std::abs(left - (kActiveW - 1 - right)) <= scale);
    }
}

// --- Gate: the readout grid takes the lines it says it will, one row to a cell ---
void test_spec_grid_rows_never_share_a_cell() {
    const SpecRow half{"ATK", "+5"}, wide{"LABEL PAST HALF A LINE", "+12"}, flag{"PIERCES", ""};
    const SpecRows sets[] = {{{half, half, half, half}, 4}, {{half, wide, half, half}, 4},
                             {{half, flag, half, wide}, 4}, {{flag, half, half, half}, 4},
                             {{wide, half, flag, half}, 4}};
    const int lines[] = {2, 3, 4, 3, 4};
    const int w = kActiveW - 2 * kMargin;
    for (int s = 0; s < 5; ++s) {
        CHECK(gridLines(w, sets[s]) == lines[s]);
        Framebuffer together = blank();
        CHECK(drawSpecGrid(together, {kMargin, 20, w}, sets[s], kLineH) ==
              20 + lines[s] * kLineH);
        // Were two rows on top of one another, the page would hold less ink than the rows do.
        int apart = 0;
        for (int i = 0; i < sets[s].count; ++i) {
            Framebuffer one = blank();
            drawSpecGrid(one, {kMargin, 20, w}, {{sets[s].rows[i]}, 1}, kLineH);
            apart += inked(one);
        }
        CHECK(inked(together) == apart);
        CHECK(countIn(together, {0, 20 + lines[s] * kLineH, kActiveW, kLineH}, 0) ==
              kActiveW * kLineH);
    }
}

// --- Gate: a readout's lone value stands under the last line's, at the right edge ---
void test_spec_grid_lone_row_takes_its_line() {
    const SpecRow half{"ATK", "+5"}, last{"DEF", "+7"};
    const int w = kActiveW - 2 * kMargin;
    const auto valueX = [&](const SpecRows& set) {
        Framebuffer fb = blank();
        drawSpecGrid(fb, {kMargin, 20, w}, set, kLineH);
        int x = -1;
        CHECK(finds(fb, "+7", palColor(Pal::ACCENT), &x));
        return x;
    };
    const int edge = kMargin + w - textWidth("+7");
    CHECK(valueX({{last}, 1}) == edge && valueX({{half, half, last}, 3}) == edge);
    CHECK(valueX({{last, half}, 2}) < edge);
    // A row past the count is not on the page, whatever it holds.
    CHECK(valueX({{last, half}, 1}) == edge);
}

// --- Gate: a prose page always moves on, and one that fits never does ---
void test_prose_page_windows() {
    // A short column with room for two one-line rows, and not for one row at the prose cap.
    const int kTop = kProseBottom - 60;
    std::string longBody;
    for (int i = 0; i < 31; ++i) longBody += "WORDS ";
    std::vector<ProseRow> rows = {proseRow("FIRST", "ONE LINE."), proseRow("BIG", longBody.c_str()),
                                  proseRow("LAST", "ONE LINE.")};
    // A row taller than the whole column still takes a window.
    CHECK(proseRowsFitting(rows, 1, kTop) == 1);
    CHECK(proseWindowCount(rows, kTop) == 3);
    CHECK(proseWindowIndex(rows, 2, kTop) == 2);

    const auto draw = [kTop](const std::vector<ProseRow>& page, int scrollTop) {
        Framebuffer fb = blank();
        drawProseRows(fb, {page, scrollTop, kTop});
        return fb;
    };
    // Past either end is the end.
    CHECK(same(draw(rows, 99), draw(rows, 2)));
    CHECK(same(draw(rows, -5), draw(rows, 0)));
    CHECK(!same(draw(rows, 0), draw(rows, 2)));
    // A page that fits ignores a scroll left over from one that didn't.
    rows.erase(rows.begin() + 1);
    CHECK(same(draw(rows, 1), draw(rows, 0)));
}

// --- Gate: a name too long for its line leaves its live readout legible ---
void test_prose_suffix_follows_what_was_drawn_of_the_name() {
    ProseRow r = proseRow("A NAME THAT IS MUCH TOO LONG FOR ONE LINE", "BODY.");
    std::snprintf(r.suffix, sizeof(r.suffix), "4:59");
    Framebuffer fb = blank(), readout = blank();
    drawProseRows(fb, {{r}, 0, kRowTop});
    drawText(readout, 0, 0, r.suffix, palColor(Pal::ACCENT));
    const Rect all{0, 0, kActiveW, kActiveH};
    CHECK(countIn(fb, all, palColor(Pal::ACCENT)) == countIn(readout, all, palColor(Pal::ACCENT)));
    CHECK(finds(fb, "A NAME THAT IS", palColor(Pal::INK)));
}

// --- Gate: a description stays inside its room, and a scroll past its end stops ---
void test_spec_sheet_keeps_its_prose_in_its_room() {
    const char* prose = "FOUR WORDS TO A LINE AND A GOOD MANY LINES OF THEM TO READ";
    const int w = 100, total = proseLineCount(w, prose);
    CHECK(total > 3);
    const auto draw = [&](int linesOfRoom, int scroll = 0) {
        Framebuffer fb = blank();
        const int end =
            drawSpecSheet(fb, {10, 20, w}, 20 + linesOfRoom * kLineH, SpecRows{}, prose, scroll);
        CHECK(end <= 20 + linesOfRoom * kLineH);
        return fb;
    };
    CHECK(inked(draw(total + 1)) == inked(draw(total)));
    CHECK(inked(draw(total - 1)) < inked(draw(total)));
    CHECK(inked(draw(0)) == 0);

    const Framebuffer last = draw(2, total - 1);
    CHECK(inked(last) > 0);
    CHECK(same(draw(2, total + 5), last));

    // The room a page scrolls by is the room the draw gives it, two short rows to a line.
    const SpecRow half{"ATK", "+5"};
    CHECK(specProseRoom(kActiveW, 20, 200, {{half, half}, 2}) ==
          specProseRoom(kActiveW, 20, 200, {{half}, 1}));
    CHECK(specProseRoom(kActiveW, 20, 200, {{half}, 1}) == (180 - kLineH - kSpecBlockGap) / kLineH);
    CHECK(specProseRoom(kActiveW, 20, 10, {}) == 0);
}

// --- Gate: a pair keeps its two halves apart, and an absent half takes no room ---
void test_label_value_shares_the_row() {
    const TextLine at{20, 50, 100};
    const auto draw = [&](const char* label, InkedText value) {
        Framebuffer fb = blank();
        drawLabelValueIn(fb, at, {label, kInk}, value, 0, Overflow::Clip);
        return fb;
    };
    const char* kLong = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    CHECK(same(draw(kLong, {"", kOther}), draw(kLong, {nullptr, kOther})));
    CHECK(!same(draw("A", {"9", kOther}), draw("A", {"9", kOther, FontFace::Bold})));
    // A value that takes the whole row leaves nothing of its label, not even the dots.
    Framebuffer full = draw(kLong, {"ABCDEFGHIJKLMNOP", kOther});
    CHECK(countIn(full, {0, 0, kActiveW, kActiveH}, kInk) == 0);
}

// --- Gate: a hint lights what to press and nothing else ---
void test_button_hints_light_the_buttons() {
    const Rgb565 lit = palColor(Pal::ACCENT);
    const auto litIn = [&](const char* hint) {
        Framebuffer fb = blank();
        drawButtonHint(fb, 10, 50, hint, kInk);
        return countIn(fb, {0, 0, kActiveW, kActiveH}, lit);
    };
    for (const char* button : {"A", "B", "C", "HOLD", "A+C", "A/C"}) CHECK(litIn(button) > 0);
    for (const char* word : {"D", "TO", "BACK", "HOLDS", "CAB", "A-C"}) CHECK(litIn(word) == 0);
    CHECK(litIn("HOLD B OPEN ALL") == litIn("HOLD") + litIn("B"));

    // Too wide to centre, it keeps its first button and loses its tail.
    const char* kWide = "A PICK  B OPEN THE ONE UNDER THE CURSOR  C BACK";
    Framebuffer centred = blank(), fromEdge = blank();
    drawButtonHintCentered(centred, 50, kWide, kInk);
    drawButtonHint(fromEdge, 0, 50, kWide, kInk);
    CHECK(same(centred, fromEdge));
}
