// hacker_rank.h: Hacker Rank, from lifetime unique networks seen. Breadth and not grind: revisiting
// one never advances it. Unbounded, separate from the crews, and it gates nothing.
#pragma once

namespace mal {

// The rank at `networksSeen`, which never falls and has no top.
int hackerRankForNetworksSeen(int networksSeen);

// How many titles there are, off the table (hacker_rank.cpp).
int hackerRankTierCount();

// The rank tier `i` unlocks at, or -1 out of range.
int hackerRankTierUnlock(int tier);

// The title of the highest tier at or beneath `rank`. Never null: past the last tier, the last
// title.
const char* hackerRankTitle(int rank);

} // namespace mal
