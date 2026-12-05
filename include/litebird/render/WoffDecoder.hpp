#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace litebird {

/// Decode a WOFF 1 container to SFNT. WOFF2 is not this format. The result
/// still needs the outline parser's validation/support checks (e.g. CFF).
/// A failed decode leaves out empty. Both input and reconstructed output are
/// capped before allocation/decompression; metadata/private bytes are never
/// interpreted or inflated. No process-global font state is touched.
bool decode_woff1(const std::vector<uint8_t>& input, std::vector<uint8_t>& out,
                  std::size_t max_bytes = 32u * 1024u * 1024u);

} // namespace litebird

// The WOFF 2 sibling decoder, so that one include of the container decoders
// declares both (the suite harness wraps its per-suite includes in their own
// namespaces and needs this declaration to land in litebird first).
#include "litebird/render/Woff2Decoder.hpp"
