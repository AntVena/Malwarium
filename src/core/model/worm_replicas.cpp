#include "core/model/worm_replicas.h"

#include <algorithm>

#include "core/model/combatant.h"

namespace mal {

bool wormHasRoom(const Combatant& c) {
    return hasLinePassive(c.linePassives, LinePassive::Replication) &&
           c.wormReplicaCount < (c.disguise ? kDisguisePips : kWormReplicaSlots);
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
    return std::max(1, movePower * pct / 100 * parent.powerMultPct / 100 *
                           replicaWorthMult(parent) / 100);
}

int wormReplicaDamage(const Combatant& c) {
    int total = 0;
    for (int i = 0; i < c.wormReplicaCount; ++i)
        total += c.wormReplicas[i].attack;   // 0 on a defender
    return total;
}

int wormClog(const Combatant& c) {
    int total = 0;
    for (int i = 0; i < c.wormReplicaCount; ++i)
        if (!c.wormReplicas[i].defender) total += c.wormReplicas[i].clog;
    return std::min(kWormClogMaxPct, total);
}

void callReplicasHome(Combatant& parent, const MoveDef& mv) {
    const int body = wormReplicaHealth(parent, mv.replicaHealthPct);
    for (int i = 0; i < parent.wormReplicaCount; ++i) {
        WormReplica& r = parent.wormReplicas[i];
        if (r.defender) continue;
        r = {/*defender=*/true, r.health + std::max(0, body - r.maxHealth),
             std::max(body, r.maxHealth), /*attack=*/0};
    }
}

int wormReplicaHealth(const Combatant& parent, int pct) {
    return std::max(1, parent.maxHealth * pct / 100 * replicaWorthMult(parent) / 100);
}

std::vector<int> wormTargetWeights(const Combatant& c) {
    std::vector<int> w;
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
    r.maxHealth = wormReplicaHealth(parent, r.defender ? mv.replicaHealthPct
                                                       : kWormAttackerHealthPct);
    r.health = r.maxHealth;
    r.attack = r.defender ? 0 : wormAttackerDamage(parent, mv.power, mv.replicaPowerPct);
    r.clog = std::max(kWormClogPct, mv.replicaClogPct);
    parent.swarmRow = &mv;
    ++parent.wormReplicaCount;
}

} // namespace mal
