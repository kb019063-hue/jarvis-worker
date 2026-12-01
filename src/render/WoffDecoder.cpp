#include "litebird/render/WoffDecoder.hpp"
#include "litebird/net/Deflate.hpp"

#include <algorithm>

namespace litebird {
namespace {
uint16_t u16(const std::vector<uint8_t>& b, std::size_t p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(b[p]) << 8) | b[p + 1]);
}
uint32_t u32(const std::vector<uint8_t>& b, std::size_t p) {
    return (static_cast<uint32_t>(b[p]) << 24) | (static_cast<uint32_t>(b[p + 1]) << 16) |
           (static_cast<uint32_t>(b[p + 2]) << 8) | b[p + 3];
}
void put16(std::vector<uint8_t>& b, std::size_t p, uint16_t v) {
    b[p] = static_cast<uint8_t>(v >> 8); b[p + 1] = static_cast<uint8_t>(v);
}
void put32(std::vector<uint8_t>& b, std::size_t p, uint32_t v) {
    b[p] = static_cast<uint8_t>(v >> 24); b[p + 1] = static_cast<uint8_t>(v >> 16);
    b[p + 2] = static_cast<uint8_t>(v >> 8); b[p + 3] = static_cast<uint8_t>(v);
}
std::size_t padded(std::size_t n) { return (n + 3) & ~std::size_t(3); }
bool range(std::size_t off, std::size_t len, std::size_t size) {
    return off <= size && len <= size - off;
}
uint32_t checksum(const uint8_t* data, std::size_t len, bool head = false) {
    uint32_t sum = 0;
    for (std::size_t i = 0; i < len; ++i) {
        if (head && i >= 8 && i < 12) continue; // checkSumAdjustment is zero for the table checksum
        sum += static_cast<uint32_t>(data[i]) << (24 - 8 * (i % 4));
    }
    return sum;
}

// Deflate's generic zlib reader accepts trailing bytes for other consumers.
// A WOFF table is exactly one zlib stream, so require exact consumption here.
bool inflate_table(const uint8_t* data, std::size_t len, std::vector<uint8_t>& out,
                   std::size_t original) {
    if (len < 6 || (data[0] & 15) != 8 || (data[0] >> 4) > 7 ||
        ((static_cast<unsigned>(data[0]) << 8) | data[1]) % 31 != 0 || (data[1] & 32)) return false;
    std::size_t consumed = 0;
    if (!Deflate::inflate_raw(data + 2, len - 6, out, original, &consumed) ||
        consumed != len - 6 || out.size() != original) return false;
    const uint32_t adler = (static_cast<uint32_t>(data[len - 4]) << 24) |
        (static_cast<uint32_t>(data[len - 3]) << 16) |
        (static_cast<uint32_t>(data[len - 2]) << 8) | data[len - 1];
    return Deflate::adler32(out.data(), out.size()) == adler;
}
struct Table {
    uint32_t tag, offset, compressed, original, sum;
    std::size_t destination{0};
};
} // namespace

bool decode_woff1(const std::vector<uint8_t>& input, std::vector<uint8_t>& out,
                  std::size_t max_bytes) {
    // No partial output can escape on failure, including a late table failure.
    out.clear();
    // Callers may tighten the budget, not widen the parser's absolute cap.
    max_bytes = std::min(max_bytes, std::size_t(32u * 1024u * 1024u));
    if (input.size() < 44 || input.size() > max_bytes ||
        u32(input, 0) != 0x774f4646 || u32(input, 8) != input.size() || u16(input, 14) != 0) return false;
    const std::size_t count = u16(input, 12);
    // SFNT searchRange/rangeShift are uint16 fields; also bound directory work.
    if (!count || count > 4095 || !range(44, count * 20, input.size())) return false;
    const std::size_t total = u32(input, 16);
    std::size_t calculated = 12 + count * 16;
    if (total > max_bytes || total < calculated || total % 4) return false;

    std::vector<Table> tables;
    tables.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto p = 44 + i * 20;
        Table t{u32(input, p), u32(input, p + 4), u32(input, p + 8),
                u32(input, p + 12), u32(input, p + 16)};
        if (t.compressed > t.original || t.original > max_bytes ||
            t.offset % 4 || !range(t.offset, t.compressed, input.size()) ||
            padded(t.original) > total - calculated) return false;
        calculated += padded(t.original);
        tables.push_back(t);
    }
    if (calculated != total) return false;

    // Recreate physical table order, independently of directory/tag order.
    std::stable_sort(tables.begin(), tables.end(), [](const Table& a, const Table& b) {
        return a.offset < b.offset || (a.offset == b.offset && a.compressed < b.compressed);
    });
    std::size_t cursor = 44 + count * 20;
    for (auto& t : tables) {
        if (t.offset != cursor || !range(cursor, padded(t.compressed), input.size())) return false;
        const auto end = cursor + t.compressed;
        cursor += padded(t.compressed);
        for (auto p = end; p < cursor; ++p) if (input[p]) return false;
    }

    // Metadata/private payloads are informational. Validate container ranges
    // and ordering, but never reject a font because its metadata XML/zlib is
    // malformed, nor allocate from metaOrigLength (WOFF 1 section 7).
    const std::size_t meta = u32(input, 24), meta_len = u32(input, 28);
    const std::size_t meta_original = u32(input, 32);
    const std::size_t priv = u32(input, 36), priv_len = u32(input, 40);
    if (!meta) {
        if (meta_len || meta_original) return false;
    } else {
        if (meta != cursor || !meta_len || !meta_original || !range(meta, meta_len, input.size())) return false;
        cursor += meta_len;
    }
    if (!priv) {
        if (priv_len) return false;
    } else {
        const auto aligned = padded(cursor);
        if (priv != aligned || !priv_len || !range(cursor, aligned - cursor, input.size()) ||
            !range(priv, priv_len, input.size())) return false;
        for (; cursor < aligned; ++cursor) if (input[cursor]) return false;
        cursor += priv_len;
    }
    if (cursor != input.size()) return false; // no trailing/unreferenced data

    std::vector<uint8_t> result(total, 0);
    put32(result, 0, u32(input, 4));
    put16(result, 4, static_cast<uint16_t>(count));
    uint16_t power = 1, selector = 0;
    while (static_cast<std::size_t>(power) * 2 <= count) { power *= 2; ++selector; }
    put16(result, 6, static_cast<uint16_t>(power * 16));
    put16(result, 8, selector);
    put16(result, 10, static_cast<uint16_t>(count * 16 - power * 16));
    cursor = 12 + count * 16;
    std::size_t head = 0;
    for (auto& t : tables) {
        t.destination = cursor;
        if (t.compressed == t.original) {
            std::copy_n(input.begin() + t.offset, t.original, result.begin() + cursor);
        } else {
            std::vector<uint8_t> bytes;
            if (!inflate_table(input.data() + t.offset, t.compressed, bytes, t.original)) return false;
            std::copy(bytes.begin(), bytes.end(), result.begin() + cursor);
        }
        const bool is_head = t.tag == 0x68656164;
        if (is_head) {
            if (t.original < 12) return false;
            head = cursor;
        }
        if (checksum(result.data() + cursor, t.original, is_head) != t.sum) return false;
        cursor += padded(t.original);
    }
    std::sort(tables.begin(), tables.end(), [](const Table& a, const Table& b) { return a.tag < b.tag; });
    for (std::size_t i = 0; i < count; ++i) {
        if (i && tables[i - 1].tag == tables[i].tag) return false;
        const auto& t = tables[i];
        const auto p = 12 + i * 16;
        put32(result, p, t.tag); put32(result, p + 4, t.sum);
        put32(result, p + 8, static_cast<uint32_t>(t.destination)); put32(result, p + 12, t.original);
    }
    // WOFF consumers may reorder tables; recompute the whole-font adjustment
    // for this directory/physical layout rather than retaining a stale one.
    if (head) {
        put32(result, head + 8, 0);
        put32(result, head + 8, 0xb1b0afba - checksum(result.data(), result.size()));
    }
    out = std::move(result);
    return true;
}
} // namespace litebird
