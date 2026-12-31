#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace litebird {

/// UAX #29 sentence boundaries: the UTF-16 offsets at which a sentence starts,
/// 0 first and the text length last, as `Intl.Segmenter` with
/// `granularity: "sentence"` reports them. Rules SB1 to SB11, over the
/// Sentence_Break classes in `SentenceBreakTables.hpp`.
void sentence_bounds(const std::u16string& s, std::vector<std::size_t>& out);

} // namespace litebird
