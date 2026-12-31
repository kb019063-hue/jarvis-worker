#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace litebird {

/// UAX #29 word boundaries over one text's UTF-16 units, on the tables
/// `tools/gen_word_break_tables.py` derives from Node's `Intl.Segmenter`.
/// `out` holds 0 first, the text length last, and every boundary between.
void word_bounds(const std::u16string& s, std::vector<std::size_t>& out);

} // namespace litebird
