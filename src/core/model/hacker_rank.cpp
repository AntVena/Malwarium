#include "core/model/hacker_rank.h"

#include "core/is_index.h"
#include "tunables.h"

namespace mal {

int hackerRankForNetworksSeen(int networksSeen) {
    if (networksSeen < 0) networksSeen = 0;
    return networksSeen * kHackerRankXpPerNetwork / kHackerRankXpPerRank;
}

namespace {
// The rank-title ladder, ascending. The highest title at or beneath the rank is the one shown, so
// APPEND to raise the ceiling, and widen the ranks to space the titles out.
//
// A SKILL progression: grey, white and black hats are a stance, so they are not tiers. At most 16
// characters ("R{n} {title}").
struct RankTier { int unlockRank; const char* title; };
constexpr RankTier kRankTiers[] = {
    {0,  "PACKET RAT"},
    {1,  "PING PEON"},
    {2,  "LOG LURKER"},
    {3,  "SHELL SPROUT"},
    {4,  "CACHE CADET"},
    {5,  "GREP GREENHORN"},
    {6,  "PROXY PROWLER"},
    {7,  "SUBNET SCOUT"},
    {8,  "DAEMON DABBLER"},
    {9,  "ROOTKIT ROOKIE"},
    {10, "BUFFER BANDIT"},
    {11, "CIPHER SLINGER"},
    {12, "EXPLOIT ADEPT"},
    {13, "KERNEL KNAVE"},
    {14, "PACKET PHANTOM"},
    {15, "PAYLOAD PALADIN"},
    {16, "FIREWALL FELLER"},
    {17, "CRYPTO CORSAIR"},
    {18, "ROOT REAVER"},
    {19, "NETWORK NINJA"},
    {20, "STACK OVERLORD"},
    {21, "SEGFAULT MAGE"},
    {22, "BINARY BARON"},
    {23, "MAINFRAME MAGUS"},
    {24, "KERNEL KINGPIN"},
    {25, "SPECTRE LORD"},
    {26, "CIPHER CZAR"},
    {27, "ROOT ARCHON"},
    {28, "NULL EMPEROR"},
    {29, "DEEPWEB DEITY"},
};
constexpr int kRankTierCount =
    static_cast<int>(sizeof(kRankTiers) / sizeof(kRankTiers[0]));
}  // namespace

int hackerRankTierCount() { return kRankTierCount; }

int hackerRankTierUnlock(int tier) {
    return isIndex(tier, kRankTierCount) ? kRankTiers[tier].unlockRank : -1;
}

const char* hackerRankTitle(int rank) {
    // The nearest title at or beneath the numeric rank: scan for the highest tier
    // whose unlockRank ≤ rank. Tiers are ascending, so the last qualifying one wins;
    // stop early once a threshold overshoots. Below the first tier → the first title;
    // above the last → the last (the numeric rank keeps climbing, the title caps at
    // the top of the ladder: a title is "unlocked" once its rank is reached).
    const char* title = kRankTiers[0].title;
    for (int i = 0; i < kRankTierCount; ++i) {
        if (rank >= kRankTiers[i].unlockRank) title = kRankTiers[i].title;
        else break;
    }
    return title;
}

} // namespace mal
