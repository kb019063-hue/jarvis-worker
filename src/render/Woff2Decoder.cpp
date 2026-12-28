// WOFF 2 container decoding: reconstruction of the transformed TrueType
// tables to SFNT bytes. The rules mirror tests/font/801-woff2-oracle.py
// (the specification-derived oracle), which was verified byte-exact against
// the reference decoder of the specification's editors and graded against
// the W3C Format corpus before this port was written. Conformance rule
// identifiers (#conform-*) appear beside refusals for parity with the
// oracle's error strings. The metadata and private blocks are checked for
// placement and padding but never inflated or interpreted.
#include "litebird/render/Woff2Decoder.hpp"
#include "litebird/net/Brotli.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace litebird {
namespace {

constexpr std::size_t kHeaderSize = 48;
constexpr std::size_t kSfntEntrySize = 16;
constexpr double kMaxPlausibleRatio = 100.0;

struct Cursor {
    const uint8_t* data = nullptr;
    std::size_t pos = 0;
    std::size_t end = 0;

    Cursor() = default;
    Cursor(const uint8_t* d, std::size_t base, std::size_t limit)
        : data(d), pos(base), end(limit) {}

    bool take(std::size_t n, const uint8_t** out) {
        if (pos + n < pos || pos + n > end) return false;
        if (out) *out = data + pos;
        pos += n;
        return true;
    }
    bool u8(uint8_t* v) {
        const uint8_t* p = nullptr;
        if (!take(1, &p)) return false;
        *v = *p;
        return true;
    }
    bool u16(uint16_t* v) {
        const uint8_t* p = nullptr;
        if (!take(2, &p)) return false;
        *v = uint16_t((uint16_t(p[0]) << 8) | p[1]);
        return true;
    }
    bool s16(int16_t* v) {
        uint16_t raw = 0;
        if (!u16(&raw)) return false;
        *v = int16_t(raw);
        return true;
    }
    bool u32(uint32_t* v) {
        const uint8_t* p = nullptr;
        if (!take(4, &p)) return false;
        *v = (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
             (uint32_t(p[2]) << 8) | uint32_t(p[3]);
        return true;
    }
    std::size_t remaining() const { return end >= pos ? end - pos : 0; }
};

// 255UInt16: all three encodings of a value are legal (#conform-encodings).
bool read255uint16(Cursor& cur, uint32_t* out) {
    uint8_t code = 0;
    if (!cur.u8(&code)) return false;
    if (code == 253) {
        uint16_t v = 0;
        if (!cur.u16(&v)) return false;
        *out = v;
        return true;
    }
    if (code == 254) {
        uint8_t v = 0;
        if (!cur.u8(&v)) return false;
        *out = uint32_t(v) + 506;
        return true;
    }
    if (code == 255) {
        uint8_t v = 0;
        if (!cur.u8(&v)) return false;
        *out = uint32_t(v) + 253;
        return true;
    }
    *out = code;
    return true;
}

// UIntBase128: at most five bytes, no leading 0x80, value fits 32 bits.
bool readBase128(Cursor& cur, uint32_t* out) {
    uint32_t result = 0;
    for (int i = 0; i < 5; ++i) {
        uint8_t code = 0;
        if (!cur.u8(&code)) return false;
        if (i == 0 && code == 0x80) return false;
        if (result & 0xFE000000) return false;
        result = (result << 7) | (code & 0x7F);
        if ((code & 0x80) == 0) {
            *out = result;
            return true;
        }
    }
    return false;
}

std::size_t round4(std::size_t v) { return (v + 3) & ~std::size_t(3); }

uint32_t ulongSum(const uint8_t* data, std::size_t size) {
    const std::size_t padded = round4(size);
    uint32_t total = 0;
    for (std::size_t i = 0; i < padded; i += 4) {
        uint32_t word = 0;
        for (int b = 0; b < 4; ++b) {
            word <<= 8;
            if (i + b < size) word |= data[i + b];
        }
        total += word;
    }
    return total;
}

struct Table {
    uint8_t tag[4] = {0, 0, 0, 0};
    uint8_t xform_version = 0;
    uint32_t orig_length = 0;
    uint32_t src_offset = 0;
    uint32_t transform_length = 0;
    bool transformed = false;
    std::vector<uint8_t> data;
};

bool sameTag(const Table& t, const char* tag) {
    return std::memcmp(t.tag, tag, 4) == 0;
}

// One transformed-glyph triplet: the flag byte lives in the flag stream and
// the coordinate bytes in the glyph stream (as the W3C generator packs them).
// The formulas mirror the oracle's triplet_decode, which is the readable
// form of the specification's WOFF 2.0 5.1.1 table.
int64_t withSign(uint8_t flag, int64_t baseval) {
    return (flag & 1) ? baseval : -baseval;
}

bool decodeTriplet(uint8_t flag, Cursor& glyph_cur, int64_t* x, int64_t* y,
                   bool* on_curve) {
    *on_curve = (flag & 0x80) == 0;
    const uint8_t f = flag & 0x7F;
    std::size_t n_bytes = f < 84 ? 1 : (f < 120 ? 2 : (f < 124 ? 3 : 4));
    const uint8_t* raw = nullptr;
    if (!glyph_cur.take(n_bytes, &raw)) return false;
    int64_t dx = 0, dy = 0;
    if (f < 10) {
        dx = 0;
        dy = withSign(flag, ((int64_t(flag & 14)) << 7) + raw[0]);
    } else if (f < 20) {
        dx = withSign(flag, ((int64_t((flag - 10) & 14)) << 7) + raw[0]);
        dy = 0;
    } else if (f < 84) {
        const int64_t b0 = int64_t(f) - 20;
        dx = withSign(flag, 1 + (b0 & 0x30) + (raw[0] >> 4));
        dy = withSign(flag >> 1, 1 + ((b0 & 0x0C) << 2) + (raw[0] & 0x0F));
    } else if (f < 120) {
        const int64_t b0 = int64_t(f) - 84;
        dx = withSign(flag, 1 + ((b0 / 12) << 8) + raw[0]);
        dy = withSign(flag >> 1, 1 + (((b0 % 12) >> 2) << 8) + raw[1]);
    } else if (f < 124) {
        const int64_t b2 = raw[1];
        dx = withSign(flag, (int64_t(raw[0]) << 4) + (b2 >> 4));
        dy = withSign(flag >> 1, ((b2 & 0x0F) << 8) + raw[2]);
    } else {
        dx = withSign(flag, (int64_t(raw[0]) << 8) + raw[1]);
        dy = withSign(flag >> 1, (int64_t(raw[2]) << 8) + raw[3]);
    }
    *x = dx;
    *y = dy;
    return true;
}

struct Point {
    int x = 0;
    int y = 0;
    bool on_curve = false;
};

// SFNT simple-glyph bytes from decoded points (the oracle's
// encode_simple_glyph): REPEAT-compressed flags, separate x/y delta bytes.
std::vector<uint8_t> encodeSimpleGlyph(const std::vector<Point>& points,
                                       const std::vector<uint16_t>& end_pts,
                                       const std::vector<uint8_t>& instructions,
                                       bool has_overlap_bit) {
    std::vector<uint8_t> out;
    auto put16 = [&](int v) {
        out.push_back(uint8_t(uint16_t(v) >> 8));
        out.push_back(uint8_t(v));
    };
    put16(int(end_pts.size()));
    int min_x = 0, min_y = 0, max_x = 0, max_y = 0;
    if (!points.empty()) {
        min_x = max_x = points[0].x;
        min_y = max_y = points[0].y;
        for (const auto& p : points) {
            min_x = std::min(min_x, p.x);
            max_x = std::max(max_x, p.x);
            min_y = std::min(min_y, p.y);
            max_y = std::max(max_y, p.y);
        }
    }
    put16(min_x);
    put16(min_y);
    put16(max_x);
    put16(max_y);
    for (auto ep : end_pts) put16(ep);
    put16(int(instructions.size()));
    out.insert(out.end(), instructions.begin(), instructions.end());
    std::vector<uint8_t> flags, x_bytes, y_bytes;
    int last_flag = -1;
    int repeat = 0;
    int last_x = 0, last_y = 0;
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& p = points[i];
        int flag = p.on_curve ? 1 : 0;
        if (has_overlap_bit && i == 0) flag |= 0x40;
        const int dx = p.x - last_x, dy = p.y - last_y;
        if (dx == 0) {
            flag |= 0x10;
        } else if (-256 <= dx && dx <= 255) {
            flag |= 0x02 | (dx > 0 ? 0x10 : 0);
            x_bytes.push_back(uint8_t(std::abs(dx)));
        } else {
            x_bytes.push_back(uint8_t(uint16_t(dx) >> 8));
            x_bytes.push_back(uint8_t(dx));
        }
        if (dy == 0) {
            flag |= 0x20;
        } else if (-256 <= dy && dy <= 255) {
            flag |= 0x04 | (dy > 0 ? 0x20 : 0);
            y_bytes.push_back(uint8_t(std::abs(dy)));
        } else {
            y_bytes.push_back(uint8_t(uint16_t(dy) >> 8));
            y_bytes.push_back(uint8_t(dy));
        }
        if (flag == last_flag && repeat != 255) {
            flags.back() |= 0x08;
            ++repeat;
        } else {
            if (repeat != 0) {
                flags.push_back(uint8_t(repeat));
                repeat = 0;
            }
            flags.push_back(uint8_t(flag));
        }
        last_x = p.x;
        last_y = p.y;
        last_flag = flag;
    }
    if (repeat != 0) flags.push_back(uint8_t(repeat));
    out.insert(out.end(), flags.begin(), flags.end());
    out.insert(out.end(), x_bytes.begin(), x_bytes.end());
    out.insert(out.end(), y_bytes.begin(), y_bytes.end());
    return out;
}

// Transformed glyf -> glyf bytes, loca values, xMins. Mirrors the oracle's
// reconstruct_glyf.
bool reconstructGlyf(const uint8_t* block, std::size_t block_size,
                     uint16_t num_glyphs_hint, std::vector<uint8_t>* glyf_out,
                     std::vector<uint32_t>* loca_out,
                     std::vector<int16_t>* x_mins, uint16_t* index_format_out) {
    Cursor cur(block, 0, block_size);
    uint16_t version = 0, option_flags = 0, num_glyphs = 0, index_format = 0;
    if (!cur.u16(&version) || !cur.u16(&option_flags) || !cur.u16(&num_glyphs) ||
        !cur.u16(&index_format))
        return false;
    if (num_glyphs_hint && num_glyphs != num_glyphs_hint)
        return false; // #conform-mustRejectLoca: numGlyphs disagrees with maxp
    if (index_format > 1) return false; // #conform-mustRejectLoca
    std::array<uint32_t, 7> sizes{};
    for (auto& s : sizes)
        if (!cur.u32(&s)) return false;
    const std::size_t header_end = cur.pos;
    uint64_t total = header_end;
    for (auto s : sizes) total += s;
    const std::size_t overlap_size =
        (option_flags & 1) ? ((std::size_t(num_glyphs) + 7) >> 3) : 0;
    if (total + overlap_size != block_size)
        return false; // #conform-mustMatchUncompressedSize: sizes must fill
    std::array<std::size_t, 7> base{};
    std::size_t p = header_end;
    for (int i = 0; i < 7; ++i) {
        base[i] = p;
        p += sizes[i];
    }
    Cursor nc_cur(block, base[0], base[0] + sizes[0]);
    Cursor np_cur(block, base[1], base[1] + sizes[1]);
    Cursor fl_cur(block, base[2], base[2] + sizes[2]);
    Cursor gs_cur(block, base[3], base[3] + sizes[3]);
    Cursor cs_cur(block, base[4], base[4] + sizes[4]);
    Cursor bb_cur(block, base[5], base[5] + sizes[5]);
    Cursor is_cur(block, base[6], base[6] + sizes[6]);
    const uint8_t* overlap_bitmap = block + p;

    const std::size_t bbox_bitmap_size = ((std::size_t(num_glyphs) + 31) >> 5) << 2;
    if (!bb_cur.take(bbox_bitmap_size, nullptr)) return false;
    const uint8_t* bbox_bitmap = block + base[5];

    struct GlyphRecord {
        std::vector<uint8_t> bytes;
        int16_t x_min = 0;
    };
    std::vector<GlyphRecord> records(num_glyphs);
    x_mins->clear();

    for (uint16_t i = 0; i < num_glyphs; ++i) {
        const bool have_bbox =
            (bbox_bitmap[i >> 3] & (0x80 >> (i & 7))) != 0;
        int16_t n_contours = 0;
        if (!nc_cur.s16(&n_contours)) return false;
        std::vector<uint8_t> explicit_bbox;
        if (have_bbox) {
            const uint8_t* b = nullptr;
            if (!bb_cur.take(8, &b)) return false;
            explicit_bbox.assign(b, b + 8);
        }
        if (n_contours == -1) {
            // composite (#conform-mustHaveCompositeBBox)
            if (!have_bbox) return false;
            std::vector<uint8_t> rec;
            auto put16 = [&](uint16_t v) {
                rec.push_back(uint8_t(v >> 8));
                rec.push_back(uint8_t(v));
            };
            put16(0xFFFF);
            rec.insert(rec.end(), explicit_bbox.begin(), explicit_bbox.end());
            bool more = true;
            bool have_instructions = false;
            while (more) {
                uint16_t flags = 0, glyph_index = 0;
                if (!cs_cur.u16(&flags) || !cs_cur.u16(&glyph_index)) return false;
                put16(flags);
                put16(glyph_index);
                more = (flags & 0x0020) != 0;
                if (!more) have_instructions = (flags & 0x0100) != 0;
                const std::size_t arg_size = (flags & 0x0001) ? 4 : 2;
                const uint8_t* a = nullptr;
                if (!cs_cur.take(arg_size, &a)) return false;
                rec.insert(rec.end(), a, a + arg_size);
                if (flags & 0x0008) {
                    const uint8_t* q = nullptr;
                    if (!cs_cur.take(2, &q)) return false;
                    rec.insert(rec.end(), q, q + 2);
                } else if (flags & 0x0040) {
                    const uint8_t* q = nullptr;
                    if (!cs_cur.take(4, &q)) return false;
                    rec.insert(rec.end(), q, q + 4);
                } else if (flags & 0x0080) {
                    const uint8_t* q = nullptr;
                    if (!cs_cur.take(8, &q)) return false;
                    rec.insert(rec.end(), q, q + 8);
                }
            }
            if (have_instructions) {
                uint32_t instr_len = 0;
                if (!read255uint16(gs_cur, &instr_len)) return false;
                const uint8_t* q = nullptr;
                if (!is_cur.take(instr_len, &q)) return false;
                rec.push_back(uint8_t(instr_len >> 8));
                rec.push_back(uint8_t(instr_len));
                rec.insert(rec.end(), q, q + instr_len);
            }
            records[i].bytes = std::move(rec);
            records[i].x_min = int16_t((uint16_t(explicit_bbox[0]) << 8) |
                                       explicit_bbox[1]);
        } else if (n_contours > 0) {
            // simple glyph
            std::vector<uint16_t> end_pts;
            uint32_t total_points = 0;
            for (int c = 0; c < n_contours; ++c) {
                uint32_t n = 0;
                if (!read255uint16(np_cur, &n)) return false;
                total_points += n;
                if (total_points - 1 > 0xFFFF) return false;
                end_pts.push_back(uint16_t(total_points - 1));
            }
            if (total_points >= (1u << 27)) return false;
            std::vector<Point> points(total_points);
            int last_x = 0, last_y = 0;
            for (uint32_t k = 0; k < total_points; ++k) {
                uint8_t flag = 0;
                if (!fl_cur.u8(&flag)) return false;
                int64_t dx = 0, dy = 0;
                bool on = false;
                if (!decodeTriplet(flag, gs_cur, &dx, &dy, &on)) return false;
                last_x += int(dx);
                last_y += int(dy);
                if (last_x < -32768 || last_x > 32767 || last_y < -32768 ||
                    last_y > 32767)
                    return false;
                points[k] = {last_x, last_y, on};
            }
            uint32_t instr_len = 0;
            if (!read255uint16(gs_cur, &instr_len)) return false;
            const uint8_t* q = nullptr;
            if (!is_cur.take(instr_len, &q)) return false;
            std::vector<uint8_t> instructions(q, q + instr_len);
            const bool has_overlap =
                overlap_size && ((overlap_bitmap[i >> 3] & (0x80 >> (i & 7))) != 0);
            std::vector<uint8_t> rec =
                encodeSimpleGlyph(points, end_pts, instructions, has_overlap);
            if (have_bbox) std::copy(explicit_bbox.begin(), explicit_bbox.end(),
                                     rec.begin() + 2);
            records[i].bytes = std::move(rec);
            records[i].x_min = int16_t((uint16_t(records[i].bytes[2]) << 8) |
                                       records[i].bytes[3]);
        } else {
            // empty glyph (#conform-mustMatchUncompressedSize)
            if (have_bbox) return false;
            records[i].x_min = 0;
        }
    }
    if (nc_cur.remaining() || np_cur.remaining() || fl_cur.remaining() ||
        gs_cur.remaining() || cs_cur.remaining() || bb_cur.remaining() ||
        is_cur.remaining())
        return false;

    std::vector<uint8_t> glyf;
    loca_out->clear();
    for (auto& rec : records) {
        loca_out->push_back(uint32_t(glyf.size()));
        glyf.insert(glyf.end(), rec.bytes.begin(), rec.bytes.end());
        while (glyf.size() & 3) glyf.push_back(0);
        x_mins->push_back(rec.x_min);
    }
    loca_out->push_back(uint32_t(glyf.size()));
    *glyf_out = std::move(glyf);
    *index_format_out = index_format;
    return true;
}

// Transformed hmtx -> hmtx bytes (the oracle's reconstruct_hmtx).
bool reconstructHmtx(const uint8_t* block, std::size_t block_size,
                     uint16_t num_glyphs, uint16_t num_hmetrics,
                     const std::vector<int16_t>& x_mins,
                     std::vector<uint8_t>* out) {
    Cursor cur(block, 0, block_size);
    uint8_t flags = 0;
    if (!cur.u8(&flags)) return false;
    if (flags & 0xFC) return false; // #conform-reservedFlagsMustBeZero
    const bool has_lsb = (flags & 1) == 0;
    const bool has_trailing_lsb = (flags & 2) == 0;
    if (has_lsb && has_trailing_lsb)
        return false; // #conform-transformFlagsMustBeSet
    if (num_hmetrics > num_glyphs || num_hmetrics < 1) return false;
    if (x_mins.size() < num_glyphs) return false;
    std::vector<uint16_t> advances(num_hmetrics);
    for (uint16_t i = 0; i < num_hmetrics; ++i)
        if (!cur.u16(&advances[i])) return false;
    std::vector<int16_t> lsbs(num_glyphs);
    for (uint16_t i = 0; i < num_hmetrics; ++i) {
        if (has_lsb) {
            if (!cur.s16(&lsbs[i])) return false;
        } else {
            lsbs[i] = x_mins[i];
        }
    }
    for (uint16_t i = num_hmetrics; i < num_glyphs; ++i) {
        if (has_trailing_lsb) {
            if (!cur.s16(&lsbs[i])) return false;
        } else {
            lsbs[i] = x_mins[i];
        }
    }
    if (cur.remaining()) return false;
    out->clear();
    for (uint16_t i = 0; i < num_glyphs; ++i) {
        if (i < num_hmetrics) {
            out->push_back(uint8_t(advances[i] >> 8));
            out->push_back(uint8_t(advances[i]));
        }
        out->push_back(uint8_t(uint16_t(lsbs[i]) >> 8));
        out->push_back(uint8_t(lsbs[i]));
    }
    return true;
}

// Canonical SFNT: directory tag-sorted, data blocks in the given layout
// order, four-byte padding, per-table checksums and head.checkSumAdjustment
// over the whole file (the oracle's assemble_sfnt).
bool assembleSfnt(const uint8_t flavor[4],
                  std::vector<Table*>& layout_order, std::vector<uint8_t>* out) {
    const std::size_t num_tables = layout_order.size();
    std::size_t max_pow2 = 0;
    while ((std::size_t(1) << (max_pow2 + 1)) <= num_tables) ++max_pow2;
    const std::size_t search_range = (std::size_t(1) << max_pow2) * kSfntEntrySize;
    const std::size_t range_shift = num_tables * kSfntEntrySize - search_range;
    out->clear();
    auto put32 = [&](std::size_t at, uint32_t v) {
        (*out)[at] = uint8_t(v >> 24);
        (*out)[at + 1] = uint8_t(v >> 16);
        (*out)[at + 2] = uint8_t(v >> 8);
        (*out)[at + 3] = uint8_t(v);
    };
    out->insert(out->end(), flavor, flavor + 4);
    out->push_back(uint8_t(num_tables >> 8));
    out->push_back(uint8_t(num_tables));
    out->push_back(uint8_t(search_range >> 8));
    out->push_back(uint8_t(search_range));
    out->push_back(uint8_t(max_pow2 >> 8));
    out->push_back(uint8_t(max_pow2));
    out->push_back(uint8_t(range_shift >> 8));
    out->push_back(uint8_t(range_shift));
    // data blocks are placed in the given order
    std::size_t offset = 12 + num_tables * kSfntEntrySize;
    std::vector<std::size_t> offsets(num_tables), lengths(num_tables);
    std::size_t head_slot = SIZE_MAX;
    for (std::size_t i = 0; i < num_tables; ++i) {
        offsets[i] = offset;
        lengths[i] = layout_order[i]->data.size();
        offset += round4(lengths[i]);
        if (sameTag(*layout_order[i], "head")) head_slot = i;
    }
    // directory entries are tag-sorted and reference the placed blocks
    std::vector<std::size_t> sorted_idx(num_tables);
    for (std::size_t i = 0; i < num_tables; ++i) sorted_idx[i] = i;
    std::sort(sorted_idx.begin(), sorted_idx.end(), [&](std::size_t a, std::size_t b) {
        return std::memcmp(layout_order[a]->tag, layout_order[b]->tag, 4) < 0;
    });
    for (std::size_t idx : sorted_idx) {
        const Table& t = *layout_order[idx];
        out->insert(out->end(), t.tag, t.tag + 4);
        std::vector<uint8_t> copy = t.data;
        if (idx == head_slot && copy.size() >= 12)
            copy[8] = copy[9] = copy[10] = copy[11] = 0;
        const uint32_t checksum = ulongSum(copy.data(), copy.size());
        out->push_back(uint8_t(checksum >> 24));
        out->push_back(uint8_t(checksum >> 16));
        out->push_back(uint8_t(checksum >> 8));
        out->push_back(uint8_t(checksum));
        out->resize(out->size() + 4);
        put32(out->size() - 4, uint32_t(offsets[idx]));
        out->resize(out->size() + 4);
        put32(out->size() - 4, uint32_t(lengths[idx]));
    }
    for (std::size_t i = 0; i < num_tables; ++i) {
        const auto& bytes = layout_order[i]->data;
        out->insert(out->end(), bytes.begin(), bytes.end());
        while (out->size() & 3) out->push_back(0);
    }
    if (head_slot != SIZE_MAX && lengths[head_slot] >= 12) {
        const std::size_t at = offsets[head_slot] + 8;
        put32(at, 0);
        const uint32_t adjust = 0xB1B0AFBA - ulongSum(out->data(), out->size());
        put32(at, adjust);
    }
    return true;
}

} // namespace

bool decode_woff2(const std::vector<uint8_t>& input, std::vector<uint8_t>& out,
                  std::size_t max_bytes) {
    out.clear();
    if (input.size() < kHeaderSize) return false;

    Cursor hdr(input.data(), 0, input.size());
    const uint8_t* sig = nullptr;
    const uint8_t* flavor = nullptr;
    if (!hdr.take(4, &sig) || std::memcmp(sig, "wOF2", 4) != 0) return false;
    if (!hdr.take(4, &flavor)) return false;
    if (std::memcmp(flavor, "ttcf", 4) == 0)
        return false; // collections are out of scope
    uint32_t length = 0, total_sfnt_size = 0, total_compressed_size = 0;
    uint16_t num_tables = 0, reserved = 0, major = 0, minor = 0;
    uint32_t meta_offset = 0, meta_length = 0, meta_orig_length = 0;
    uint32_t priv_offset = 0, priv_length = 0;
    if (!hdr.u32(&length) || !hdr.u16(&num_tables) || !hdr.u16(&reserved) ||
        !hdr.u32(&total_sfnt_size) || !hdr.u32(&total_compressed_size) ||
        !hdr.u16(&major) || !hdr.u16(&minor) || !hdr.u32(&meta_offset) ||
        !hdr.u32(&meta_length) || !hdr.u32(&meta_orig_length) ||
        !hdr.u32(&priv_offset) || !hdr.u32(&priv_length))
        return false;
    if (length != input.size()) return false; // #conform-mustMatchUncompressedSize
    if (num_tables == 0) return false;
    if (reserved != 0) return false;

    // directory
    Cursor dir_cur(input.data(), kHeaderSize, input.size());
    std::vector<Table> tables(num_tables);
    uint64_t src_end = 0;
    for (uint16_t i = 0; i < num_tables; ++i) {
        Table& t = tables[i];
        uint8_t flag_byte = 0;
        if (!dir_cur.u8(&flag_byte)) return false;
        const uint8_t code = flag_byte & 0x3F;
        if (code == 63) {
            const uint8_t* p = nullptr;
            if (!dir_cur.take(4, &p)) return false;
            std::memcpy(t.tag, p, 4);
        } else {
            static const char kKnownTags[63][5] = {
                "cmap", "head", "hhea", "hmtx", "maxp", "name", "OS/2", "post",
                "cvt ", "fpgm", "glyf", "loca", "prep", "CFF ", "VORG", "EBDT",
                "EBLC", "gasp", "hdmx", "kern", "LTSH", "PCLT", "VDMX", "vhea",
                "vmtx", "BASE", "GDEF", "GPOS", "GSUB", "EBSC", "JSTF", "MATH",
                "CBDT", "CBLC", "COLR", "CPAL", "SVG ", "sbix", "acnt", "avar",
                "bdat", "bloc", "bsln", "cvar", "fdsc", "feat", "fmtx", "fvar",
                "gvar", "hsty", "just", "lcar", "mort", "morx", "opbd", "prop",
                "trak", "Zapf", "Silf", "Glat", "Gloc", "Feat", "Sill"};
            std::memcpy(t.tag, kKnownTags[code], 4);
        }
        if (!readBase128(dir_cur, &t.orig_length)) return false;
        t.xform_version = flag_byte >> 6;
        const bool glyf_or_loca = sameTag(t, "glyf") || sameTag(t, "loca");
        t.transformed = glyf_or_loca ? (t.xform_version != 3)
                                     : (t.xform_version != 0);
        t.transform_length = t.orig_length;
        if (t.transformed) {
            if (!readBase128(dir_cur, &t.transform_length)) return false;
            if (sameTag(t, "loca") && t.transform_length != 0)
                return false; // #conform-transformedLocaMustBeZero
        }
        t.src_offset = uint32_t(src_end);
        src_end += t.transform_length;
        if (src_end > 0xFFFFFFFFu) return false;
    }
    // duplicate tags are refused (the W3C conformance requires a rejection)
    for (uint16_t i = 0; i < num_tables; ++i)
        for (uint16_t j = i + 1; j < num_tables; ++j)
            if (std::memcmp(tables[i].tag, tables[j].tag, 4) == 0) return false;
    // glyf and loca pair up and share their transform
    const Table* glyf_t = nullptr;
    const Table* loca_t = nullptr;
    for (auto& t : tables) {
        if (sameTag(t, "glyf")) glyf_t = &t;
        if (sameTag(t, "loca")) loca_t = &t;
    }
    if ((glyf_t != nullptr) != (loca_t != nullptr))
        return false; // #conform-transformedLocaMustAccompanyGlyf
    if (glyf_t && loca_t && glyf_t->transformed != loca_t->transformed)
        return false; // #conform-transformedLocaMustAccompanyGlyf

    // compressed block placement and padding
    const std::size_t dir_end = dir_cur.pos;
    if (total_compressed_size > input.size() ||
        dir_end + total_compressed_size > input.size())
        return false; // #conform-mustMatchUncompressedSize
    std::size_t src = round4(dir_end + total_compressed_size);
    if (src > input.size()) return false;
    for (std::size_t i = dir_end + total_compressed_size; i < src; ++i)
        if (input[i]) return false;
    if (meta_offset) {
        if (meta_offset != src || meta_offset >= input.size() ||
            input.size() - meta_offset < meta_length)
            return false;
        if (meta_length && !meta_orig_length) return false;
        // metadata is never inflated or interpreted
        const std::size_t end = meta_offset + meta_length;
        if (priv_offset) {
            const std::size_t padded = round4(end);
            if (padded > input.size()) return false;
            for (std::size_t i = end; i < padded; ++i)
                if (input[i]) return false;
            src = padded;
        } else {
            if (end != input.size()) return false; // #conform-metadata-noprivatepad
            src = end;
        }
    }
    if (priv_offset) {
        if (priv_offset != src || priv_offset >= input.size() ||
            input.size() - priv_offset < priv_length)
            return false;
        src = priv_offset + priv_length;
    }
    if (round4(src) != input.size() && src != input.size()) return false;

    // plausibility and decompression
    const double ratio = double(src_end) / double(input.size());
    if (ratio > kMaxPlausibleRatio) return false;
    if (src_end > max_bytes) return false;
    std::vector<uint8_t> stream;
    if (!Brotli::decompress(input.data() + dir_end, total_compressed_size, stream,
                            std::size_t(src_end), nullptr))
        return false;
    if (stream.size() != src_end) return false;

    // two-pass reconstruction: glyf/loca first, then hmtx (which needs the
    // xMins), then the remaining tables in stream order
    for (auto& t : tables) {
        if (t.transformed) continue;
        if (std::size_t(t.src_offset) + t.orig_length > stream.size()) return false;
        t.data.assign(stream.begin() + t.src_offset,
                      stream.begin() + t.src_offset + t.orig_length);
        if (sameTag(t, "head") && t.data.size() < 12) return false;
    }
    std::vector<int16_t> x_mins;
    uint16_t index_format = 0;
    if (glyf_t) {
        Table* glyf = nullptr;
        Table* loca = nullptr;
        for (auto& t : tables) {
            if (sameTag(t, "glyf")) glyf = &t;
            if (sameTag(t, "loca")) loca = &t;
        }
        uint16_t maxp_glyphs = 0;
        const Table* maxp = nullptr;
        for (auto& t : tables)
            if (sameTag(t, "maxp")) maxp = &t;
        if (!maxp || maxp->data.size() < 6) return false;
        maxp_glyphs =
            uint16_t((maxp->data[4] << 8) | maxp->data[5]);
        if (std::size_t(glyf->src_offset) + glyf->transform_length > stream.size())
            return false;
        std::vector<uint32_t> loca_values;
        std::vector<uint8_t> glyf_bytes;
        if (glyf->transformed) {
            if (!reconstructGlyf(stream.data() + glyf->src_offset,
                                 glyf->transform_length, maxp_glyphs, &glyf_bytes,
                                 &loca_values, &x_mins, &index_format))
                return false;
            if (loca->orig_length !=
                (index_format ? 4u : 2u) * (uint32_t(maxp_glyphs) + 1))
                return false; // #conform-OriginalLocaSize
            glyf->data = std::move(glyf_bytes);
            loca->data.clear();
            for (uint32_t v : loca_values) {
                if (index_format == 0) {
                    if (v & 1) return false;
                    const uint32_t half = v >> 1;
                    if (half > 0xFFFF) return false;
                    loca->data.push_back(uint8_t(half >> 8));
                    loca->data.push_back(uint8_t(half));
                } else {
                    loca->data.push_back(uint8_t(v >> 24));
                    loca->data.push_back(uint8_t(v >> 16));
                    loca->data.push_back(uint8_t(v >> 8));
                    loca->data.push_back(uint8_t(v));
                }
            }
        } else {
            // raw glyf/loca: xMins come from each glyph record, with
            // head.indexToLocFormat deciding the loca entry width
            if (std::size_t(loca->src_offset) + loca->orig_length > stream.size())
                return false;
            const Table* head = nullptr;
            for (auto& t : tables)
                if (sameTag(t, "head")) head = &t;
            index_format = 0;
            if (head && head->data.size() >= 52)
                index_format =
                    uint16_t((head->data[50] << 8) | head->data[51]);
            const std::size_t entry_size = index_format ? 4 : 2;
            const std::size_t entries = loca->orig_length / entry_size;
            if (entries != std::size_t(maxp_glyphs) + 1) return false;
            const uint8_t* lp = stream.data() + loca->src_offset;
            const uint8_t* gp = stream.data() + glyf->src_offset;
            x_mins.assign(maxp_glyphs, 0);
            for (uint16_t g = 0; g < maxp_glyphs; ++g) {
                uint32_t off = 0, next = 0;
                if (index_format) {
                    off = (uint32_t(lp[4 * g]) << 24) | (uint32_t(lp[4 * g + 1]) << 16) |
                          (uint32_t(lp[4 * g + 2]) << 8) | lp[4 * g + 3];
                    next = (uint32_t(lp[4 * g + 4]) << 24) |
                           (uint32_t(lp[4 * g + 5]) << 16) |
                           (uint32_t(lp[4 * g + 6]) << 8) | lp[4 * g + 7];
                } else {
                    off = 2u * ((uint32_t(lp[2 * g]) << 8) | lp[2 * g + 1]);
                    next = 2u * ((uint32_t(lp[2 * g + 2]) << 8) | lp[2 * g + 3]);
                }
                if (off == next) continue; // empty glyph record
                if (off + 4 > glyf->orig_length || next < off) return false;
                x_mins[g] = int16_t((uint16_t(gp[off + 2]) << 8) | gp[off + 3]);
            }
        }
    }
    for (auto& t : tables) {
        if (!t.transformed || sameTag(t, "glyf") || sameTag(t, "loca")) continue;
        if (sameTag(t, "hmtx")) {
            uint16_t num_glyphs = 0, num_hmetrics = 0;
            const Table* maxp = nullptr;
            const Table* hhea = nullptr;
            for (auto& u : tables) {
                if (sameTag(u, "maxp")) maxp = &u;
                if (sameTag(u, "hhea")) hhea = &u;
            }
            if (!maxp || maxp->data.size() < 6 || !hhea || hhea->data.size() < 36)
                return false;
            num_glyphs = uint16_t((maxp->data[4] << 8) | maxp->data[5]);
            num_hmetrics = uint16_t((hhea->data[34] << 8) | hhea->data[35]);
            if (x_mins.size() < num_glyphs) return false;
            if (!reconstructHmtx(stream.data() + t.src_offset, t.transform_length,
                                 num_glyphs, num_hmetrics, x_mins, &t.data))
                return false;
        } else {
            return false; // #conform-mustMatchUncompressedSize: transform unknown
        }
    }

    // the flavor must describe the outlines the file actually carries
    const bool has_cff = std::any_of(tables.begin(), tables.end(),
                                     [](const Table& t) { return sameTag(t, "CFF "); });
    const bool has_glyf = glyf_t != nullptr;
    if (std::memcmp(flavor, "OTTO", 4) == 0) {
        if (!has_cff || has_glyf) return false;
    } else if (std::memcmp(flavor, "\x00\x01\x00\x00", 4) == 0 ||
               std::memcmp(flavor, "true", 4) == 0) {
        if (has_cff || !has_glyf) return false;
    }

    // canonical layout: directory tag-sorted; data blocks in stream order,
    // with transformed loca placed immediately after its glyf (as the
    // reference decoder emits it)
    std::vector<Table*> stream_order;
    for (auto& t : tables) stream_order.push_back(&t);
    std::stable_sort(stream_order.begin(), stream_order.end(),
                     [](const Table* a, const Table* b) {
                         return a->src_offset < b->src_offset;
                     });
    if (glyf_t && glyf_t->transformed) {
        std::vector<Table*> reordered;
        for (Table* t : stream_order) {
            if (sameTag(*t, "loca")) continue;
            reordered.push_back(t);
            if (sameTag(*t, "glyf")) {
                for (Table* u : stream_order)
                    if (sameTag(*u, "loca")) reordered.push_back(u);
            }
        }
        stream_order = std::move(reordered);
    }
    std::vector<uint8_t> sfnt;
    if (!assembleSfnt(flavor, stream_order, &sfnt)) return false;
    if (sfnt.size() > max_bytes) return false;
    out = std::move(sfnt);
    return true;
}

} // namespace litebird
