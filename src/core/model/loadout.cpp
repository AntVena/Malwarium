#include "core/model/loadout.h"

#include <cstring>

#include "tunables.h"

namespace mal {

int ModPool::countOf(const char* id) const {
    if (!id) return 0;
    for (const OwnedMod& m : owned_)
        if (std::strcmp(m.id, id) == 0) return m.count;
    return 0;
}

bool ModPool::grant(const char* id, int cap) {
    if (!id || cap < 1) return false;
    for (OwnedMod& m : owned_)
        if (std::strcmp(m.id, id) == 0) {
            if (m.count >= cap) return false;   // full: the caller decides what that's worth
            ++m.count;
            return true;
        }
    owned_.push_back({id, 1});
    return true;
}

bool ModPool::take(const char* id) {
    if (!id) return false;
    // A mod spent down to zero leaves the pool, so `owned_` stays a list of what the
    // player actually has, which is what the picker draws from.
    for (auto it = owned_.begin(); it != owned_.end(); ++it) {
        if (std::strcmp(it->id, id) != 0) continue;
        if (--it->count <= 0) owned_.erase(it);
        return true;
    }
    return false;
}

ModPool ModPool::starting() {
    // One spare each. A fresh pet has to be able to install SOMETHING as it hatches, so Packet
    // Sniffer's equipLevel stays 0. RAID Mirror is a deep row shown early, to be grown into.
    ModPool p;
    p.owned_ = {{"packet_sniffer", 1}, {"raid_mirror", 1}};
    return p;
}

void ModSlots::install(int slot, const char* id, ModPool& pool) {
    if (!slots_.has(slot) || slotOf(id) >= 0) return;
    if (pool.take(id)) slots_.put(slot, id);
}

ModSlots ModSlots::starting() {
    ModSlots s;
    s.setEquipped(0, "firewall_patch");
    s.setEquipped(1, "clock_speed_boost");
    return s;
}

} // namespace mal
