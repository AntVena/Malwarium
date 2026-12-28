#include "core/model/gear_loadout.h"

#include <algorithm>

#include "core/content/defs.h"

namespace mal {

namespace {

int effectWorth(const ItemEffect& e, const GearChoices::For& f) {
    if (e.zone != f.zone) return 0;
    if (f.slot == GearSlot::Device)
        return e.kind == ItemEffect::Kind::ArmDepthMultiplier ? e.magnitude : 0;
    if (e.kind == ItemEffect::Kind::SetStartDepth) return e.magnitude;
    // Nothing on a pet that has never been in: it would be spent to start at 0.
    return e.kind == ItemEffect::Kind::SetStartDepthToBest ? f.bestDepth : 0;
}

}  // namespace

GearChoices::GearChoices(const std::vector<const ItemDef*>& usable, const For& f) {
    for (const ItemDef* d : usable) {
        int worth = 0;
        for (const ItemEffect& e : d->effects) worth = std::max(worth, effectWorth(e, f));
        if (worth > 0) choices_.push_back({d, worth});
    }
}

const ItemDef* GearChoices::best() const {
    // The first of two equals, so the pick follows the bag's order.
    const Choice* top = nullptr;
    for (const Choice& c : choices_)
        if (!top || c.worth > top->worth) top = &c;
    return top ? top->item : nullptr;
}

const ItemDef* GearChoices::resolve(const GearPick& p) const {
    switch (p.kind) {
        case GearPickKind::None: return nullptr;
        case GearPickKind::Best: return best();
        case GearPickKind::Item:
            for (const Choice& c : choices_)
                if (c.item == p.item) return p.item;
            return nullptr;
    }
    return nullptr;
}

GearPick GearChoices::after(const GearPick& p) const {
    if (p.kind == GearPickKind::None) return {GearPickKind::Best, nullptr};
    size_t next = 0;
    if (p.kind == GearPickKind::Item) {
        while (next < choices_.size() && choices_[next].item != p.item) ++next;
        ++next;
    }
    if (next < choices_.size()) return {GearPickKind::Item, choices_[next].item};
    return {};
}

}  // namespace mal
