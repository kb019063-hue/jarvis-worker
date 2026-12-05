#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace litebird {

/// Decode a WOFF 2 container to SFNT bytes by reconstructing the transformed
/// glyf/loca/hmtx tables (TrueType outlines only; a CFF/OTTO or collection
/// container is refused here and the reason recorded by the caller's scope).
/// The result still needs the outline parser's validation/support checks.
/// A failed decode leaves out empty. The reconstructed output is capped
/// before allocation; the metadata and private blocks are validated for
/// placement and padding but never inflated or interpreted. No process-global
/// font state is touched.
bool decode_woff2(const std::vector<uint8_t>& input, std::vector<uint8_t>& out,
                  std::size_t max_bytes = 32u * 1024u * 1024u);

} // namespace litebird
