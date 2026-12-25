#include "core/model/worm_replicas.h"

#include "core/model/combatant.h"

namespace mal {

// The multiplier one kind of replica takes from the other's count as it spawns. Both kinds
// bank it (wormAttackerDamage / wormDefenderHealth), so it is read once per copy.
static int wormCrossMult(int otherKindCount) {
    return otherKindCount < kWormReplicaMultFloor ? kWormReplicaMultFloor : otherKindCount;
}

int wormReplicaCount(const Combatant& c, ReplicaRole role) {
    const bool defenders = role == ReplicaRole::Defender;
    int n = 0;
    for (int i = 0; i < c.wormReplicaCount; ++i)
        if (c.wormReplicas[i].defender == defenders) ++n;
    return n;
}

// Replication Bus (mod): what one copy's banked figure is multiplied by. Applied at SPAWN,
// so a bus equipped mid-run never pumps copies already standing.
static int replicaWorthMult(const Combatant& parent) {
    return 100 + parent.mods.mag(ModEffect::ReplicaWorthPct);
}

int wormAttackerDamage(const Combatant& parent, int movePower, int pct) {
    // A share of the move that made it, scaled by the parent's own attack lean and by the
    // defenders standing at this moment. Banked, exactly as a defender's Health is.
    const int mult = wormCrossMult(wormReplicaCount(parent, ReplicaRole::Defender));
    int dmg = movePower * pct / 100 * parent.powerMultPct / 100 * mult;
    dmg = dmg * replicaWorthMult(parent) / 100;
    return dmg < 1 ? 1 : dmg;
}

int wormReplicaDamage(const Combatant& c) {
    int total = 0;
    for (int i = 0; i < c.wormReplicaCount; ++i)
        total += c.wormReplicas[i].attack;   // 0 on a defender
    return total;
}

int wormDefenderHealth(const Combatant& parent, int pct) {
    const int mult = wormCrossMult(wormReplicaCount(parent, ReplicaRole::Attacker));
    const int hp = parent.maxHealth * pct / 100 * mult * replicaWorthMult(parent) / 100;
    return hp < 1 ? 1 : hp;   // a defender that spawns with no Health is not a body
}

std::vector<int> wormTargetWeights(const Combatant& c) {
    std::vector<int> w;
    w.reserve(1 + c.wormReplicaCount);
    w.push_back(kWormTargetWeightParent);
    for (int i = 0; i < c.wormReplicaCount; ++i)
        w.push_back(c.wormReplicas[i].defender ? kWormTargetWeightDefender
                                               : kWormTargetWeightAttacker);
    return w;
}

int wormTargetPick(const Combatant& c, uint32_t roll) {
    const std::vector<int> w = wormTargetWeights(c);
    int total = 0;
    for (int x : w) total += x;
    if (total <= 0) return -1;
    int cursor = static_cast<int>(roll % static_cast<uint32_t>(total));
    for (int i = 0; i < static_cast<int>(w.size()); ++i) {
        cursor -= w[i];
        if (cursor < 0) return i - 1;   // index 0 is the parent, so shift down by one
    }
    return -1;
}

void spawnReplica(Combatant& parent, const MoveDef& mv) {
    WormReplica& r = parent.wormReplicas[parent.wormReplicaCount];
    r.defender = mv.kind == MoveDef::Kind::Defend;
    if (r.defender) {
        // A defender is a body: real Health, no swing. Size banked from the attackers
        // already out (wormDefenderHealth), so spawn order is the player's decision.
        r.maxHealth = wormDefenderHealth(parent, mv.replicaHealthPct);
        r.health = r.maxHealth;
    } else {
        // An attacker is thin (one hit takes it), and pays by piling onto the parent's
        // swings (wormReplicaDamage), scaled by the same attack lean the parent uses.
        r.maxHealth = 1;
        r.health = 1;
        r.attack = wormAttackerDamage(parent, mv.power, mv.replicaPowerPct);
    }
    ++parent.wormReplicaCount;
}

} // namespace mal
