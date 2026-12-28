#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace litebird {

/// UAX #29 grapheme cluster boundaries over one run of UTF-16 units: `out`
/// gets 0, then the offset after each cluster, so a run of n clusters gives
/// n + 1 offsets and the last one is `s.size()` (an empty run gives just 0).
void grapheme_bounds(const std::u16string& s, std::vector<std::size_t>& out);

} // namespace litebird
