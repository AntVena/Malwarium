#include "core/model/flock.h"
#include "core/model/lcg.h"

#include <algorithm>

namespace mal {

// One mood's weights. The table below says what each does.
struct Flock::MoodRow {
    int sep, ali, coh, lure, speed, sway, sepR, churn;
};
namespace {

// A mood's weights, over kW, so a step is sums and shifts.
//
//   sep   how hard a mark shoves off a neighbour inside sepR. Never 0, or the swarm is one dot.
//   ali   how far it turns the way its neighbours are going: a sheet, or a cloud.
//   coh   how hard it pulls toward the marks around it, which is what makes a body.
//   lure  how hard the flock is pulled to one point, which keeps it inside its cell.
//   speed the cap, in 1/16 px a step, and what shows a mood first. Under about 24 a mark moves too
//         little to streak and the body hangs in the air. Over about 50 it is all strokes.
//   sway  how far that point drifts, in 256ths of the cell. 0 looks braced.
//   sepR  the room each mark insists on, in px, and so the size of the body.
//   churn a random shove each step, in 1/16 px. Never 0: without it the marks settle into a grid.
//
// SCATTERING has no coh and no lure, so the flock leaves. It is how a swarm dies, and only for a
// screen about to end.
constexpr int kW = 64;

// In FlockMood's order.
constexpr Flock::MoodRow kMoods[] = {
    /* Watching  */ {30,  8,  7,  5, 40,  84, 13,  8},
    /* Pleased   */ {24,  9, 14,  8, 30,  56, 12, 10},
    /* Agitated  */ {44,  4,  6, 11, 82, 110, 16, 14},
    /* Withdrawn */ {20, 11, 22, 16, 36,  22,  8,  9},
    /* Open      */ {34,  8,  5,  4, 28, 120, 18, 10},
    /* Scattering*/ {56,  0,  0,  0, 96,   0, 26, 20},
};
static_assert(static_cast<int>(FlockMood::Scattering) + 1 ==
                  static_cast<int>(sizeof(kMoods) / sizeof(kMoods[0])),
              "one MoodRow per FlockMood");

const Flock::MoodRow& moodRow(FlockMood m) {
    return kMoods[static_cast<int>(m)];
}

// How far a mark senses, in 1/16 px. The same in every mood and wider than any sepR, or a change of
// temper would split the flock.
constexpr int kNeiR = 34 * kFlockOne;

int absv(int v) { return v < 0 ? -v : v; }

// The longer of the two and not the true length, which would cost a square root for every pair.
int dist(int dx, int dy) { const int a = absv(dx), b = absv(dy); return a > b ? a : b; }

// Shrunk by its longer component, for the same reason.
void capTo(int& x, int& y, int limit) {
    const int d = dist(x, y);
    if (d <= limit) return;
    x = x * limit / d;
    y = y * limit / d;
}

// Integer sine via a triangle wave, which is enough for a drift.
int triangle(int t, int period) {
    const int u = t % period;
    const int half = period / 2;
    return (u < half ? u : period - u) * 512 / half - 256;   // -256..256
}

}  // namespace

uint32_t Flock::roll(uint32_t span) {
    lcgAdvance(rng_);
    return span ? ((rng_ >> 16) % span) : 0u;
}

void Flock::reset(int n, int w, int h) {
    n_ = std::clamp(n, 0, kFlockMax);
    w_ = w << kFlockShift;
    h_ = h << kFlockShift;
    step_ = 0;
    for (int i = 0; i < n_; ++i) {
        // Over the middle of the cell, so it arrives as a body and spreads.
        px_[i] = w_ / 4 + static_cast<int>(roll(static_cast<uint32_t>(w_ / 2)));
        py_[i] = h_ / 4 + static_cast<int>(roll(static_cast<uint32_t>(h_ / 2)));
        vx_[i] = static_cast<int>(roll(2 * kFlockOne)) - kFlockOne;
        vy_[i] = static_cast<int>(roll(2 * kFlockOne)) - kFlockOne;
    }
}

// Where the body is trying to be: two slow circles of different periods, so it never sits still or
// visibly repeats.
void Flock::driftLure(const MoodRow& m) {
    // Against the room the BODY leaves, about sepR * 2 across, or a wide flock would be walked into
    // the wall.
    const int body = 2 * m.sepR * kFlockOne;
    const int roomX = w_ / 2 > body ? w_ / 2 - body : 0;
    const int roomY = h_ / 2 > body ? h_ / 2 - body : 0;
    lureX_ = w_ / 2 + triangle(step_, 197) * roomX * m.sway / (256 * 256);
    lureY_ = h_ / 2 + triangle(step_, 131) * roomY * m.sway / (256 * 256);
}

// What the three rules and the lure ask of mark `i`: separate, align, cohere, follow.
Flock::Shove Flock::steer(const MoodRow& m, int i) const {
    const int sepR = m.sepR * kFlockOne;
    int sepX = 0, sepY = 0;      // away from anyone too close
    int aliX = 0, aliY = 0;      // the sum of neighbours' headings
    int cohX = 0, cohY = 0;      // ...and of their positions
    int neighbours = 0;

    for (int j = 0; j < n_; ++j) {
        if (j == i) continue;
        const int dx = px_[j] - px_[i];
        const int dy = py_[j] - py_[i];
        const int d = dist(dx, dy);
        if (d > kNeiR) continue;
        aliX += vx_[j]; aliY += vy_[j];
        cohX += px_[j]; cohY += py_[j];
        ++neighbours;
        if (d < sepR) {
            // By how close it got, or separation is a step and the swarm buzzes.
            const int push = sepR - d;
            sepX -= dx * push / sepR;
            sepY -= dy * push / sepR;
        }
    }

    int ax = 0, ay = 0;
    ax += sepX * m.sep / kW;
    ay += sepY * m.sep / kW;
    if (neighbours > 0) {
        ax += ((aliX / neighbours) - vx_[i]) * m.ali / kW;
        ay += ((aliY / neighbours) - vy_[i]) * m.ali / kW;
        ax += ((cohX / neighbours) - px_[i]) * m.coh / kW / 8;
        ay += ((cohY / neighbours) - py_[i]) * m.coh / kW / 8;
    }
    // Divided down hard, since it acts across the whole cell and would clump the flock into a ball.
    ax += (lureX_ - px_[i]) * m.lure / kW / 32;
    ay += (lureY_ - py_[i]) * m.lure / kW / 32;
    return {ax, ay};
}

void Flock::move(const MoodRow& m, int i, Shove a) {
    const int churn = 2 * m.churn + 1;
    a.x += static_cast<int>(roll(static_cast<uint32_t>(churn))) - m.churn;
    a.y += static_cast<int>(roll(static_cast<uint32_t>(churn))) - m.churn;

    vx_[i] += a.x;
    vy_[i] += a.y;
    capTo(vx_[i], vy_[i], m.speed);
    px_[i] += vx_[i];
    py_[i] += vy_[i];

    // A bounce and not a wrap, which would tear the body in half.
    if (px_[i] < 0)   { px_[i] = 0;   vx_[i] = -vx_[i] / 2; }
    if (px_[i] > w_)  { px_[i] = w_;  vx_[i] = -vx_[i] / 2; }
    if (py_[i] < 0)   { py_[i] = 0;   vy_[i] = -vy_[i] / 2; }
    if (py_[i] > h_)  { py_[i] = h_;  vy_[i] = -vy_[i] / 2; }
}

void Flock::step(FlockMood mood) {
    const MoodRow& m = moodRow(mood);
    ++step_;
    driftLure(m);
    // In order, so each steers by where the ones before it have already gone.
    for (int i = 0; i < n_; ++i) move(m, i, steer(m, i));
}

int Flock::centreX() const {
    if (n_ <= 0) return 0;
    int s = 0;
    for (int i = 0; i < n_; ++i) s += px_[i];
    return (s / n_) >> kFlockShift;
}

int Flock::centreY() const {
    if (n_ <= 0) return 0;
    int s = 0;
    for (int i = 0; i < n_; ++i) s += py_[i];
    return (s / n_) >> kFlockShift;
}

int Flock::spread() const {
    if (n_ <= 0) return 0;
    const int cx = centreX() << kFlockShift;
    const int cy = centreY() << kFlockShift;
    int s = 0;
    for (int i = 0; i < n_; ++i) s += dist(px_[i] - cx, py_[i] - cy);
    return (s / n_) >> kFlockShift;
}

}  // namespace mal
