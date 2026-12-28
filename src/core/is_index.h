// is_index.h: whether `i` names one of `count` rows. The one spelling of a range check.
#pragma once

namespace mal {

constexpr bool isIndex(int i, int count) { return i >= 0 && i < count; }
static_assert(isIndex(0, 1) && !isIndex(1, 1) && !isIndex(-1, 1));

}  // namespace mal
