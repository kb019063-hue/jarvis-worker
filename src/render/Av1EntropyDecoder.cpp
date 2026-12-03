#include "litebird/render/Av1EntropyDecoder.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <limits>

namespace litebird {
namespace {

// AV1 Bitstream and Decoding Process specification v1.0.0 with Errata 1,
// §§8.2.2-8.2.6: arithmetic decoder initialization, symbols, literals, and exit.
constexpr uint32_t kCdfTop = 1u << 15;
constexpr uint32_t kEcMinProbability = 4;
constexpr int64_t kMinimumExitBits = -14;

} // namespace

bool Av1EntropyDecoder::reset(const uint8_t* data, size_t size) {
    data_ = data;
    total_bits_ = 0;
    bit_position_ = 0;
    symbol_max_bits_ = 0;
    symbol_value_ = 0;
    symbol_range_ = 0;
    valid_ = false;
    finished_ = false;

    if (!data || size == 0 || size > std::numeric_limits<size_t>::max() / 8u) return false;
    total_bits_ = size * 8u;
    if (static_cast<uint64_t>(total_bits_) >
        static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) return fail();
    valid_ = true;

    const unsigned initial_bits = static_cast<unsigned>(std::min<size_t>(total_bits_, 15u));
    uint32_t buffer = 0;
    if (!read_input_bits(initial_bits, buffer)) return fail();
    const uint32_t padded_buffer = buffer << (15u - initial_bits);
    symbol_value_ = (kCdfTop - 1u) ^ padded_buffer;
    symbol_range_ = kCdfTop;
    symbol_max_bits_ = static_cast<int64_t>(total_bits_) - 15;
    return true;
}

bool Av1EntropyDecoder::fail() {
    valid_ = false;
    return false;
}

bool Av1EntropyDecoder::read_input_bits(unsigned bit_count, uint32_t& value) {
    if (!valid_ || bit_count > 32u || bit_position_ > total_bits_ ||
        bit_count > total_bits_ - bit_position_) return false;
    uint32_t decoded = 0;
    for (unsigned i = 0; i < bit_count; ++i) {
        decoded = (decoded << 1u) | input_bit(bit_position_++);
    }
    value = decoded;
    return true;
}

uint8_t Av1EntropyDecoder::input_bit(size_t position) const {
    return static_cast<uint8_t>((data_[position >> 3u] >> (7u - (position & 7u))) & 1u);
}

bool Av1EntropyDecoder::read_symbol(std::span<uint16_t> cdf, uint8_t& symbol,
                                    bool update_cdf) {
    if (!valid_ || finished_) return fail();
    if (cdf.size() < 3 || cdf.size() > 17) return fail();

    const size_t symbol_count = cdf.size() - 1u;
    if (cdf[symbol_count - 1u] != kCdfTop || cdf[symbol_count] > 32u) return fail();
    uint16_t previous_cdf = 0;
    for (size_t i = 0; i < symbol_count; ++i) {
        if (cdf[i] <= previous_cdf || cdf[i] > kCdfTop) return fail();
        previous_cdf = cdf[i];
    }

    uint32_t current = symbol_range_;
    uint32_t previous = 0;
    size_t decoded_symbol = symbol_count;
    for (size_t i = 0; i < symbol_count; ++i) {
        previous = current;
        const uint32_t frequency = kCdfTop - cdf[i];
        current = ((symbol_range_ >> 8u) * (frequency >> 6u)) >> 1u;
        current += kEcMinProbability *
                   static_cast<uint32_t>(symbol_count - i - 1u);
        if (current >= previous) return fail();
        if (symbol_value_ >= current) {
            decoded_symbol = i;
            break;
        }
    }
    if (decoded_symbol == symbol_count || symbol_value_ >= previous) return fail();

    symbol_range_ = previous - current;
    symbol_value_ -= current;
    const unsigned renormalization_bits =
        16u - static_cast<unsigned>(std::bit_width(symbol_range_));
    symbol_range_ <<= renormalization_bits;

    const uint64_t available_bits = static_cast<uint64_t>(std::max<int64_t>(0, symbol_max_bits_));
    const unsigned input_bits = static_cast<unsigned>(
        std::min<uint64_t>(renormalization_bits, available_bits));
    uint32_t new_data = 0;
    if (!read_input_bits(input_bits, new_data)) return fail();
    const uint32_t padded_data = new_data << (renormalization_bits - input_bits);
    symbol_value_ = padded_data ^ static_cast<uint32_t>(
        ((static_cast<uint64_t>(symbol_value_) + 1u) << renormalization_bits) - 1u);
    symbol_max_bits_ -= renormalization_bits;
    if (symbol_value_ >= symbol_range_) return fail();

    if (update_cdf) {
        const unsigned count_speed = std::min<unsigned>(
            static_cast<unsigned>(std::bit_width(static_cast<unsigned>(symbol_count)) - 1u), 2u);
        const unsigned rate = 3u + (cdf[symbol_count] > 15u ? 1u : 0u) +
                              (cdf[symbol_count] > 31u ? 1u : 0u) + count_speed;
        uint32_t target = 0;
        for (size_t i = 0; i + 1u < symbol_count; ++i) {
            if (i == decoded_symbol) target = kCdfTop;
            const uint32_t old = cdf[i];
            if (target < old) {
                cdf[i] = static_cast<uint16_t>(old - ((old - target) >> rate));
            } else {
                cdf[i] = static_cast<uint16_t>(old + ((target - old) >> rate));
            }
        }
        if (cdf[symbol_count] < 32u) ++cdf[symbol_count];
    }

    symbol = static_cast<uint8_t>(decoded_symbol);
    return true;
}

bool Av1EntropyDecoder::read_bit(uint8_t& bit) {
    std::array<uint16_t, 3> uniform_cdf{{16384, 32768, 0}};
    return read_symbol(uniform_cdf, bit, false);
}

bool Av1EntropyDecoder::read_literal(unsigned bit_count, uint32_t& value) {
    if (!valid_ || finished_ || bit_count > 32u) return fail();
    uint32_t decoded = 0;
    for (unsigned i = 0; i < bit_count; ++i) {
        uint8_t bit = 0;
        if (!read_bit(bit)) return false;
        decoded = (decoded << 1u) | bit;
    }
    value = decoded;
    return true;
}

bool Av1EntropyDecoder::finish() {
    if (!valid_) return false;
    if (finished_) return true;
    if (symbol_max_bits_ < kMinimumExitBits) return fail();

    const int64_t trailing_length = std::min<int64_t>(15, symbol_max_bits_ + 15);
    if (trailing_length <= 0 || static_cast<uint64_t>(trailing_length) > bit_position_) {
        return fail();
    }
    const size_t trailing_position = bit_position_ - static_cast<size_t>(trailing_length);
    const uint64_t skipped_bits = static_cast<uint64_t>(std::max<int64_t>(0, symbol_max_bits_));
    if (skipped_bits > total_bits_ - bit_position_) return fail();
    const size_t padding_end = bit_position_ + static_cast<size_t>(skipped_bits);
    if (padding_end != total_bits_ || (padding_end & 7u) != 0 ||
        input_bit(trailing_position) != 1u) return fail();
    for (size_t position = trailing_position + 1u; position < padding_end; ++position) {
        if (input_bit(position) != 0u) return fail();
    }

    bit_position_ = padding_end;
    finished_ = true;
    return true;
}

} // namespace litebird
