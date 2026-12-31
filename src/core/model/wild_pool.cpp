#include "core/model/wild_pool.h"

#include <cstring>
#include <utility>

#include "core/content/content_passives.h"

namespace mal {

void dealGeneric(WildPool& pool, uint32_t roll) {
    if (pool.hand >= pool.genericEnd) return;
    const uint32_t left = static_cast<uint32_t>(pool.genericEnd - pool.hand);
    std::swap(pool.rows[pool.hand], pool.rows[pool.hand + roll % left]);
    ++pool.hand;
}

const MoveDef* wildPick(const WildPool& pool, uint32_t roll) {
    if (pool.rows.empty()) return nullptr;
    const int total = static_cast<int>(pool.rows.size());
    const int genericN = pool.hand > 0 ? pool.hand : pool.genericEnd;
    const int lineAN = pool.lineAEnd - pool.genericEnd;
    const int lineBN = total - pool.lineAEnd;
    // An empty band gives its weight back to generic so a roll never lands in it: a
    // pool naming an unknown line, or a line with no rows of this kind.
    int wGeneric = genericN > 0 ? kWildSourceGenericPct : 0;
    const int wA = lineAN > 0 ? kWildSourceLineAPct : 0;
    const int wB = lineBN > 0 ? kWildSourceLineBPct : 0;
    if (lineAN == 0) wGeneric += kWildSourceLineAPct;
    if (lineBN == 0) wGeneric += kWildSourceLineBPct;
    const int sum = wGeneric + wA + wB;
    // ONE draw does both halves: low bits pick the band, high bits the row. A second
    // draw would desync a duel's two devices, which only stay in step on equal draw counts.
    int band = static_cast<int>(roll % static_cast<uint32_t>(sum));
    const uint32_t within = roll / static_cast<uint32_t>(sum);
    if (band < wGeneric && genericN > 0) return pool.rows[within % genericN];
    band -= wGeneric;
    if (band < wA && lineAN > 0) return pool.rows[pool.genericEnd + (within % lineAN)];
    return pool.rows[pool.lineAEnd + (within % lineBN)];
}

LinePassives wildBorrowedPassives(const WildPool& pool, const MoveDef* m) {
    if (!m || !m->line) return 0;
    for (int i = pool.genericEnd; i < pool.lineAEnd; ++i)
        if (std::strcmp(pool.rows[i]->line, m->line) == 0)
            return pool.passivesA;
    for (size_t i = static_cast<size_t>(pool.lineAEnd); i < pool.rows.size(); ++i)
        if (std::strcmp(pool.rows[i]->line, m->line) == 0)
            return pool.passivesB;
    return 0;
}

} // namespace mal
