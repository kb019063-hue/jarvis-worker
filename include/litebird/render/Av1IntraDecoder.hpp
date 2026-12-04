#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

/// Spec-exact AV1 still-picture intra-frame decoder.
///
/// Decodes a reduced-still-picture-header AV1 OBU stream (sequence header +
/// one coded frame, as found in an AVIF `mdat`/item payload) into 8-bit sRGB
/// RGBA pixels. Every algorithm follows the AV1 v1.0.0 Errata 1 specification
/// sections 3, 6, 8 and 9; the normative default tables come from
/// Av1SpecTables. Intra only: inter tools, superres, film grain, CDEF,
/// loop-restoration and non-reduced tile syntax are refused rather than
/// guessed at.
class Av1IntraDecoder {
public:
    struct Image {
        int width = 0;
        int height = 0;
        std::vector<uint8_t> rgba;  ///< width * height * 4 bytes, sRGB RGBA.
    };

    /// Decode one still picture. Returns false and fills `error` on any
    /// malformed input; on success `out` holds the reconstructed picture.
    static bool decode_still(const uint8_t* data, size_t size, Image& out,
                             std::string& error);
};

}  // namespace litebird
