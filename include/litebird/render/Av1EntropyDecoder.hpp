#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace litebird {

/// The AV1 arithmetic-coded symbol reader used by a tile decoder.
///
/// This is deliberately only the S(n)/L(n) entropy-coding primitive. It does
/// not parse tile syntax or produce pixels. `finish()` closes the symbol
/// decoder without refusing the stream over its trailing bits: the strict
/// §8.2.6 exit check is a compliance mode dav1d performs only under
/// strict_std_compliance (default off), and enforcing it here — against a
/// cumulative bit counter rather than dav1d's window count — refuses streams
/// dav1d and libavif produce and accept.
class Av1EntropyDecoder {
public:
    /// Initialize the symbol decoder over one bounded tile-data span.
    /// The input bytes must outlive this object or the next reset().
    bool reset(const uint8_t* data, size_t size);

    /// Decode one symbol from a normative cumulative distribution.
    /// `cdf` has n+1 entries: n monotonically increasing cumulative
    /// probabilities ending in 32768, followed by the adaptive-update count
    /// (0..32). The alphabet size n is limited to 2..16 by AV1.
    /// Pass false for update_cdf when the frame disables CDF adaptation.
    bool read_symbol(std::span<uint16_t> cdf, uint8_t& symbol,
                     bool update_cdf = true);

    /// Decode one equiprobable arithmetic-coded bit or an L(n) literal.
    bool read_bit(uint8_t& bit);
    bool read_literal(unsigned bit_count, uint32_t& value);

    /// Close the symbol decoder. Requires a valid, unfinished decoder and
    /// marks it finished; it does not refuse the stream over its trailing
    /// bits (see the class comment).
    bool finish();

    /// False before reset(), after an invalid reset(), or after malformed
    /// decoder/CDF arguments. Tile syntax validation remains a separate step.
    bool valid() const { return valid_; }

private:
    bool fail();
    bool read_input_bits(unsigned bit_count, uint32_t& value);
    uint8_t input_bit(size_t position) const;

    const uint8_t* data_ = nullptr;
    size_t total_bits_ = 0;
    size_t bit_position_ = 0;
    int64_t symbol_max_bits_ = 0;
    uint32_t symbol_value_ = 0;
    uint32_t symbol_range_ = 0;
    bool valid_ = false;
    bool finished_ = false;
};

} // namespace litebird
