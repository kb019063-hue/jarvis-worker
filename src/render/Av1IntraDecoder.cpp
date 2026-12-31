// Spec-exact AV1 still-picture intra-frame decoder. Python reference:
// tools/conformance/av1_oracle.py (verified against the libheif reference
// corpus in tests/media/avif/corpus.json). Tables: Av1SpecTables.
#include "litebird/render/Av1IntraDecoder.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstring>
#include <map>

#include "litebird/render/Av1EntropyDecoder.hpp"
#include "litebird/render/Av1SpecTables.hpp"

namespace litebird {
namespace {

using av1spec::Table;

// ---- 03.symbols.md constants -------------------------------------------

constexpr int BLOCK_4X4 = 0, BLOCK_4X8 = 1, BLOCK_8X4 = 2, BLOCK_8X8 = 3,
              BLOCK_8X16 = 4, BLOCK_16X8 = 5, BLOCK_16X16 = 6, BLOCK_16X32 = 7,
              BLOCK_32X16 = 8, BLOCK_32X32 = 9, BLOCK_32X64 = 10,
              BLOCK_64X32 = 11, BLOCK_64X64 = 12, BLOCK_64X128 = 13,
              BLOCK_128X64 = 14, BLOCK_128X128 = 15, BLOCK_4X16 = 16,
              BLOCK_16X4 = 17, BLOCK_8X32 = 18, BLOCK_32X8 = 19,
              BLOCK_16X64 = 20, BLOCK_64X16 = 21;

constexpr int NUM4_W[22] = {1, 1, 2, 2, 2, 4, 4, 4, 8, 8, 8, 16,
                            16, 16, 32, 32, 1, 4, 2, 8, 4, 16};
constexpr int NUM4_H[22] = {1, 2, 1, 2, 4, 2, 4, 8, 4, 8, 16, 8,
                            16, 32, 16, 32, 4, 1, 8, 2, 16, 4};
constexpr int MI_WL[22] = {0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4,
                           4, 4, 5, 5, 0, 2, 1, 3, 2, 4};
constexpr int MI_HL[22] = {0, 1, 0, 1, 2, 1, 2, 3, 2, 3, 4, 3,
                           4, 5, 4, 5, 2, 0, 3, 1, 4, 2};

constexpr int TX_4X4 = 0, TX_8X8 = 1, TX_16X16 = 2, TX_32X32 = 3, TX_64X64 = 4,
              TX_4X8 = 5, TX_8X4 = 6, TX_8X16 = 7, TX_16X8 = 8,
              TX_16X32 = 9, TX_32X16 = 10, TX_32X64 = 11, TX_64X32 = 12,
              TX_4X16 = 13, TX_16X4 = 14, TX_8X32 = 15, TX_32X8 = 16,
              TX_16X64 = 17, TX_64X16 = 18;
constexpr int TX_W[19] = {4, 8, 16, 32, 64, 4, 8, 8, 16, 16, 32, 32,
                          64, 4, 16, 8, 32, 16, 64};
constexpr int TX_H[19] = {4, 8, 16, 32, 64, 8, 4, 16, 8, 32, 16, 64,
                          32, 16, 4, 32, 8, 64, 16};
constexpr int TX_WL[19] = {2, 3, 4, 5, 6, 2, 3, 3, 4, 4, 5, 5,
                           6, 2, 4, 3, 5, 4, 6};
constexpr int TX_HL[19] = {2, 3, 4, 5, 6, 3, 2, 4, 3, 5, 4, 6,
                           5, 4, 2, 5, 3, 6, 4};
constexpr int TX_SQR[19] = {0, 1, 2, 3, 4, 0, 0, 1, 1, 2, 2, 3,
                            3, 0, 0, 1, 1, 2, 2};
constexpr int TX_SQR_UP[19] = {0, 1, 2, 3, 4, 1, 1, 2, 2, 3, 3, 4,
                               4, 2, 2, 3, 3, 4, 4};
constexpr int TRANSFORM_ROW_SHIFT[19] = {0, 1, 2, 2, 2, 0, 0, 1, 1, 1,
                                         1, 1, 1, 1, 1, 2, 2, 2, 2};
constexpr int MAX_TX_SIZE_RECT[22] = {
    TX_4X4, TX_4X8, TX_8X4, TX_8X8, TX_8X16, TX_16X8, TX_16X16, TX_16X32,
    TX_32X16, TX_32X32, TX_32X64, TX_64X32, TX_64X64, TX_64X64, TX_64X64,
    TX_64X64, TX_4X16, TX_16X4, TX_8X32, TX_32X8, TX_16X64, TX_64X16};
constexpr int SPLIT_TX_SIZE[19] = {
    TX_4X4, TX_4X4, TX_8X8, TX_16X16, TX_32X32, TX_4X4, TX_4X4, TX_8X8, TX_8X8,
    TX_16X16, TX_16X16, TX_32X32, TX_32X32, TX_4X8, TX_8X4, TX_8X16, TX_16X8,
    TX_16X32, TX_32X16};

// intra modes
constexpr int DC_PRED = 0, V_PRED = 1, H_PRED = 2, D45_PRED = 3, D67_PRED = 4,
              D113_PRED = 5, D157_PRED = 6, D203_PRED = 7, D247_PRED = 8,
              SMOOTH_PRED = 9, SMOOTH_V_PRED = 10, SMOOTH_H_PRED = 11,
              PAETH_PRED = 12, UV_CFL_PRED = 13;
constexpr int INTRA_MODE_CTX[13] = {0, 1, 2, 3, 4, 4, 4, 4, 3, 0, 1, 2, 0};
// tx types
constexpr int DCT_DCT = 0, ADST_DCT = 1, DCT_ADST = 2, ADST_ADST = 3,
              FLIPADST_DCT = 4, DCT_FLIPADST = 5, FLIPADST_FLIPADST = 6,
              ADST_FLIPADST = 7, FLIPADST_ADST = 8, IDTX = 9, V_DCT = 10,
              H_DCT = 11, V_ADST = 12, H_ADST = 13, V_FLIPADST = 14,
              H_FLIPADST = 15;
constexpr int MODE_TO_TXFM[14] = {DCT_DCT, ADST_DCT, DCT_ADST, DCT_DCT,
                                  ADST_ADST, ADST_DCT, DCT_ADST, DCT_ADST,
                                  ADST_DCT, ADST_ADST, ADST_DCT, DCT_ADST,
                                  ADST_ADST, DCT_DCT};
constexpr int TX_TYPE_INV_SET1[7] = {IDTX, DCT_DCT, V_DCT, H_DCT, ADST_ADST,
                                     ADST_DCT, DCT_ADST};
constexpr int TX_TYPE_INV_SET2[5] = {IDTX, DCT_DCT, ADST_ADST, ADST_DCT,
                                     DCT_ADST};
constexpr int TX_CLASS_2D = 0, TX_CLASS_VERT = 1, TX_CLASS_HORIZ = 2;

constexpr int PARTITION_NONE = 0, PARTITION_HORZ = 1, PARTITION_VERT = 2,
              PARTITION_SPLIT = 3, PARTITION_HORZ_A = 4, PARTITION_HORZ_B = 5,
              PARTITION_VERT_A = 6, PARTITION_VERT_B = 7,
              PARTITION_HORZ_4 = 8, PARTITION_VERT_4 = 9;

int block_half_h(int b) {  // PARTITION_HORZ subsize
    for (int c = 0; c < 22; ++c)
        if (NUM4_W[c] == NUM4_W[b] && NUM4_H[c] == NUM4_H[b] / 2) return c;
    return -1;
}
int block_half_v(int b) {
    for (int c = 0; c < 22; ++c)
        if (NUM4_W[c] == NUM4_W[b] / 2 && NUM4_H[c] == NUM4_H[b]) return c;
    return -1;
}
int block_quarter(int b) {
    for (int c = 0; c < 22; ++c)
        if (NUM4_W[c] == NUM4_W[b] / 2 && NUM4_H[c] == NUM4_H[b] / 2) return c;
    return -1;
}
// Partition_Subsize[10][22] (03.symbols.md)
int partition_subsize(int part, int b) {
    switch (part) {
        case PARTITION_NONE: return b;
        case PARTITION_HORZ: return block_half_h(b);
        case PARTITION_VERT: return block_half_v(b);
        case PARTITION_SPLIT: return block_quarter(b);
        case PARTITION_HORZ_A: return block_quarter(b);
        case PARTITION_HORZ_B: return block_half_h(b);
        case PARTITION_VERT_A: return block_quarter(b);
        case PARTITION_VERT_B: return block_half_v(b);
        case PARTITION_HORZ_4: {
            int h = block_half_h(b);
            return h < 0 ? -1 : block_half_h(h);
        }
        case PARTITION_VERT_4: {
            int v = block_half_v(b);
            return v < 0 ? -1 : block_half_v(v);
        }
    }
    return -1;
}

// Cos128_Lookup (08 7.13.2.1)
constexpr int COS128[65] = {
    4096, 4095, 4091, 4085, 4076, 4065, 4052, 4036,
    4017, 3996, 3973, 3948, 3920, 3889, 3857, 3822,
    3784, 3745, 3703, 3659, 3612, 3564, 3513, 3461,
    3406, 3349, 3290, 3229, 3166, 3102, 3035, 2967,
    2896, 2824, 2751, 2675, 2598, 2520, 2440, 2359,
    2276, 2191, 2106, 2019, 1931, 1842, 1751, 1660,
    1567, 1474, 1380, 1285, 1189, 1092, 995, 897,
    799, 700, 601, 501, 401, 301, 201, 101, 0};

// ---- raw-bit reader (headers) ------------------------------------------

struct Bits {
    const uint8_t* data = nullptr;
    size_t size = 0;
    size_t pos = 0;
    bool ok = true;

    uint32_t f(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i) v = (v << 1) | bit();
        return v;
    }
    uint32_t bit() {
        if ((pos >> 3) >= size) { ok = false; return 0; }
        uint32_t b = (data[pos >> 3] >> (7 - (pos & 7))) & 1;
        pos += 1;
        return b;
    }
    int32_t su(int n) {
        uint32_t v = f(n);
        uint32_t sign = 1u << (n - 1);
        return (v & sign) ? (int32_t)(v - (1u << n)) : (int32_t)v;
    }
};

// ---- sequence / frame state ---------------------------------------------

struct Seq {
    int profile = 0, level = 0;
    int fw_bits = 0, fh_bits = 0;
    int w = 0, h = 0;
    bool use_128 = false;
    bool enable_filter_intra = false, enable_intra_edge = false;
    int seq_force_screen = 2;  // SELECT (reduced)
    bool enable_superres = false, enable_cdef = false, enable_restoration = false;
    int bit_depth = 8;
    bool mono = false;
    int color_range = 0, sub_x = 1, sub_y = 1, sep_uv_delta = 0;
    bool film_grain = false;
};

struct FH {
    bool disable_cdf_update = false;
    bool allow_screen_content = false, force_integer_mv = false;
    int w = 0, h = 0;
    bool allow_intrabc = false;
    int tile_cols_log2 = 0, tile_rows_log2 = 0;
    int tile_cols = 1, tile_rows = 1;
    int base_q_idx = 0;
    int delta_q_y_dc = 0, delta_q_u_dc = 0, delta_q_u_ac = 0,
        delta_q_v_dc = 0, delta_q_v_ac = 0;
    bool lossless = false, coded_lossless = false;
    // 0 = ONLY_4X4 (lossless), 1 = TX_MODE_LARGEST, 2 = TX_MODE_SELECT
    int tx_mode = 0;
    bool reduced_tx_set = false;
};

// read_delta_q: consumes delta_coded, then su(7) when coded.
int32_t read_delta_q(Bits& b) {
    if (b.f(1) == 0) return 0;
    return b.su(7);
}

bool parse_seq(Bits& b, Seq& s, std::string& error) {
    s.profile = (int)b.f(3);
    bool still = b.f(1) != 0;
    bool reduced = b.f(1) != 0;
    if (!still || !reduced) {
        error = "sequence header is not a reduced still picture";
        return false;
    }
    s.level = (int)b.f(5);
    s.fw_bits = (int)b.f(4) + 1;
    s.fh_bits = (int)b.f(4) + 1;
    s.w = (int)b.f(s.fw_bits) + 1;
    s.h = (int)b.f(s.fh_bits) + 1;
    s.use_128 = b.f(1) != 0;
    s.enable_filter_intra = b.f(1) != 0;
    s.enable_intra_edge = b.f(1) != 0;
    s.enable_superres = b.f(1) != 0;
    s.enable_cdef = b.f(1) != 0;
    s.enable_restoration = b.f(1) != 0;
    bool high_bitdepth = b.f(1) != 0;
    if (s.profile == 2 && high_bitdepth) {
        error = "profile 2 with high_bitdepth";
        return false;
    }
    s.bit_depth = high_bitdepth ? 10 : 8;
    s.mono = s.profile != 1 ? b.f(1) != 0 : false;
    bool color_desc = b.f(1) != 0;
    int primaries = 2, transfer = 2, matrix = 2;
    if (color_desc) {
        primaries = (int)b.f(8);
        transfer = (int)b.f(8);
        matrix = (int)b.f(8);
    }
    s.sub_x = s.sub_y = 1;
    if (s.mono) {
        s.color_range = (int)b.f(1);
        s.sep_uv_delta = 0;
    } else if (primaries == 1 && transfer == 13 && matrix == 0) {
        s.color_range = 1;
        s.sub_x = s.sub_y = 0;
        s.sep_uv_delta = (int)b.f(1);
    } else {
        s.color_range = (int)b.f(1);
        if (s.profile == 0) {
            s.sub_x = s.sub_y = 1;
        } else if (s.profile == 1) {
            s.sub_x = s.sub_y = 0;
        }
        if (s.sub_x && s.sub_y) b.f(2);  // chroma_sample_position
        s.sep_uv_delta = (int)b.f(1);
    }
    s.film_grain = b.f(1) != 0;  // film_grain_params_present
    // trailing bits of the sequence header OBU
    if (b.bit() != 1) {
        error = "sequence header trailing bit";
        return false;
    }
    while (b.pos & 7) {
        if (b.bit() != 0) {
            error = "sequence header padding";
            return false;
        }
    }
    return b.ok;
}

int tile_log2(int blk, int target) {
    int k = 0;
    while ((blk << k) < target) k += 1;
    return k;
}

bool parse_frame_header(Bits& b, const Seq& s, FH& h, std::string& error) {
    h.disable_cdf_update = b.f(1) != 0;
    h.allow_screen_content = b.f(1) != 0;  // seq_force_screen == SELECT
    if (h.allow_screen_content) h.force_integer_mv = b.f(1) != 0;
    h.w = s.w;
    h.h = s.h;
    if (b.f(1)) {  // render_and_frame_size_different
        b.f(16);
        b.f(16);
    }
    h.allow_intrabc = h.allow_screen_content ? b.f(1) != 0 : false;
    // tile_info
    int mi_cols = 2 * ((h.w + 7) >> 3);
    int mi_rows = 2 * ((h.h + 7) >> 3);
    int sb_cols = (mi_cols + (s.use_128 ? 31 : 15)) >> (s.use_128 ? 5 : 4);
    int sb_rows = (mi_rows + (s.use_128 ? 31 : 15)) >> (s.use_128 ? 5 : 4);
    int sb_shift = s.use_128 ? 5 : 4;
    int sb_size = sb_shift + 2;
    int min_log2_cols = tile_log2(4096 >> sb_size, sb_cols);
    int max_log2_cols = tile_log2(1, std::min(sb_cols, 64));
    int max_log2_rows = tile_log2(1, std::min(sb_rows, 64));
    int min_log2_tiles = std::max(
        min_log2_cols,
        tile_log2((4096 * 2304) >> (2 * sb_size), sb_rows * sb_cols));
    bool uniform = b.f(1) != 0;
    if (!uniform) {
        error = "non-uniform tile layout is out of scope";
        return false;
    }
    h.tile_cols_log2 = min_log2_cols;
    while (h.tile_cols_log2 < max_log2_cols) {
        if (b.f(1)) h.tile_cols_log2 += 1;
        else break;
    }
    h.tile_rows_log2 = std::max(min_log2_tiles - h.tile_cols_log2, 0);
    while (h.tile_rows_log2 < max_log2_rows) {
        if (b.f(1)) h.tile_rows_log2 += 1;
        else break;
    }
    h.tile_cols = sb_cols > 1 ? 1 << h.tile_cols_log2 : 1;
    h.tile_rows = sb_rows > 1 ? 1 << h.tile_rows_log2 : 1;
    // quantization_params
    h.base_q_idx = (int)b.f(8);
    h.delta_q_y_dc = read_delta_q(b);
    if (!s.mono) {
        int diff_uv_delta = s.sep_uv_delta ? (int)b.f(1) : 0;
        h.delta_q_u_dc = read_delta_q(b);
        h.delta_q_u_ac = read_delta_q(b);
        if (diff_uv_delta) {
            h.delta_q_v_dc = read_delta_q(b);
            h.delta_q_v_ac = read_delta_q(b);
        } else {
            h.delta_q_v_dc = h.delta_q_u_dc;
            h.delta_q_v_ac = h.delta_q_u_ac;
        }
    }
    bool using_qmatrix = b.f(1) != 0;
    if (using_qmatrix) {
        b.f(4);
        b.f(4);
        if (s.sep_uv_delta) b.f(4);
    }
    if (b.f(1)) {  // segmentation_enabled
        error = "segmentation is out of scope";
        return false;
    }
    int deltas_zero = (h.delta_q_y_dc == 0 && h.delta_q_u_dc == 0 &&
                       h.delta_q_u_ac == 0 && h.delta_q_v_dc == 0 &&
                       h.delta_q_v_ac == 0);
    h.lossless = (h.base_q_idx == 0) && deltas_zero;
    h.coded_lossless = h.lossless;  // segmentation disabled
    bool all_lossless = h.coded_lossless && !s.enable_superres;
    int delta_q_present = h.base_q_idx > 0 ? (int)b.f(1) : 0;
    if (delta_q_present) b.f(2);  // delta_q_res
    if (delta_q_present && !h.allow_intrabc) {
        if (b.f(1)) {  // delta_lf_present
            b.f(2);  // delta_lf_res
            b.f(1);  // delta_lf_multi
        }
    }
    // loop_filter_params
    if (!(h.coded_lossless || h.allow_intrabc)) {
        int l0 = (int)b.f(6);
        int l1 = (int)b.f(6);
        if ((l0 || l1) && !s.mono) {
            b.f(6);
            b.f(6);
        }
        b.f(3);  // sharpness
        if (b.f(1)) {               // loop_filter_delta_enabled
            if (b.f(1)) {           // loop_filter_delta_update
                error = "loop_filter_delta_update is out of scope";
                return false;
            }
        }
    }
    // cdef_params
    if (!(h.coded_lossless || h.allow_intrabc || !s.enable_cdef)) {
        b.f(2);  // cdef_damping_minus_3
        int cdef_bits = (int)b.f(2);
        for (int i = 0; i < (1 << cdef_bits); ++i) {
            b.f(4);
            b.f(2);
            if (!s.mono) {
                b.f(4);
                b.f(2);
            }
        }
    }
    // lr_params
    if (!(all_lossless || h.allow_intrabc || !s.enable_restoration)) {
        int uses_lr = 0;
        for (int plane = 0; plane < 1 + 2 * (!s.mono); ++plane) {
            if (b.f(2)) uses_lr = 1;
        }
        if (uses_lr) {
            error = "loop restoration units are out of scope";
            return false;
        }
    }
    // read_tx_mode
    if (h.coded_lossless) {
        h.tx_mode = 0;
    } else {
        h.tx_mode = b.f(1) ? 2 : 1;
    }
    h.reduced_tx_set = b.f(1) != 0;
    if (s.film_grain) {
        error = "film grain is out of scope";
        return false;
    }
    while (b.pos & 7) {
        if (b.bit() != 0) {
            error = "frame header byte alignment";
            return false;
        }
    }
    return b.ok;
}

// ---- transforms (08 7.13.2) --------------------------------------------

int cos128(int angle) {
    int a = angle & 255;
    if (a <= 64) return COS128[a];
    if (a <= 128) return -COS128[128 - a];
    if (a <= 192) return -COS128[a - 128];
    return COS128[256 - a];
}
int sin128(int angle) { return cos128(angle - 64); }

int brev(int num_bits, int x) {
    int t = 0;
    for (int i = 0; i < num_bits; ++i) t += ((x >> i) & 1) << (num_bits - 1 - i);
    return t;
}

int64_t round2s(int64_t v, int n) {
    if (n <= 0) return v;
    return (v + (int64_t(1) << (n - 1))) >> n;
}

// Spec Round2Signed (04 conventions): sign-magnitude rounding,
// unlike round2s whose floor form differs for negative v.
int64_t round2s_signed(int64_t v, int n) {
    return v >= 0 ? round2s(v, n) : -round2s(-v, n);
}

void butterfly(int64_t* T, int a, int b, int angle, int flip, int r) {
    (void)r;
    int64_t x = T[a] * cos128(angle) - T[b] * sin128(angle);
    int64_t y = T[a] * sin128(angle) + T[b] * cos128(angle);
    int64_t va = round2s(x, 12), vb = round2s(y, 12);
    if (flip) {
        T[a] = vb;
        T[b] = va;
    } else {
        T[a] = va;
        T[b] = vb;
    }
}

void hadamard(int64_t* T, int a, int b, int flip, int r) {
    if (flip) std::swap(a, b);
    int64_t x = T[a], y = T[b];
    int64_t lo = -(int64_t(1) << (r - 1)), hi = (int64_t(1) << (r - 1)) - 1;
    T[a] = std::max(lo, std::min(hi, x + y));
    T[b] = std::max(lo, std::min(hi, x - y));
}

// Inverse DCT process (08 7.13.2.3), in place on T[0 .. (1<<n)-1].
void inv_dct1d(int64_t* T, int n, int r) {
    int N = 1 << n;
    int64_t copyT[64];
    for (int i = 0; i < N; ++i) copyT[i] = T[i];
    for (int i = 0; i < N; ++i) T[i] = copyT[brev(n, i)];
    auto Bs = [T, r](int a, int b, int angle, int flip) {
        butterfly(T, a, b, angle, flip, r);
    };
    auto Hs = [T, r](int a, int b, int flip) {
        hadamard(T, a, b, flip, r);
    };
    if (n == 6)
        for (int i = 0; i < 16; ++i) Bs(32 + i, 63 - i, 63 - 4 * brev(4, i), 0);
    if (n >= 5)
        for (int i = 0; i < 8; ++i)
            Bs(16 + i, 31 - i, 6 + (brev(3, 7 - i) << 3), 0);
    if (n == 6)
        for (int i = 0; i < 16; ++i) Hs(32 + i * 2, 33 + i * 2, i & 1);
    if (n >= 4)
        for (int i = 0; i < 4; ++i)
            Bs(8 + i, 15 - i, 12 + (brev(2, 3 - i) << 4), 0);
    if (n >= 5)
        for (int i = 0; i < 8; ++i) Hs(16 + 2 * i, 17 + 2 * i, i & 1);
    if (n == 6)
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 2; ++j)
                Bs(62 - i * 4 - j, 33 + i * 4 + j,
                   60 - 16 * brev(2, i) + 64 * j, 1);
    if (n >= 3)
        for (int i = 0; i < 2; ++i) Bs(4 + i, 7 - i, 56 - 32 * i, 0);
    if (n >= 4)
        for (int i = 0; i < 4; ++i) Hs(8 + 2 * i, 9 + 2 * i, i & 1);
    if (n >= 5)
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j)
                Bs(30 - 4 * i - j, 17 + 4 * i + j,
                   24 + (j << 6) + ((1 - i) << 5), 1);
    if (n == 6)
        for (int i = 0; i < 8; ++i)
            for (int j = 0; j < 2; ++j)
                Hs(32 + i * 4 + j, 35 + i * 4 - j, i & 1);
    for (int i = 0; i < 2; ++i) Bs(2 * i, 2 * i + 1, 32 + 16 * i, 1 - i);
    if (n >= 3)
        for (int i = 0; i < 2; ++i) Hs(4 + 2 * i, 5 + 2 * i, i);
    if (n >= 4)
        for (int i = 0; i < 2; ++i) Bs(14 - i, 9 + i, 48 + 64 * i, 1);
    if (n >= 5)
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 2; ++j)
                Hs(16 + 4 * i + j, 19 + 4 * i - j, i & 1);
    if (n == 6)
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 4; ++j)
                Bs(61 - i * 8 - j, 34 + i * 8 + j,
                   56 - i * 32 + (j >> 1) * 64, 1);
    for (int i = 0; i < 2; ++i) Hs(i, 3 - i, 0);
    if (n >= 3) Bs(6, 5, 32, 1);
    if (n >= 4)
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j) Hs(8 + 4 * i + j, 11 + 4 * i - j, i);
    if (n >= 5)
        for (int i = 0; i < 4; ++i) Bs(29 - i, 18 + i, 48 + (i >> 1) * 64, 1);
    if (n == 6)
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) Hs(32 + 8 * i + j, 39 + 8 * i - j, i & 1);
    if (n >= 3)
        for (int i = 0; i < 4; ++i) Hs(i, 7 - i, 0);
    if (n >= 4)
        for (int i = 0; i < 2; ++i) Bs(13 - i, 10 + i, 32, 1);
    if (n >= 5)
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 4; ++j) Hs(16 + i * 8 + j, 23 + i * 8 - j, i);
    if (n == 6)
        for (int i = 0; i < 8; ++i) Bs(59 - i, 36 + i, i < 4 ? 48 : 112, 1);
    if (n >= 4)
        for (int i = 0; i < 8; ++i) Hs(i, 15 - i, 0);
    if (n >= 5)
        for (int i = 0; i < 4; ++i) Bs(27 - i, 20 + i, 32, 1);
    if (n == 6)
        for (int i = 0; i < 8; ++i) {
            Hs(32 + i, 47 - i, 0);
            Hs(48 + i, 63 - i, 1);
        }
    if (n >= 5)
        for (int i = 0; i < 16; ++i) Hs(i, 31 - i, 0);
    if (n == 6)
        for (int i = 0; i < 8; ++i) Bs(55 - i, 40 + i, 32, 1);
    if (n == 6)
        for (int i = 0; i < 32; ++i) Hs(i, 63 - i, 0);
}

constexpr int SINPI[4] = {1321, 2482, 3344, 3803};

void inv_adst4(int64_t* T, int r) {
    (void)r;
    int64_t s[7];
    s[0] = SINPI[0] * T[0];
    s[1] = SINPI[1] * T[0];
    s[2] = SINPI[2] * T[1];
    s[3] = SINPI[3] * T[2];
    s[4] = SINPI[0] * T[2];
    s[5] = SINPI[1] * T[3];
    s[6] = SINPI[3] * T[3];
    int64_t a7 = T[0] - T[2];
    int64_t b7 = a7 + T[3];
    s[0] = s[0] + s[3];
    s[1] = s[1] - s[4];
    s[3] = s[2];
    s[2] = SINPI[2] * b7;
    s[0] = s[0] + s[5];
    s[1] = s[1] - s[6];
    int64_t x0 = s[0] + s[3];
    int64_t x1 = s[1] + s[3];
    int64_t x2 = s[2];
    int64_t x3 = s[0] + s[1] - s[3];
    T[0] = round2s(x0, 12);
    T[1] = round2s(x1, 12);
    T[2] = round2s(x2, 12);
    T[3] = round2s(x3, 12);
}

void adst_in_perm(int64_t* T, int n) {
    int n0 = 1 << n;
    int64_t copyT[16];
    for (int i = 0; i < n0; ++i) copyT[i] = T[i];
    for (int i = 0; i < n0; ++i) {
        int idx = (i & 1) ? (i - 1) : (n0 - i - 1);
        T[i] = copyT[idx];
    }
}

void adst_out_perm(int64_t* T, int n) {
    int n0 = 1 << n;
    int64_t copyT[16];
    for (int i = 0; i < n0; ++i) copyT[i] = T[i];
    for (int i = 0; i < n0; ++i) {
        int a = (i >> 3) & 1;
        int b = ((i >> 2) & 1) ^ ((i >> 3) & 1);
        int c = ((i >> 1) & 1) ^ ((i >> 2) & 1);
        int d = (i & 1) ^ ((i >> 1) & 1);
        int idx = ((d << 3) | (c << 2) | (b << 1) | a) >> (4 - n);
        T[i] = (i & 1) ? -copyT[idx] : copyT[idx];
    }
}

void inv_adst(int64_t* T, int n, int r) {
    if (n == 2) {
        inv_adst4(T, r);
        return;
    }
    auto Bs = [T, r](int a, int b, int angle) {
        butterfly(T, a, b, angle, 1, r);
    };
    auto Hs = [T, r](int a, int b) { hadamard(T, a, b, 0, r); };
    if (n == 3) {
        adst_in_perm(T, 3);
        for (int i = 0; i < 4; ++i) Bs(2 * i, 2 * i + 1, 60 - 16 * i);
        for (int i = 0; i < 4; ++i) Hs(i, 4 + i);
        for (int i = 0; i < 2; ++i) Bs(4 + 3 * i, 5 + i, 48 - 32 * i);
        for (int j = 0; j < 2; ++j)
            for (int i = 0; i < 2; ++i) Hs(4 * j + i, 2 + 4 * j + i);
        for (int i = 0; i < 2; ++i) Bs(2 + 4 * i, 3 + 4 * i, 32);
        adst_out_perm(T, 3);
    } else {
        adst_in_perm(T, 4);
        for (int i = 0; i < 8; ++i) Bs(2 * i, 2 * i + 1, 62 - 8 * i);
        for (int i = 0; i < 8; ++i) Hs(i, 8 + i);
        for (int i = 0; i < 2; ++i) {
            Bs(8 + 2 * i, 9 + 2 * i, 56 - 32 * i);
            Bs(13 + 2 * i, 12 + 2 * i, 8 + 32 * i);
        }
        for (int j = 0; j < 2; ++j)
            for (int i = 0; i < 4; ++i) Hs(8 * j + i, 4 + 8 * j + i);
        for (int j = 0; j < 2; ++j)
            for (int i = 0; i < 2; ++i)
                Bs(4 + 8 * j + 3 * i, 5 + 8 * j + i, 48 - 32 * i);
        for (int j = 0; j < 4; ++j)
            for (int i = 0; i < 2; ++i) Hs(4 * j + i, 2 + 4 * j + i);
        for (int i = 0; i < 4; ++i) Bs(2 + 4 * i, 3 + 4 * i, 32);
        adst_out_perm(T, 4);
    }
}

void inv_identity(int64_t* T, int n) {
    if (n == 2) {
        for (int i = 0; i < 4; ++i) T[i] = round2s(T[i] * 5793, 12);
    } else if (n == 3) {
        for (int i = 0; i < 8; ++i) T[i] = T[i] * 2;
    } else if (n == 4) {
        for (int i = 0; i < 16; ++i) T[i] = round2s(T[i] * 11586, 12);
    } else if (n == 5) {
        for (int i = 0; i < 32; ++i) T[i] = T[i] * 4;
    }
}

void inv_wht1d_spec(int64_t* T, int shift, int r) {
    int64_t a = T[0] >> shift, c = T[1] >> shift, d = T[2] >> shift,
            b = T[3] >> shift;
    a += c;
    d -= b;
    int64_t e = (a - d) >> 1;
    b = e - b;
    c = e - c;
    a -= b;
    d += c;
    int64_t lo = -(int64_t(1) << (r - 1)), hi = (int64_t(1) << (r - 1)) - 1;
    T[0] = std::max(lo, std::min(hi, a));
    T[1] = std::max(lo, std::min(hi, b));
    T[2] = std::max(lo, std::min(hi, c));
    T[3] = std::max(lo, std::min(hi, d));
}

// ---- q/scan/ctx helpers -------------------------------------------------

int get_qctx(int base_q_idx) {
    if (base_q_idx <= 20) return 0;
    if (base_q_idx <= 60) return 1;
    if (base_q_idx <= 120) return 2;
    return 3;
}

constexpr int SCAN4X4[16] = {0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15};

const Table* get_default_scan(int txSz) {
    switch (txSz) {
        case TX_4X4: return nullptr;  // SCAN4X4
        case TX_8X8: return &av1spec::t_scan_8x8;
        case TX_16X16: return &av1spec::t_scan_16x16;
        case TX_32X32: return &av1spec::t_scan_32x32;
        case TX_64X64: return &av1spec::t_scan_32x32;
        case TX_4X8: return &av1spec::t_scan_4x8;
        case TX_8X4: return &av1spec::t_scan_8x4;
        case TX_8X16: return &av1spec::t_scan_8x16;
        case TX_16X8: return &av1spec::t_scan_16x8;
        case TX_16X32: return &av1spec::t_scan_16x32;
        case TX_32X16: return &av1spec::t_scan_32x16;
        case TX_32X64: return &av1spec::t_scan_32x32;
        case TX_64X32: return &av1spec::t_scan_32x32;
        case TX_4X16: return &av1spec::t_scan_4x16;
        case TX_16X4: return &av1spec::t_scan_16x4;
        case TX_8X32: return &av1spec::t_scan_8x32;
        case TX_32X8: return &av1spec::t_scan_32x8;
        case TX_16X64: return &av1spec::t_scan_16x32;
        case TX_64X16: return &av1spec::t_scan_32x16;
    }
    return nullptr;
}

int scan_at(int txSz, int idx) {
    const Table* tab = get_default_scan(txSz);
    if (!tab) return SCAN4X4[idx];
    return tab->data[idx];
}

int get_tx_class(int txType) {
    if (txType == V_DCT || txType == V_ADST || txType == V_FLIPADST)
        return TX_CLASS_VERT;
    if (txType == H_DCT || txType == H_ADST || txType == H_FLIPADST)
        return TX_CLASS_HORIZ;
    return TX_CLASS_2D;
}


// 1D transforms have no default-scan table (spec 5.11.38): a vertical
// transform's coefficients are read across each row in turn (raster
// order), a horizontal one's down each column in turn. (dav1d's
// transposed internal coordinates for the H class confirm this:
// its cf[raster] placement is column-major for TX_CLASS_H.)
int scan_at_tx(int txSz, int txType, int idx) {
    int txClass = get_tx_class(txType);
    int w = TX_W[txSz], hgt = TX_H[txSz];
    if (txClass == TX_CLASS_VERT) return idx;
    if (txClass == TX_CLASS_HORIZ) return (idx / hgt) + (idx % hgt) * w;
    return scan_at(txSz, idx);
}

int get_coeff_base_ctx(int txSz, int plane, int blockX, int blockY, int pos,
                       int c, int isEob, const int32_t* Quant, int txType) {
    static const int kAdjTxSize[19] = {0, 1, 2, 3, 3, 5, 6, 7, 8, 9, 10,
                                       3, 3, 13, 14, 15, 16, 9, 10};
    (void)blockX;
    (void)blockY;
    int adj = kAdjTxSize[txSz];
    int bwl = TX_WL[adj];
    int width = 1 << bwl;
    int height = TX_H[adj];
    if (isEob) {
        if (c == 0) return 42 - 4;
        if (c <= (height << bwl) / 8) return 42 - 3;
        if (c <= (height << bwl) / 4) return 42 - 2;
        return 42 - 1;
    }
    int txClass = get_tx_class(txType);
    int row = pos >> bwl;
    int col = pos - (row << bwl);
    int mag = 0;
    const uint16_t* sigOff = av1spec::t_sig_ref_off.data;
    for (int idx = 0; idx < 5; ++idx) {
        // SigRefOff pairs are (dx, dy): column then row offsets.
        int cc = col + (int)sigOff[txClass * 5 * 2 + idx * 2 + 0];
        int rr = row + (int)sigOff[txClass * 5 * 2 + idx * 2 + 1];
        if (rr >= 0 && rr < height && cc >= 0 && cc < width) {
            mag += std::min(std::abs(Quant[(rr << bwl) + cc]), 3);
        }
    }
    int ctx = std::min((mag + 1) >> 1, 4);
    if (txClass == TX_CLASS_2D) {
        if (row == 0 && col == 0) return 0;
        return ctx + (int)(int16_t)av1spec::t_base_off_2d.data[txSz * 25 +
                                                  std::min(row, 4) * 5 +
                                                  std::min(col, 4)];
    }
    int idx = txClass == TX_CLASS_VERT ? row : col;
    return ctx + (idx == 0 ? 26 : idx == 1 ? 31 : 36);
}

int get_br_ctx(int txSz, int plane, int x4, int y4, int pos,
               const int32_t* Quant, int txType) {
    static const int kAdjTxSize[19] = {0, 1, 2, 3, 3, 5, 6, 7, 8, 9, 10,
                                       3, 3, 13, 14, 15, 16, 9, 10};
    (void)plane;
    (void)x4;
    (void)y4;
    int adj = kAdjTxSize[txSz];
    int bwl = TX_WL[adj];
    int txw = TX_W[adj];
    int txh = TX_H[adj];
    int row = pos >> bwl;
    int col = pos - (row << bwl);
    int mag = 0;
    int txClass = get_tx_class(txType);
    // (drow, dcol) neighbour offsets per class (spec MagRefOff)
    static const int kMagRefOff[3][3][2] = {
        {{0, 1}, {1, 0}, {1, 1}}, {{1, 0}, {0, 1}, {2, 0}},
        {{0, 1}, {1, 0}, {0, 2}}};
    for (int idx = 0; idx < 3; ++idx) {
        int rr = row + kMagRefOff[txClass][idx][0];
        int cc = col + kMagRefOff[txClass][idx][1];
        if (rr >= 0 && rr < txh && cc >= 0 && cc < (1 << bwl)) {
            mag += std::min(std::abs(Quant[rr * txw + cc]), 12 + 2 + 1);
        }
    }
    mag = std::min((mag + 1) >> 1, 6);
    if (pos == 0) return mag;
    if (txClass == TX_CLASS_2D) {
        return mag + ((row < 2 && col < 2) ? 7 : 14);
    }
    if (txClass == TX_CLASS_HORIZ) return mag + (col == 0 ? 7 : 14);
    return mag + (row == 0 ? 7 : 14);
}

int get_plane_residual_size(int subsize, int plane, int sub_x, int sub_y) {
    int subx = plane > 0 ? sub_x : 0;
    int suby = plane > 0 ? sub_y : 0;
    int w = std::max(1, NUM4_W[subsize] >> subx);
    int h = std::max(1, NUM4_H[subsize] >> suby);
    for (int cand = 0; cand < 22; ++cand) {
        if (NUM4_W[cand] == w && NUM4_H[cand] == h) return cand;
    }
    return -1;
}

int get_tx_size_uv(int plane, int txSz, int subSize, int sub_x, int sub_y) {
    if (plane == 0) return txSz;
    int uvTx = MAX_TX_SIZE_RECT[get_plane_residual_size(subSize, plane, sub_x, sub_y)];
    if (TX_W[uvTx] == 64 || TX_H[uvTx] == 64) {
        if (TX_W[uvTx] == 16) return TX_16X32;
        if (TX_H[uvTx] == 16) return TX_32X16;
        return TX_32X32;
    }
    return uvTx;
}

int get_tx_set(int txSz, bool reduced) {
    int sq = TX_SQR[txSz];
    int squ = TX_SQR_UP[txSz];
    if (squ > TX_32X32) return 0;
    if (squ == TX_32X32) return 0;
    if (reduced) return 2;
    if (sq == TX_16X16) return 2;
    return 1;
}

int compute_tx_type(int plane, int txSz, const int* tx_types_row, int uv_mode) {
    int squ = TX_SQR_UP[txSz];
    if (squ > TX_32X32) return DCT_DCT;
    if (plane == 0) return *tx_types_row;
    return MODE_TO_TXFM[uv_mode];
}

int row_tx_type(int txType) {
    if (txType == DCT_DCT || txType == ADST_DCT || txType == FLIPADST_DCT ||
        txType == H_DCT) return 0;
    if (txType == DCT_ADST || txType == ADST_ADST || txType == DCT_FLIPADST ||
        txType == FLIPADST_FLIPADST || txType == ADST_FLIPADST ||
        txType == FLIPADST_ADST || txType == H_ADST || txType == H_FLIPADST)
        return 1;
    return 2;
}
int col_tx_type(int txType) {
    if (txType == DCT_DCT || txType == DCT_ADST || txType == DCT_FLIPADST ||
        txType == V_DCT) return 0;
    if (txType == ADST_DCT || txType == ADST_ADST || txType == FLIPADST_DCT ||
        txType == FLIPADST_FLIPADST || txType == FLIPADST_ADST ||
        txType == ADST_FLIPADST || txType == V_ADST || txType == V_FLIPADST)
        return 1;
    return 2;
}

// 08 7.13.3 inverse transform / reconstruction (spec "reconstruct").
void reconstruct(const int32_t* Quant, int txSz, int txType, int bd,
                 bool lossless, int q2dc, int q2ac,
                 int64_t out[64][64]) {
    int w = TX_W[txSz], h = TX_H[txSz];
    int dqDenom = (txSz == TX_32X32 || txSz == TX_16X32 || txSz == TX_32X16 ||
                   txSz == TX_16X64 || txSz == TX_64X16)
                      ? 2
                      : ((txSz == TX_64X64 || txSz == TX_32X64 ||
                          txSz == TX_64X32)
                             ? 4
                             : 1);
    int64_t deq[64][64];
    for (int i = 0; i < h; ++i) {
        for (int j = 0; j < w; ++j) {
            deq[i][j] = 0;
            int qv = Quant[i * w + j];
            if (qv == 0) continue;
            int q2 = (i == 0 && j == 0) ? q2dc : q2ac;
            int64_t dq = int64_t(qv) * q2;
            int64_t sign = dq < 0 ? -1 : 1;
            int64_t dq2 = sign * ((dq < 0 ? -dq : dq) & 0xFFFFFF) / dqDenom;
            deq[i][j] = std::max(-(int64_t(1) << (7 + bd)),
                                 std::min((int64_t(1) << (7 + bd)) - 1, dq2));
        }
    }
    int rowShift = lossless ? 0 : TRANSFORM_ROW_SHIFT[txSz];
    int colShift = lossless ? 0 : 4;
    int rowClampRange = bd + 8;
    int colClampRange = std::max(bd + 6, 16);
    int64_t M[64][64];
    for (int i = 0; i < h; ++i)
        for (int j = 0; j < w; ++j) M[i][j] = deq[i][j];
    // Both passes always run (spec 7.11.3): a 1D transform type makes
    // one pass the identity via RowTxType/ColTxType below, but its
    // rounding (rowShift/colShift) and clamp still apply, and the
    // rectangular pre-scale sits in the row pass only.
    bool tw2 = std::abs(TX_WL[txSz] - TX_HL[txSz]) == 1;

    for (int i = 0; i < h; ++i) {
        int64_t T[64];
        for (int j = 0; j < w; ++j) T[j] = (i < 32 && j < 32) ? M[i][j] : 0;
        if (tw2)
            for (int j = 0; j < w; ++j) T[j] = round2s(T[j] * 2896, 12);
        if (lossless) {
            inv_wht1d_spec(T, 2, colClampRange);
        } else {
            int rt = row_tx_type(txType);
            if (rt == 0) {
                inv_dct1d(T, TX_WL[txSz], rowClampRange);
            } else if (rt == 1) {
                inv_adst(T, TX_WL[txSz], rowClampRange);
                if (txType == DCT_FLIPADST || txType == FLIPADST_FLIPADST ||
                    txType == ADST_FLIPADST || txType == H_FLIPADST) {
                    std::reverse(T, T + w);
                }
            } else {
                inv_identity(T, TX_WL[txSz]);
            }
        }
        int64_t lo = -(int64_t(1) << (colClampRange - 1));
        int64_t hi = (int64_t(1) << (colClampRange - 1)) - 1;
        for (int j = 0; j < w; ++j)
            M[i][j] = std::max(lo, std::min(hi, round2s(T[j], rowShift)));
    }
    for (int j = 0; j < w; ++j) {
        int64_t T[64];
        for (int i = 0; i < h; ++i) T[i] = M[i][j];
        if (lossless) {
            inv_wht1d_spec(T, 0, colClampRange);
        } else {
            int ct = col_tx_type(txType);
            if (ct == 0) {
                inv_dct1d(T, TX_HL[txSz], colClampRange);
            } else if (ct == 1) {
                inv_adst(T, TX_HL[txSz], colClampRange);
                if (txType == FLIPADST_DCT || txType == FLIPADST_FLIPADST ||
                    txType == FLIPADST_ADST || txType == V_FLIPADST) {
                    std::reverse(T, T + h);
                }
            } else {
                inv_identity(T, TX_HL[txSz]);
            }
        }
        for (int i = 0; i < h; ++i) out[i][j] = round2s(T[i], colShift);
    }
}


// ---- intra prediction (08 7.11.2) --------------------------------------

int clip1(int64_t v, int bd) {
    return (int)std::max<int64_t>(0, std::min<int64_t>((int64_t(1) << bd) - 1, v));
}

struct Edge {
    // 1D edge array allowing small negative indices (08 upsample uses -2).
    static constexpr int kOff = 8;
    std::vector<int> d;
    void init(const int* vals, int n, int extra) {
        d.assign(n + 2 * kOff + extra + 8, 0);
        for (int i = 0; i < n; ++i) d[i + kOff] = vals[i];
    }
    int get(int i) const { return d[i + kOff]; }
    void set(int i, int v) { d[i + kOff] = v; }
};

std::vector<std::vector<int>> pred_dc(bool have_left, bool have_above, int w,
                                      int h, const int* left, const int* above,
                                      int bd) {
    std::vector<std::vector<int>> pred(h, std::vector<int>(w));
    int avg;
    if (have_left && have_above) {
        int64_t ssum = 0;
        for (int k = 0; k < h; ++k) ssum += left[k];
        for (int k = 0; k < w; ++k) ssum += above[k];
        ssum += (w + h) >> 1;
        avg = (int)(ssum / (w + h));
    } else if (have_above) {
        int64_t ssum = 0;
        for (int k = 0; k < w; ++k) ssum += above[k];
        avg = (int)((ssum + ((w + 1) >> 1)) / w);
    } else if (have_left) {
        int64_t ssum = 0;
        for (int k = 0; k < h; ++k) ssum += left[k];
        avg = (int)((ssum + ((h + 1) >> 1)) / h);
    } else {
        avg = 1 << (bd - 1);
    }
    for (int i = 0; i < h; ++i)
        for (int j = 0; j < w; ++j) pred[i][j] = avg;
    return pred;
}

// 08 7.11.2.3 filter intra prediction.
std::vector<std::vector<int>> filter_intra_rect(int fi_mode, const int* left,
                                                const int* above, int corner,
                                                int h, int w, int bd) {
    const uint16_t* taps = av1spec::t_filter_taps.data;  // [5][8][7]
    std::vector<std::vector<int>> pred(h, std::vector<int>(w, 0));
    int w4 = w >> 2;
    int h2 = h >> 1;
    for (int i2 = 0; i2 < h2; ++i2) {
        for (int j4 = 0; j4 < w4; ++j4) {
            int p[7];
            for (int i = 0; i < 7; ++i) {
                if (i < 5) {
                    if (i2 == 0) {
                        int idx = (j4 << 2) + i - 1;
                        p[i] = idx < 0 ? corner : above[idx];
                    } else if (j4 == 0 && i == 0) {
                        p[i] = i2 > 0 ? left[(i2 << 1) - 1] : corner;
                    } else {
                        p[i] = pred[(i2 << 1) - 1][(j4 << 2) + i - 1];
                    }
                } else {
                    if (j4 == 0) {
                        p[i] = left[(i2 << 1) + i - 5];
                    } else {
                        p[i] = pred[(i2 << 1) + i - 5][(j4 << 2) - 1];
                    }
                }
            }
            for (int i1 = 0; i1 < 2; ++i1) {
                for (int j1 = 0; j1 < 4; ++j1) {
                    int64_t pr = 0;
                    for (int i = 0; i < 7; ++i) {
                        pr += int64_t(taps[fi_mode * 8 * 7 + ((i1 << 2) + j1) * 7 + i]) * p[i];
                    }
                    pred[(i2 << 1) + i1][(j4 << 2) + j1] =
                        clip1(round2s(pr, 4), bd);
                }
            }
        }
    }
    return pred;
}

// Sm_Weights (10) for 4/8/16/32/64.
const int* sm_weights(int dim) {
    static const int w4[4] = {255, 149, 85, 64};
    static const int w8[8] = {255, 197, 146, 105, 73, 50, 37, 32};
    static const int w16[16] = {255, 225, 196, 170, 145, 123, 102, 84,
                                68, 54, 43, 33, 26, 20, 17, 16};
    static const int w32[32] = {
        255, 240, 225, 210, 196, 182, 169, 157, 145, 133, 122, 111, 101,
        92, 83, 74, 66, 59, 52, 45, 39, 34, 29, 25, 21, 17, 14, 12, 10,
        9, 8, 8};
    static const int w64[64] = {
        255, 248, 240, 233, 225, 218, 210, 203, 196, 189, 182, 176, 169,
        163, 156, 150, 144, 138, 133, 127, 121, 116, 111, 106, 101, 96,
        91, 86, 82, 77, 73, 69, 65, 61, 57, 54, 50, 47, 44, 41, 38, 35,
        32, 29, 27, 25, 22, 20, 18, 16, 15, 13, 12, 10, 9, 8, 7, 6, 6,
        5, 5, 4, 4, 4};
    switch (dim) {
        case 4: return w4;
        case 8: return w8;
        case 16: return w16;
        case 32: return w32;
        default: return w64;
    }
}

std::vector<std::vector<int>> sm_pred(int mode, const int* left,
                                      const int* above, int corner, int w,
                                      int h) {
    int lgw = 0;
    while ((1 << lgw) < w) ++lgw;
    int lgh = 0;
    while ((1 << lgh) < h) ++lgh;
    int dimx = 1 << std::min(std::max(lgw, 2), 6);
    int dimy = 1 << std::min(std::max(lgh, 2), 6);
    const int* wx = sm_weights(dimx);
    const int* wy = sm_weights(dimy);
    std::vector<std::vector<int>> pred(h, std::vector<int>(w));
    for (int i = 0; i < h; ++i) {
        for (int j = 0; j < w; ++j) {
            if (mode == SMOOTH_PRED) {
                int64_t v = int64_t(wy[i]) * above[j] +
                            int64_t(256 - wy[i]) * left[h - 1] +
                            int64_t(wx[j]) * left[i] +
                            int64_t(256 - wx[j]) * above[w - 1];
                pred[i][j] = (int)round2s(v, 9);
            } else if (mode == SMOOTH_V_PRED) {
                int64_t v = int64_t(wy[i]) * above[j] +
                            int64_t(256 - wy[i]) * left[h - 1];
                pred[i][j] = (int)round2s(v, 8);
            } else {
                int64_t v = int64_t(wx[j]) * left[i] +
                            int64_t(256 - wx[j]) * above[w - 1];
                pred[i][j] = (int)round2s(v, 8);
            }
        }
    }
    return pred;
}

constexpr int INTRA_EDGE_KERNEL[3][5] = {{0, 4, 8, 4, 0},
                                         {0, 5, 6, 5, 0},
                                         {2, 4, 4, 4, 2}};

// 08 7.11.2.12; entries -1..sz-2 in buf.
void edge_filter(Edge& buf, int sz, int strength, bool is_left) {
    (void)is_left;
    if (strength == 0) return;
    int edge[129];
    for (int i = 0; i < sz; ++i) edge[i] = buf.get(i - 1);
    for (int i = 1; i < sz; ++i) {
        int64_t ssum = 0;
        for (int j = 0; j < 5; ++j) {
            int k = std::min(std::max(i - 2 + j, 0), sz - 1);
            ssum += INTRA_EDGE_KERNEL[strength - 1][j] * edge[k];
        }
        buf.set(i - 1, (int)((ssum + 8) >> 4));
    }
}

// 08 7.11.2.11; entries -1..numPx-1 valid in.
void edge_upsample(Edge& buf, int numPx) {
    int dup[132];
    dup[0] = buf.get(-1);
    for (int i = -1; i < numPx; ++i) dup[i + 2] = buf.get(i);
    dup[numPx + 2] = buf.get(numPx - 1);
    buf.set(-2, dup[0]);
    for (int i = 0; i < numPx; ++i) {
        int64_t ssum = -int64_t(dup[i]) + 9 * dup[i + 1] + 9 * dup[i + 2] -
                       dup[i + 3];
        int v = (int)round2s(ssum, 4);
        buf.set(2 * i - 1, std::min(std::max(v, 0), 255));
        buf.set(2 * i, dup[i + 2]);
    }
}

// 08 7.11.2.8
int get_filter_type(int plane, int x4, int y4, int sub_x, int sub_y,
                    const std::vector<std::vector<uint8_t>>& ym,
                    const std::vector<std::vector<uint8_t>>& uvm) {
    auto is_smooth = [&](int rr, int cc) -> int {
        if (rr < 0 || cc < 0 || rr >= (int)ym.size() ||
            cc >= (int)ym[0].size())
            return 0;
        int mode = plane == 0 ? ym[rr][cc] : uvm[rr][cc];
        return (mode == SMOOTH_PRED || mode == SMOOTH_V_PRED ||
                mode == SMOOTH_H_PRED) ? 1 : 0;
    };
    int above_s = 0, left_s = 0;
    if (y4 > 0) {
        int r = y4 - 1;
        int c = x4;
        if (plane > 0) {
            if (sub_x && !(x4 & 1)) c += 1;
            if (sub_y && (y4 & 1)) r -= 1;
        }
        above_s = is_smooth(r, c);
    }
    if (x4 > 0) {
        int r = y4;
        int c = x4 - 1;
        if (plane > 0) {
            if (sub_x && (x4 & 1)) c -= 1;
            if (sub_y && !(y4 & 1)) r += 1;
        }
        left_s = is_smooth(r, c);
    }
    return (above_s || left_s) ? 1 : 0;
}

constexpr int MODE_TO_ANGLE[13] = {0, 90, 180, 45, 135, 113, 157,
                                   203, 67, 0, 0, 0, 0};
constexpr int ANGLE_STEP = 3;
constexpr int DR_INTRA_DERIV[90] = {
    0, 0, 0, 1023, 0, 0, 547, 0, 0, 372, 0, 0, 0, 0,
    273, 0, 0, 215, 0, 0, 178, 0, 0, 151, 0, 0, 132, 0, 0,
    116, 0, 0, 102, 0, 0, 0, 90, 0, 0, 80, 0, 0, 71, 0, 0,
    64, 0, 0, 57, 0, 0, 51, 0, 0, 45, 0, 0, 0, 40, 0, 0,
    35, 0, 0, 31, 0, 0, 27, 0, 0, 23, 0, 0, 19, 0, 0,
    15, 0, 0, 0, 0, 11, 0, 0, 7, 0, 0, 3, 0, 0};

int edge_strength(int ftype, int blk, int d) {
    if (ftype == 0) {
        if (blk <= 8) return d >= 56 ? 1 : 0;
        if (blk <= 12) return d >= 40 ? 1 : 0;
        if (blk <= 16) return d >= 40 ? 1 : 0;
        if (blk <= 24) return d >= 32 ? 3 : d >= 16 ? 2 : d >= 8 ? 1 : 0;
        if (blk <= 32) return d >= 32 ? 3 : d >= 4 ? 2 : 1;
        return 3;
    }
    if (blk <= 8) return d >= 64 ? 2 : d >= 40 ? 1 : 0;
    if (blk <= 16) return d >= 48 ? 2 : d >= 20 ? 1 : 0;
    if (blk <= 24) return d >= 4 ? 3 : 0;
    return 3;
}

// 08 7.11.2.4 directional intra prediction.
std::vector<std::vector<int>> pred_directional(
    int mode, int ady, int plane, Edge& A, Edge& L, int w, int h, int x4,
    int y4, bool enable_intra_edge, int ftype_hint, int frameW, int frameH) {
    (void)plane;
    int pAngle = MODE_TO_ANGLE[mode] + ady * ANGLE_STEP;
    int upA = 0, upL = 0;
    int ftype = ftype_hint;
    if (enable_intra_edge) {
        if (pAngle != 90 && pAngle != 180) {
            if (90 < pAngle && pAngle < 180 && (w + h) >= 24) {
                int c = (int)round2s(int64_t(L.get(0)) * 5 +
                                         int64_t(A.get(-1)) * 6 +
                                         int64_t(A.get(0)) * 5,
                                     4);
                L.set(-1, c);
                A.set(-1, c);
            }
            if (y4 > 0) {
                int d = std::abs(pAngle - 90);
                int strength = edge_strength(ftype, w + h, d);
                int numPx =
                    std::min(w, frameW - x4 * 4) + (pAngle < 90 ? h : 0) + 1;
                edge_filter(A, numPx, strength, false);
            }
            if (x4 > 0) {
                int d = std::abs(pAngle - 180);
                int strength = edge_strength(ftype, w + h, d);
                int numPx =
                    std::min(h, frameH - y4 * 4) + (pAngle > 180 ? w : 0) + 1;
                edge_filter(L, numPx, strength, true);
            }
        }
        // upsample selection
        int d = std::abs(pAngle - 90);
        int blk = w + h;
        if (d <= 0 || d >= 40) {
            upA = 0;
        } else if (ftype == 0) {
            upA = blk <= 16 ? 1 : 0;
        } else {
            upA = blk <= 8 ? 1 : 0;
        }
        int numPx = w + (pAngle < 90 ? h : 0);
        if (upA) edge_upsample(A, numPx);
        d = std::abs(pAngle - 180);
        if (d <= 0 || d >= 40) {
            upL = 0;
        } else if (ftype == 0) {
            upL = blk <= 16 ? 1 : 0;
        } else {
            upL = blk <= 8 ? 1 : 0;
        }
        numPx = h + (pAngle > 180 ? w : 0);
        if (upL) edge_upsample(L, numPx);
    }
    int dx, dy;
    if (pAngle < 90) {
        dx = DR_INTRA_DERIV[pAngle];
    } else if (90 < pAngle && pAngle < 180) {
        dx = DR_INTRA_DERIV[180 - pAngle];
    } else {
        dx = 0;
    }
    if (90 < pAngle && pAngle < 180) {
        dy = DR_INTRA_DERIV[pAngle - 90];
    } else if (pAngle > 180) {
        dy = DR_INTRA_DERIV[270 - pAngle];
    } else {
        dy = 0;
    }
    std::vector<std::vector<int>> pred(h, std::vector<int>(w));
    if (pAngle < 90) {
        int maxBaseX = (w + h - 1) << upA;
        for (int i = 0; i < h; ++i) {
            for (int j = 0; j < w; ++j) {
                int idx = (i + 1) * dx;
                int base = (idx >> (6 - upA)) + (j << upA);
                if (base < maxBaseX) {
                    int shift = ((idx << upA) >> 1) & 0x1F;
                    pred[i][j] = (int)round2s(int64_t(A.get(base)) * (32 - shift) +
                                                  int64_t(A.get(base + 1)) * shift,
                                              5);
                } else {
                    pred[i][j] = A.get(maxBaseX);
                }
            }
        }
    } else if (90 < pAngle && pAngle < 180) {
        for (int i = 0; i < h; ++i) {
            for (int j = 0; j < w; ++j) {
                int idx = (j << 6) - (i + 1) * dx;
                int base = idx >> (6 - upA);
                if (base >= -(1 << upA)) {
                    int shift = ((idx << upA) >> 1) & 0x1F;
                    pred[i][j] =
                        (int)round2s(int64_t(A.get(base)) * (32 - shift) +
                                         int64_t(A.get(base + 1)) * shift,
                                     5);
                } else {
                    idx = (i << 6) - (j + 1) * dy;
                    base = idx >> (6 - upL);
                    int shift = ((idx << upL) >> 1) & 0x1F;
                    pred[i][j] =
                        (int)round2s(int64_t(L.get(base)) * (32 - shift) +
                                         int64_t(L.get(base + 1)) * shift,
                                     5);
                }
            }
        }
    } else if (pAngle > 180) {
        for (int i = 0; i < h; ++i) {
            for (int j = 0; j < w; ++j) {
                int idx = (j + 1) * dy;
                int base = (idx >> (6 - upL)) + (i << upL);
                int shift = ((idx << upL) >> 1) & 0x1F;
                pred[i][j] = (int)round2s(int64_t(L.get(base)) * (32 - shift) +
                                              int64_t(L.get(base + 1)) * shift,
                                          5);
            }
        }
    } else if (pAngle == 90) {
        for (int i = 0; i < h; ++i)
            for (int j = 0; j < w; ++j) pred[i][j] = A.get(j);
    } else {
        for (int i = 0; i < h; ++i)
            for (int j = 0; j < w; ++j) pred[i][j] = L.get(i);
    }
    return pred;
}


// ---- palette (06 palette_mode_info / palette_tokens; 08 predict_palette) ----

constexpr int PAL_COLOR_CTX[9] = {-1, -1, 0, -1, -1, 4, 3, 2, 1};
constexpr int PAL_HASH_MUL[3] = {1, 2, 2};

// 04 NS(n)
int ns_read(Av1EntropyDecoder& dec, bool update, int n) {
    int w = 0;
    while ((1 << w) <= n) ++w;  // FloorLog2(n) + 1
    int m = (1 << w) - n;
    uint32_t v = 0;
    for (int i = 0; i < w - 1; ++i) {
        uint8_t bit = 0;
        dec.read_bit(bit);
        v = (v << 1) | bit;
    }
    if (v < (uint32_t)m) return (int)v;
    uint8_t extra = 0;
    dec.read_bit(extra);
    return ((int)v << 1) - m + extra;
}

struct PalColorResult {
    int ctx = -1;
    int order[8] = {0, 1, 2, 3, 4, 5, 6, 7};
};

// 06 get_palette_color_context
PalColorResult pal_color_context(const std::vector<std::vector<uint8_t>>& cmap,
                                 int r, int c, int n) {
    PalColorResult res;
    int scores[8] = {0};
    int order[8];
    for (int i = 0; i < 8; ++i) order[i] = i;
    if (c > 0) scores[cmap[r][c - 1]] += 2;
    if (r > 0 && c > 0) scores[cmap[r - 1][c - 1]] += 1;
    if (r > 0) scores[cmap[r - 1][c]] += 2;
    for (int i = 0; i < 3; ++i) {
        int max_score = scores[i];
        int max_idx = i;
        for (int j = i + 1; j < n; ++j) {
            if (scores[j] > max_score) {
                max_score = scores[j];
                max_idx = j;
            }
        }
        if (max_idx != i) {
            max_score = scores[max_idx];
            int max_color_order = order[max_idx];
            for (int k = max_idx; k > i; --k) {
                scores[k] = scores[k - 1];
                order[k] = order[k - 1];
            }
            scores[i] = max_score;
            order[i] = max_color_order;
        }
    }
    int hsh = 0;
    for (int i = 0; i < 3; ++i) hsh += scores[i] * PAL_HASH_MUL[i];
    res.ctx = PAL_COLOR_CTX[hsh];
    for (int i = 0; i < 8; ++i) res.order[i] = order[i];
    return res;
}


// ---- mutable CDF tables (adapted per frame; 09 Update_Cdf) ---------------

struct MTab {
    std::vector<uint16_t> d;
    std::vector<int> dims;
    void init(const Table& t) {
        d.assign(t.data, t.data + t.count);
        dims.assign(t.dims, t.dims + t.ndims);
    }
    std::span<uint16_t> row(const int* idx) {
        size_t off = 0;
        for (size_t k = 0; k < dims.size(); ++k) off = off * dims[k] + idx[k];
        return {d.data() + off, (size_t)dims.back()};
    }
};

// Ragged Default_Palette_{Y,Uv}_Color_Cdf: rows have size+1 entries
// (palette size 2..8 -> lengths 3..9).
std::span<uint16_t> pal_color_row(std::vector<uint16_t>& flat, int size_minus_2,
                                  int ctx) {
    size_t off = 0;
    for (int si = 0; si < size_minus_2; ++si) off += 5 * (si + 3);
    off += size_t(ctx) * (size_minus_2 + 3);
    return {flat.data() + off, (size_t)(size_minus_2 + 3)};
}

int pyround(double x) { return (int)std::nearbyint(x); }

// Intra-edge availability flags (dav1d src/intra_edge.h): one bit per
// chroma layout for "samples above-right exist" (TR) and "samples
// below-left exist" (BL). The flag word for a coding block is built
// by propagating these bits down the partition tree from the
// superblock root (dav1d src/intra_edge.c init_edges/init_mode_node,
// src/decode.c decode_sb); per transform block they decide whether
// the prediction reference extensions reach past the block edges
// (spec 7.11.2.1 haveAboveRight/haveBelowLeft).
constexpr int EF_I444_TR = 1 << 0, EF_I422_TR = 1 << 1, EF_I420_TR = 1 << 2;
constexpr int EF_I444_BL = 1 << 3, EF_I422_BL = 1 << 4, EF_I420_BL = 1 << 5;
constexpr int EF_ALL_TR = EF_I444_TR | EF_I422_TR | EF_I420_TR;
constexpr int EF_ALL_BL = EF_I444_BL | EF_I422_BL | EF_I420_BL;
constexpr int EF_ALL = EF_ALL_TR | EF_ALL_BL;

struct EdgeNodeInfo {
    int h0, h1, v0, v1, h4, v4, split[3];
};

// Child flag words for one partition node with flag word f whose
// block size is bSize (dav1d init_edges).
EdgeNodeInfo edge_node_info(int f, int bSize) {
    EdgeNodeInfo n;
    bool is8 = bSize == BLOCK_8X8, is16 = bSize == BLOCK_16X16;
    n.h0 = f | EF_ALL_BL;
    n.h1 = is8 ? (f & (EF_ALL_BL | EF_I420_TR)) : (f & EF_ALL_BL);
    n.v0 = f | EF_ALL_TR;
    n.v1 = is8 ? (f & (EF_ALL_TR | EF_I420_BL | EF_I422_BL))
               : (f & EF_ALL_TR);
    n.h4 = EF_ALL_BL | (is16 ? (f & EF_I420_TR) : 0);
    n.v4 = EF_ALL_TR | (is16 ? (f & (EF_I420_BL | EF_I422_BL)) : 0);
    n.split[0] = (f & EF_ALL_TR) | EF_I422_BL;
    n.split[1] = f | EF_I444_TR;
    n.split[2] = f & (EF_I420_TR | EF_I420_BL | EF_I422_BL);
    return n;
}

// Flag word for SPLIT quadrant q (0=TL, 1=TR, 2=BL, 3=BR) of a node
// with flag word f (dav1d init_mode_node).
int edge_split_child(int f, int q) {
    bool tr = (f & EF_ALL_TR) != 0, bl = (f & EF_ALL_BL) != 0;
    bool trq = !(q == 3 || (q == 1 && !tr));
    bool blq = (q == 0 || (q == 2 && bl));
    return (trq ? EF_ALL_TR : 0) | (blq ? EF_ALL_BL : 0);
}

struct FrameDec {
    const Seq& s;
    const FH& h;
    int mi_cols, mi_rows, Yw, Yh, padW, padH, Cw, Ch;
    Av1EntropyDecoder msac;
    bool update = true;
    std::map<std::string, MTab> T;
    std::vector<uint16_t> pal_y_color, pal_uv_color;

    std::vector<std::vector<int>> recs[3];
    std::vector<std::vector<int>> tx_types;
    std::vector<int> above_level[3], left_level[3], above_dc[3], left_dc[3];
    std::vector<std::vector<int>> mi_sizes, skips, InterTx;
    std::vector<std::vector<uint8_t>> y_modes, uv_modes;

    int pal_sizes[2][32][32];
    std::vector<int> pal_colors[2][32][32];
    std::vector<int> palY, palU, palV;
    std::vector<std::vector<uint8_t>> palYmap, palUVmap;
    bool palYon = false, palUVon = false;
    int palR = 0, palC = 0;

    FrameDec(const Seq& seq, const FH& fh, const uint8_t* tile, size_t tile_size)
        : s(seq), h(fh) {
        mi_cols = 2 * ((s.w + 7) >> 3);
        mi_rows = 2 * ((s.h + 7) >> 3);
        Yw = mi_cols * 4;
        Yh = mi_rows * 4;
        padW = ((mi_cols + 7) & ~7) * 4;
        padH = ((mi_rows + 7) & ~7) * 4;
        Cw = (padW + s.sub_x) >> s.sub_x;
        Ch = (padH + s.sub_y) >> s.sub_y;
        recs[0].assign(padH, std::vector<int>(padW, 128));
        recs[1].assign(Ch, std::vector<int>(Cw, 128));
        recs[2].assign(Ch, std::vector<int>(Cw, 128));
        tx_types.assign(Yh, std::vector<int>(Yw, DCT_DCT));
        for (int p = 0; p < 3; ++p) {
            int w = p == 0 ? Yw : (Yw + s.sub_x) >> s.sub_x;
            int hgt = p == 0 ? Yh : (Yh + s.sub_y) >> s.sub_y;
            above_level[p].assign(w, 0);
            left_level[p].assign(hgt, 0);
            above_dc[p].assign(w, 0);
            left_dc[p].assign(hgt, 0);
        }
        mi_sizes.assign(mi_rows, std::vector<int>(mi_cols, BLOCK_4X4));
        skips.assign(mi_rows, std::vector<int>(mi_cols, 0));
        y_modes.assign(mi_rows, std::vector<uint8_t>(mi_cols, DC_PRED));
        uv_modes.assign(mi_rows, std::vector<uint8_t>(mi_cols, 0));
        InterTx.assign(mi_rows, std::vector<int>(mi_cols, TX_4X4));
        std::memset(pal_sizes, 0, sizeof(pal_sizes));

        // Load default CDFs (10) into mutable tile-local copies.
        T["part_w8"].init(av1spec::t_part_w8);
        T["part_w16"].init(av1spec::t_part_w16);
        T["part_w32"].init(av1spec::t_part_w32);
        T["part_w64"].init(av1spec::t_part_w64);
        T["part_w128"].init(av1spec::t_part_w128);
        T["skip"].init(av1spec::t_skip);
        T["y_mode"].init(av1spec::t_y_mode);
        T["uv_cfl"].init(av1spec::t_uv_cfl);
        T["uv_nocfl"].init(av1spec::t_uv_nocfl);
        T["angle_delta"].init(av1spec::t_angle_delta);
        T["tx8"].init(av1spec::t_tx8);
        T["tx16"].init(av1spec::t_tx16);
        T["tx32"].init(av1spec::t_tx32);
        T["tx64"].init(av1spec::t_tx64);
        T["fi_mode"].init(av1spec::t_fi_mode);
        T["fi"].init(av1spec::t_fi);
        T["txb_skip"].init(av1spec::t_txb_skip);
        T["eob_pt_16"].init(av1spec::t_eob_pt_16);
        T["eob_pt_32"].init(av1spec::t_eob_pt_32);
        T["eob_pt_64"].init(av1spec::t_eob_pt_64);
        T["eob_pt_128"].init(av1spec::t_eob_pt_128);
        T["eob_pt_256"].init(av1spec::t_eob_pt_256);
        T["eob_pt_512"].init(av1spec::t_eob_pt_512);
        T["eob_pt_1024"].init(av1spec::t_eob_pt_1024);
        T["eob_extra"].init(av1spec::t_eob_extra);
        T["dc_sign"].init(av1spec::t_dc_sign);
        T["base_eob"].init(av1spec::t_base_eob);
        T["base"].init(av1spec::t_base);
        T["br"].init(av1spec::t_br);
        T["txtp_intra1"].init(av1spec::t_txtp_intra1);
        T["txtp_intra2"].init(av1spec::t_txtp_intra2);
        T["cfl_sign"].init(av1spec::t_cfl_sign);
        T["cfl_alpha"].init(av1spec::t_cfl_alpha);
        T["pal_ymode"].init(av1spec::t_pal_ymode);
        T["pal_uvmode"].init(av1spec::t_pal_uvmode);
        T["pal_y_sz"].init(av1spec::t_pal_y_sz);
        T["pal_uv_sz"].init(av1spec::t_pal_uv_sz);
        pal_y_color.assign(av1spec::t_pal_y_c.data,
                           av1spec::t_pal_y_c.data + av1spec::t_pal_y_c.count);
        pal_uv_color.assign(av1spec::t_pal_uv_c.data,
                            av1spec::t_pal_uv_c.data + av1spec::t_pal_uv_c.count);
        update = !h.disable_cdf_update;
        msac.reset(tile, tile_size);
    }

    std::span<uint16_t> row(const char* name, int a = 0, int b = 0, int c = 0,
                            int d = 0, int e = 0) {
        int idx[6] = {a, b, c, d, e, 0};
        return T[name].row(idx);
    }

    int read(std::span<uint16_t> cdf) {
        uint8_t sym = 0;
        if (!msac.read_symbol(cdf, sym, update)) return -1;
        return sym;
    }
    uint32_t read_lit(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i) {
            uint8_t bit = 0;
            msac.read_bit(bit);
            v = (v << 1) | bit;
        }
        return v;
    }

    bool is_inside(int r, int c) {
        return r >= 0 && r < mi_rows && c >= 0 && c < mi_cols;
    }

    int skip_ctx_luma(int x4, int y4, int w4, int h4, int bw4, int bh4) {
        // Spec get_skip_ctx, luma: a block equal to its transform block
        // reads context 0. Otherwise the OR of the neighbour residual
        // contexts (masked to 6 bits, so the 0x40 "unavailable/skipped"
        // marker reads as 0 in our 0-based channels) is capped at 4 and
        // mapped through the spec's skip-context table [above][left].
        if (bw4 == w4 && bh4 == h4) return 0;
        static const int kSkipCtx[5][5] = {
            {1, 2, 2, 2, 3}, {2, 4, 4, 4, 5}, {2, 4, 4, 4, 5},
            {2, 4, 4, 4, 5}, {3, 5, 5, 5, 6}};
        int top = 0, left = 0;
        for (int k = 0; k < w4; ++k)
            if (x4 + k < (int)above_level[0].size())
                top |= above_level[0][x4 + k];
        for (int k = 0; k < h4; ++k)
            if (y4 + k < (int)left_level[0].size())
                left |= left_level[0][y4 + k];
        int a = std::min(top & 63, 4), l = std::min(left & 63, 4);
        return kSkipCtx[a][l];
    }

    int skip_ctx_chroma(int plane, int x4, int y4, int w4, int h4, int bw4,
                        int bh4) {
        // Spec get_skip_ctx, chroma: 7 + 3*not_one_blk + above + left,
        // where a direction counts when any neighbour residual context
        // differs from the unavailable/skipped marker (in our channels:
        // level or DC category nonzero), and not_one_blk compares the
        // subsampled block log-size against the transform log-size.
        int above = 0, left = 0;
        for (int k = 0; k < w4; ++k)
            if (x4 + k < (int)above_level[plane].size())
                above |= above_level[plane][x4 + k] | above_dc[plane][x4 + k];
        for (int k = 0; k < h4; ++k)
            if (y4 + k < (int)left_level[plane].size())
                left |= left_level[plane][y4 + k] | left_dc[plane][y4 + k];
        auto log2i = [](int v) {
            int r = 0;
            while (v > 1) { v >>= 1; ++r; }
            return r;
        };
        int ss_hor = s.sub_x ? 1 : 0, ss_ver = s.sub_y ? 1 : 0;
        int blw = log2i(bw4), blh = log2i(bh4);
        int not_one_blk =
            (blw - (blw > 0 && ss_hor ? 1 : 0) > log2i(w4)) ||
            (blh - (blh > 0 && ss_ver ? 1 : 0) > log2i(h4));
        return 7 + not_one_blk * 3 + (above ? 1 : 0) + (left ? 1 : 0);
    }

    void update_txb_ctx(int plane, int x4, int y4, int tw4, int th4, int cul,
                        int dccat) {
        for (int k = 0; k < tw4; ++k)
            if (x4 + k < (int)above_level[plane].size()) {
                above_level[plane][x4 + k] = cul;
                above_dc[plane][x4 + k] = dccat;
            }
        for (int k = 0; k < th4; ++k)
            if (y4 + k < (int)left_level[plane].size()) {
                left_level[plane][y4 + k] = cul;
                left_dc[plane][y4 + k] = dccat;
            }
    }

    // ---- coefficient decode (09 coeffs) ---------------------------------

    void decode_coeffs(int plane, int txSz, int& txType, int qctx,
                       int txb_ctx, int x4, int y4, int mode, bool reduced,
                       bool lossless, int32_t* Quant, int& eob, bool& az) {
        int ptype = plane > 0 ? 1 : 0;
        int txSzCtx = (TX_SQR[txSz] + TX_SQR_UP[txSz] + 1) >> 1;
        int w = TX_W[txSz], hgt = TX_H[txSz];
        az = read(row("txb_skip", qctx, txSzCtx, txb_ctx)) != 0;
        std::memset(Quant, 0, sizeof(int32_t) * w * hgt);
        eob = 0;
        if (az) return;
        if (plane == 0) {
            int setv = get_tx_set(txSz, reduced);
            if (setv > 0 && !lossless) {
                int mn = TX_SQR[txSz];
                int idx;
                if (reduced || mn == TX_16X16) {
                    idx = read(row("txtp_intra2", mn, mode));
                    txType = TX_TYPE_INV_SET2[idx];
                } else {
                    idx = read(row("txtp_intra1", mn, mode));
                    txType = TX_TYPE_INV_SET1[idx];
                }
            } else {
                txType = DCT_DCT;
            }
        }
        int ems = std::min(TX_WL[txSz], 5) + std::min(TX_HL[txSz], 5) - 4;
        const char* eob_tabs[7] = {"eob_pt_16", "eob_pt_32", "eob_pt_64",
                                   "eob_pt_128", "eob_pt_256", "eob_pt_512",
                                   "eob_pt_1024"};
        int eobPt;
        if (ems <= 4) {
            // The 16..256 eob tables carry a 1D/2D set dimension: a 1D
            // transform reads its eob category from the 1D set.
            int is_1d = get_tx_class(txType) != TX_CLASS_2D ? 1 : 0;
            eobPt = read(row(eob_tabs[ems], qctx, ptype, is_1d)) + 1;
        } else {
            eobPt = read(row(eob_tabs[ems], qctx, ptype)) + 1;
        }
        eob = eobPt < 2 ? eobPt : (1 << (eobPt - 2)) + 1;
        int eobShift = std::max(-1, eobPt - 3);
        if (eobShift >= 0) {
            int eob_extra = read(row("eob_extra", qctx, txSzCtx, ptype, eobPt - 3));
            if (eob_extra) eob += 1 << eobShift;
            for (int i = eobShift - 1; i >= 0; --i) {
                int bit = (int)read_lit(1);
                eob += bit << i;
            }
        }
        for (int c = eob - 1; c >= 0; --c) {
            int pos = scan_at_tx(txSz, txType, c);
            int level;
            if (c == eob - 1) {
                int bctx = get_coeff_base_ctx(txSz, plane, x4, y4, pos, c, 1,
                                              Quant, txType) - 38;
                level = read(row("base_eob", qctx, txSzCtx, ptype, bctx)) + 1;
            } else {
                int bctx = get_coeff_base_ctx(txSz, plane, x4, y4, pos, c, 0,
                                              Quant, txType);
                level = read(row("base", qctx, txSzCtx, ptype, bctx));
            }
            if (level > 2) {
                for (int it = 0; it < 4; ++it) {
                    int brc = get_br_ctx(txSz, plane, x4, y4, pos, Quant, txType);
                    int br = read(row("br", qctx, std::min(txSzCtx, 3), ptype, brc));
                    level += br;
                    if (br < 3) break;
                }
            }
            Quant[pos] = level;
        }
        for (int c = 0; c < eob; ++c) {
            int pos = scan_at_tx(txSz, txType, c);
            int sign = 0;
            if (Quant[pos] != 0) {
                if (c == 0) {
                    int tw4 = TX_W[txSz] >> 2, th4 = TX_H[txSz] >> 2;
                    int dcSign = 0;
                    for (int k = 0; k < tw4; ++k)
                        if (x4 + k < (int)above_dc[plane].size()) {
                            int v = above_dc[plane][x4 + k];
                            if (v == 1) dcSign -= 1;
                            else if (v == 2) dcSign += 1;
                        }
                    for (int k = 0; k < th4; ++k)
                        if (y4 + k < (int)left_dc[plane].size()) {
                            int v = left_dc[plane][y4 + k];
                            if (v == 1) dcSign -= 1;
                            else if (v == 2) dcSign += 1;
                        }
                    int sctx = dcSign < 0 ? 1 : (dcSign > 0 ? 2 : 0);
                    sign = read(row("dc_sign", qctx, ptype, sctx));
                } else {
                    sign = (int)read_lit(1);
                }
            }
            if (Quant[pos] > 14) {
                int length = 0;
                for (;;) {
                    length += 1;
                    int bit = (int)read_lit(1);
                    if (bit) break;
                    if (length > 31) {
                        failed = true;
                        return;
                    }
                }
                int x = 1;
                for (int k = length - 2; k >= 0; --k) {
                    int bit = (int)read_lit(1);
                    x = (x << 1) | bit;
                }
                Quant[pos] = x + 14;
            }
            if (sign) Quant[pos] = -Quant[pos];
        }
    }


    bool failed = false;

    // ---- palette pipeline ------------------------------------------------

    std::vector<int> get_pal_cache(int plane, int r, int c, bool AvailL) {
        int aboveN = ((r * 4) % 64) && r > 0 ? pal_sizes[plane][r - 1][c] : 0;
        int leftN = AvailL ? pal_sizes[plane][r][c - 1] : 0;
        int ai = 0, li = 0;
        std::vector<int> cache;
        while (ai < aboveN && li < leftN) {
            int aC = pal_colors[plane][r - 1][c][ai];
            int lC = pal_colors[plane][r][c - 1][li];
            if (lC < aC) {
                if (cache.empty() || lC != cache.back()) cache.push_back(lC);
                li += 1;
            } else {
                if (cache.empty() || aC != cache.back()) cache.push_back(aC);
                ai += 1;
                if (lC == aC) li += 1;
            }
        }
        while (ai < aboveN) {
            int v = pal_colors[plane][r - 1][c][ai];
            ai += 1;
            if (cache.empty() || v != cache.back()) cache.push_back(v);
        }
        while (li < leftN) {
            int v = pal_colors[plane][r][c - 1][li];
            li += 1;
            if (cache.empty() || v != cache.back()) cache.push_back(v);
        }
        return cache;
    }

    std::vector<int> read_pal_plane_colors(int plane, int r, int c, int size,
                                           bool AvailL) {
        std::vector<int> cache = get_pal_cache(plane, r, c, AvailL);
        std::vector<int> cols;
        for (int i = 0; i < (int)cache.size(); ++i) {
            if ((int)cols.size() >= size) break;
            int use = (int)read_lit(1);
            if (use) cols.push_back(cache[i]);
        }
        if ((int)cols.size() < size) cols.push_back((int)read_lit(8));
        int pal_bits = 0;
        if ((int)cols.size() < size) {
            int num_extra = (int)read_lit(2);
            pal_bits = (8 - 3) + num_extra;
        }
        while ((int)cols.size() < size) {
            int delta = (int)read_lit(pal_bits);
            if (plane == 0) delta += 1;  // 06 palette_delta_y++
            cols.push_back(std::min(255, cols.back() + delta));
            int rng = plane == 0 ? (256 - cols.back() - 1) : (256 - cols.back());
            int pw = 0;
            while ((1 << pw) < std::max(rng, 2)) pw += 1;
            pal_bits = std::min(pal_bits, pw);
        }
        std::sort(cols.begin(), cols.end());
        return cols;
    }

    void read_palette_uv(int r, int c, int size, bool AvailL,
                         std::vector<int>& cols_u, std::vector<int>& cols_v) {
        cols_u = read_pal_plane_colors(1, r, c, size, AvailL);
        cols_v.clear();
        int delta_encode_v = (int)read_lit(1);
        if (delta_encode_v) {
            int num_extra = (int)read_lit(2);
            int pal_bits = (8 - 4) + num_extra;
            cols_v.push_back((int)read_lit(8));
            for (int idx = 1; idx < size; ++idx) {
                int delta = (int)read_lit(pal_bits);
                if (delta) {
                    if ((int)read_lit(1)) delta = -delta;
                }
                int val = cols_v[idx - 1] + delta;
                if (val < 0) val += 256;
                if (val >= 256) val -= 256;
                cols_v.push_back(std::min(255, val));
            }
        } else {
            for (int idx = 0; idx < size; ++idx) cols_v.push_back((int)read_lit(8));
        }
    }

    std::vector<std::vector<uint8_t>> palette_tokens(
        const std::vector<int>& colors, int subX, int subY, int r, int c,
        int bw4, int bh4, bool is_uv) {
        int size = (int)colors.size();
        int blockH = bh4 * 4, blockW = bw4 * 4;
        int onH = std::min(blockH, (mi_rows - r) * 4);
        int onW = std::min(blockW, (mi_cols - c) * 4);
        if (is_uv) {
            blockH = blockH >> subY;
            blockW = blockW >> subX;
            onH = onH >> subY;
            onW = onW >> subX;
            if (blockW < 4) {
                blockW += 2;
                onW += 2;
            }
            if (blockH < 4) {
                blockH += 2;
                onH += 2;
            }
        }
        std::vector<std::vector<uint8_t>> cmap(blockH,
                                               std::vector<uint8_t>(blockW, 0));
        cmap[0][0] = (uint8_t)ns_read(msac, update, size);
        for (int i = 1; i < onH + onW - 1; ++i) {
            for (int j = std::min(i, onW - 1); j >= std::max(0, i - onH + 1); --j) {
                PalColorResult cr = pal_color_context(cmap, i - j, j, size);
                if (cr.ctx < 0) {
                    failed = true;
                    return cmap;
                }
                std::span<uint16_t> cdf =
                    is_uv ? pal_color_row(pal_uv_color, size - 2, cr.ctx)
                          : pal_color_row(pal_y_color, size - 2, cr.ctx);
                int idx = read(cdf);
                cmap[i - j][j] = (uint8_t)cr.order[idx];
            }
        }
        for (int i = 0; i < onH; ++i)
            for (int j = onW; j < blockW; ++j) cmap[i][j] = cmap[i][onW - 1];
        for (int i = onH; i < blockH; ++i)
            for (int j = 0; j < blockW; ++j) cmap[i][j] = cmap[onH - 1][j];
        return cmap;
    }

    // 08 predict_palette. Returns false when no palette covers the region.
    bool pal_pred(int plane, int x4, int y4, int w4, int h4,
                  std::vector<std::vector<int>>& grid) {
        if (plane == 0) {
            if (!palYon) return false;
        } else if (!palUVon) {
            return false;
        }
        const std::vector<int>& colors = plane == 0 ? palY
                                        : plane == 1 ? palU : palV;
        const std::vector<std::vector<uint8_t>>& cmap =
            plane == 0 ? palYmap : palUVmap;
        int subX = plane ? s.sub_x : 0;
        int subY = plane ? s.sub_y : 0;
        int bx = palC >> subX;
        int by = palR >> subY;
        int col0 = (x4 - bx) * 4;
        int row0 = (y4 - by) * 4;
        grid.assign(h4 * 4, std::vector<int>(w4 * 4));
        for (int i = 0; i < h4 * 4; ++i) {
            int rr = std::min(std::max(row0 + i, 0), (int)cmap.size() - 1);
            for (int j = 0; j < w4 * 4; ++j) {
                int cc = std::min(std::max(col0 + j, 0), (int)cmap[0].size() - 1);
                grid[i][j] = colors[cmap[rr][cc]];
            }
        }
        return true;
    }

    // ---- prediction (08 7.11.2) ----------------------------------------

    // Per-transform-block edge availability (dav1d recon_b_intra):
    // may the reference arrays extend past the block's right/top or
    // bottom/left edges? cbx4l/cby4l/bw4l/bh4l describe the coding
    // block in luma 4px units; txoffx/txoffy/txw4/txh4 the transform
    // block within it, in this plane's 4px units.
    void tx_edge_flags(int plane, int eflags, int cbx4l, int cby4l,
                       int bw4l, int bh4l, int txoffx, int txoffy,
                       int txw4, int txh4, bool& haveAR, bool& haveBL) {
        int w4l = std::min(bw4l, mi_cols - cbx4l);
        int h4l = std::min(bh4l, mi_rows - cby4l);
        if (plane == 0) {
            int initx = (txoffx / 16) * 16, inity = (txoffy / 16) * 16;
            int subw4 = std::min(w4l, initx + 16);
            int subh4 = std::min(h4l, inity + 16);
            int sbtr = (initx + 16 < w4l)
                           ? 1
                           : (inity ? 0 : ((eflags & EF_I444_TR) != 0));
            int sbbl = initx
                           ? 0
                           : ((inity + 16 < h4l)
                                  ? 1
                                  : ((eflags & EF_I444_BL) != 0));
            haveAR = !((txoffy > inity || !sbtr) && (txoffx + txw4 >= subw4));
            haveBL = !((txoffx > initx) || (!sbbl && txoffy + txh4 >= subh4));
        } else {
            int ss_hor = s.sub_x, ss_ver = s.sub_y;
            int cw4 = (w4l + ss_hor) >> ss_hor;
            int ch4 = (h4l + ss_ver) >> ss_ver;
            int initx = ((txoffx << ss_hor) / 16) * 16;
            int inity = ((txoffy << ss_ver) / 16) * 16;
            int layout = (ss_hor && ss_ver) ? 3 : (ss_hor ? 2 : 1);
            int sbtr = (((initx + 16) >> ss_hor) < cw4)
                           ? 1
                           : (inity ? 0
                                     : ((eflags & (EF_I420_TR >> (layout - 1))) != 0));
            int sbbl = initx
                           ? 0
                           : ((((inity + 16) >> ss_ver) < ch4)
                                  ? 1
                                  : ((eflags & (EF_I420_BL >> (layout - 1))) != 0));
            int subcw4 = std::min(cw4, (initx + 16) >> ss_hor);
            int subch4 = std::min(ch4, (inity + 16) >> ss_ver);
            haveAR = !((txoffy > (inity >> ss_ver) || !sbtr) &&
                       (txoffx + txw4 >= subcw4));
            haveBL = !((txoffx > (initx >> ss_hor)) ||
                       (!sbbl && txoffy + txh4 >= subch4));
        }
    }

    std::vector<std::vector<int>> predict_block(int plane, int x4, int y4,
                                                int bw4, int bh4,
                                                std::vector<std::vector<int>>& rec,
                                                int mode, int use_fi, int fi_mode,
                                                int ady, bool haveAboveRight,
                                                bool haveBelowLeft,
                                                int cbCol, int cbRow) {
        int bd = s.bit_depth;
        int w = bw4 * 4, hgt = bh4 * 4;
        int x = x4 * 4, y = y4 * 4;
        int fw4 = ((plane ? ((Yw + s.sub_x) >> s.sub_x) : Yw) + 3) >> 2;
        int fh4 = ((plane ? ((Yh + s.sub_y) >> s.sub_y) : Yh) + 3) >> 2;
        int frameW = fw4 * 4, frameH = fh4 * 4;
        bool have_top = y4 > 0;
        bool have_left = x4 > 0;
        int above[2 * 64 + 64], left[2 * 64 + 64];
        if (have_top) {
            int limit = std::min(fw4 * 4 - 1,
                                 x + (haveAboveRight ? 2 * w : w) - 1);
            for (int i = 0; i < 2 * w + hgt; ++i)
                above[i] = rec[y - 1][std::min(limit, x + i)];
        } else if (have_left) {
            for (int i = 0; i < 2 * w + hgt; ++i) above[i] = rec[y][x - 1];
        } else {
            int v = (1 << (bd - 1)) - 1;
            for (int i = 0; i < 2 * w + hgt; ++i) above[i] = v;
        }
        if (have_left) {
            int limit = std::min(fh4 * 4 - 1,
                                 y + (haveBelowLeft ? 2 * hgt : hgt) - 1);
            for (int i = 0; i < 2 * hgt + w; ++i)
                left[i] = rec[std::min(limit, y + i)][x - 1];
        } else if (have_top) {
            for (int i = 0; i < 2 * hgt + w; ++i) left[i] = rec[y - 1][x];
        } else {
            int v = (1 << (bd - 1)) + 1;
            for (int i = 0; i < 2 * hgt + w; ++i) left[i] = v;
        }
        int corner;
        if (have_top && have_left) corner = rec[y - 1][x - 1];
        else if (have_top) corner = rec[y - 1][x];
        else if (have_left) corner = rec[y][x - 1];
        else corner = 1 << (bd - 1);
        if (use_fi && plane == 0) {
            return filter_intra_rect(fi_mode, left, above, corner, hgt, w, bd);
        }
        if (mode == UV_CFL_PRED) mode = DC_PRED;
        if (mode == DC_PRED) {
            return pred_dc(have_left, have_top, w, hgt, left, above, bd);
        }
        std::vector<std::vector<int>> pred(hgt, std::vector<int>(w));
        // V_PRED/H_PRED go through the directional process below: with
        // a nonzero angle delta they are not plain copies (spec
        // 7.11.2), and pred_directional reduces to the copy at
        // exactly 90/180 degrees.
        if (mode == PAETH_PRED) {
            for (int i = 0; i < hgt; ++i) {
                for (int j = 0; j < w; ++j) {
                    int base = above[j] + left[i] - corner;
                    int pa = std::abs(base - above[j]);
                    int pl = std::abs(base - left[i]);
                    int pc = std::abs(base - corner);
                    if (pa <= pl && pa <= pc) pred[i][j] = above[j];
                    else if (pl <= pc) pred[i][j] = left[i];
                    else pred[i][j] = corner;
                }
            }
            return pred;
        }
        if (mode == SMOOTH_PRED || mode == SMOOTH_V_PRED || mode == SMOOTH_H_PRED) {
            return sm_pred(mode, left, above, corner, w, hgt);
        }
        if (mode >= 0 && mode <= 8) {
            Edge A, L;
            A.init(above, w + hgt, w + hgt);
            L.init(left, w + hgt, w + hgt);
            A.set(-1, corner);
            L.set(-1, corner);
            int ftype = get_filter_type(plane, cbCol, cbRow, s.sub_x, s.sub_y,
                                        y_modes, uv_modes);
            return pred_directional(mode, ady, plane, A, L, w, hgt, x4, y4,
                                    s.enable_intra_edge, ftype, frameW, frameH);
        }
        failed = true;
        return pred;
    }


    // ---- reconstruction of one transform block --------------------------

    void do_txb(int plane, int txSz, int x4, int y4, int bw4, int bh4,
                int mode, int use_fi, int fi_mode, int uv_mode, int ady,
                int cflU, int cflV, bool haveAboveRight,
                bool haveBelowLeft, int cbCol, int cbRow) {
        if (failed) return;
        int subX = plane ? s.sub_x : 0;
        int subY = plane ? s.sub_y : 0;
        int maxX = (mi_cols * 4) >> subX;
        int maxY = (mi_rows * 4) >> subY;
        if (x4 * 4 >= maxX || y4 * 4 >= maxY) return;  // 06 transform_block
        int tctx;
        if (plane == 0) {
            tctx = skip_ctx_luma(x4, y4, TX_W[txSz] >> 2, TX_H[txSz] >> 2,
                                 bw4, bh4);
        } else {
            tctx = skip_ctx_chroma(plane, x4, y4, TX_W[txSz] >> 2,
                                   TX_H[txSz] >> 2, bw4, bh4);
        }
        int txType = plane == 0 ? DCT_DCT : MODE_TO_TXFM[uv_mode];
        static int32_t Quant[64 * 64];
        int eob;
        bool az;
        decode_coeffs(plane, txSz, txType, get_qctx(h.base_q_idx), tctx, x4, y4,
                      mode, h.reduced_tx_set, h.lossless, Quant, eob, az);
        if (failed) return;
        if (plane == 0) {
            for (int jj = 0; jj < (TX_H[txSz] >> 2); ++jj)
                for (int ii = 0; ii < (TX_W[txSz] >> 2); ++ii)
                    if (y4 + jj < Yh && x4 + ii < Yw)
                        tx_types[y4 + jj][x4 + ii] = txType;
        }
        int cul = 0;
        if (!az) {
            int64_t sum = 0;
            for (int i = 0; i < TX_W[txSz] * TX_H[txSz]; ++i)
                sum += std::abs(Quant[i]);
            cul = (int)std::min<int64_t>(63, sum);
        }
        int dccat = 0;
        if (!az && Quant[0] != 0) dccat = Quant[0] < 0 ? 1 : 2;
        update_txb_ctx(plane, x4, y4, TX_W[txSz] >> 2, TX_H[txSz] >> 2, cul,
                       dccat);

        std::vector<std::vector<int>>& rec = recs[plane];
        int pred_w4 = TX_W[txSz] >> 2, pred_h4 = TX_H[txSz] >> 2;
        std::vector<std::vector<int>> pred;
        bool have_pal = pal_pred(plane, x4, y4, pred_w4, pred_h4, pred);
        if (!have_pal) {
            pred = predict_block(plane, x4, y4, pred_w4, pred_h4, rec, mode,
                                 use_fi, fi_mode, ady, haveAboveRight,
                                 haveBelowLeft, cbCol, cbRow);
        }
        if (plane > 0 && mode == UV_CFL_PRED) {
            int alpha = plane == 1 ? cflU : cflV;
            int w = TX_W[txSz], hgt = TX_H[txSz];
            std::vector<std::vector<int>> L(hgt, std::vector<int>(w));
            int64_t lumaAvg = 0;
            for (int i = 0; i < hgt; ++i) {
                int lumaY = (y4 * 4 + i) << s.sub_y;
                lumaY = std::min(lumaY, (((y4 + pred_h4) * 4) << s.sub_y) -
                                        (1 << s.sub_y));
                for (int j = 0; j < w; ++j) {
                    int lumaX = (x4 * 4 + j) << s.sub_x;
                    lumaX = std::min(lumaX, (((x4 + pred_w4) * 4) << s.sub_x) -
                                            (1 << s.sub_x));
                    int t = 0;
                    for (int dy = 0; dy < s.sub_y + 1; ++dy)
                        for (int dx = 0; dx < s.sub_x + 1; ++dx)
                            t += recs[0][lumaY + dy][lumaX + dx];
                    int v = t << (3 - s.sub_x - s.sub_y);
                    L[i][j] = v;
                    lumaAvg += v;
                }
            }
            lumaAvg = round2s(lumaAvg, TX_WL[txSz] + TX_HL[txSz]);
            for (int i = 0; i < hgt; ++i)
                for (int j = 0; j < w; ++j)
                    pred[i][j] = clip1(pred[i][j] +
                                           round2s_signed(int64_t(alpha) *
                                                       (L[i][j] - lumaAvg),
                                                   6),
                                       s.bit_depth);
        }
        static int64_t resid[64][64];
        if (h.lossless) {
            reconstruct(Quant, txSz, txType, s.bit_depth, true, 4, 4, resid);
        } else {
            int qidx = h.base_q_idx;
            int dcdc = plane == 0 ? h.delta_q_y_dc
                     : plane == 1 ? h.delta_q_u_dc : h.delta_q_v_dc;
            int dcac = plane == 0 ? 0
                     : plane == 1 ? h.delta_q_u_ac : h.delta_q_v_ac;
            int q2dc = (int)av1spec::dcQ.at((s.bit_depth - 8) >> 1,
                                            std::max(0, std::min(255, qidx + dcdc)));
            int q2ac = (int)av1spec::acQ.at((s.bit_depth - 8) >> 1,
                                            std::max(0, std::min(255, qidx + dcac)));
            reconstruct(Quant, txSz, txType, s.bit_depth, false, q2dc, q2ac,
                        resid);
        }
        for (int i = 0; i < TX_H[txSz]; ++i)
            for (int j = 0; j < TX_W[txSz]; ++j)
                rec[y4 * 4 + i][x4 * 4 + j] =
                    clip1(pred[i][j] + resid[i][j], s.bit_depth);
    }

    void residual(int r, int c, int subSize, int TxSize, int mode, int uv_mode,
                  int use_fi, int fi_mode, int ady, int ady2, int cflU,
                  int cflV, int eflags) {
        for (int plane = 0; plane < 1 + 2 * (!s.mono); ++plane) {
            int txSz = h.lossless ? TX_4X4
                                  : get_tx_size_uv(plane, TxSize, subSize,
                                                   s.sub_x, s.sub_y);
            int stepX = TX_W[txSz] >> 2;
            int stepY = TX_H[txSz] >> 2;
            int planeSz = get_plane_residual_size(subSize, plane, s.sub_x, s.sub_y);
            int num4x4W = NUM4_W[planeSz];
            int num4x4H = NUM4_H[planeSz];
            int subX = plane ? s.sub_x : 0;
            int subY = plane ? s.sub_y : 0;
            int baseXBlock = (c >> subX) * 4;
            int baseYBlock = (r >> subY) * 4;
            int mode_p = plane == 0 ? mode : uv_mode;
            int ady_p = plane == 0 ? ady : ady2;
            for (int y = 0; y < num4x4H; y += stepY) {
                for (int x = 0; x < num4x4W; x += stepX) {
                    int startX = (baseXBlock >> 2) + x;
                    int startY = (baseYBlock >> 2) + y;
                    bool haveAR, haveBL;
                    tx_edge_flags(plane, eflags, c, r, NUM4_W[subSize],
                                  NUM4_H[subSize], x, y, stepX, stepY, haveAR,
                                  haveBL);
                    do_txb(plane, txSz, startX, startY, num4x4W, num4x4H,
                           mode_p, use_fi, fi_mode, uv_mode, ady_p, cflU, cflV,
                           haveAR, haveBL, c, r);
                }
            }
        }
    }

    int get_above_tx_width(int row, int col) {
        if (row == 0) return 64;
        return TX_W[InterTx[row - 1][col]];
    }
    int get_left_tx_height(int row, int col) {
        if (col == 0) return 64;
        return TX_H[InterTx[row][col - 1]];
    }

    int read_tx_size(int subSize, bool AvailU, bool AvailL, int r, int c,
                     bool skip) {
        int maxRect = MAX_TX_SIZE_RECT[subSize];
        int TxSize;
        if (h.tx_mode == 0) {
            TxSize = TX_4X4;
        } else if (h.tx_mode == 1 || skip) {
            // TX_MODE_LARGEST, or a skipped block (the spec reads no
            // tx_size symbol for skipped blocks): largest transform.
            TxSize = maxRect;
        } else {
            if (subSize > BLOCK_4X4) {
                int aboveW = AvailU ? get_above_tx_width(r, c) : 0;
                int leftH = AvailL ? get_left_tx_height(r, c) : 0;
                int ctx = (aboveW >= TX_W[maxRect] ? 1 : 0) +
                          (leftH >= TX_H[maxRect] ? 1 : 0);
                int maxTxDepth = TX_SQR_UP[maxRect];
                std::span<uint16_t> cdf;
                if (maxTxDepth == 4) cdf = row("tx64", ctx);
                else if (maxTxDepth == 3) cdf = row("tx32", ctx);
                else if (maxTxDepth == 2) cdf = row("tx16", ctx);
                else cdf = row("tx8", ctx);
                int tx_depth = read(cdf);
                TxSize = maxRect;
                for (int i = 0; i < tx_depth; ++i) TxSize = SPLIT_TX_SIZE[TxSize];
            } else {
                TxSize = TX_4X4;
            }
        }
        // Neighbour contexts read the transform size covering each MI,
        // and an intra block's transform size is uniform, so record it
        // over the whole block (not just one transform footprint).
        for (int yy = 0; yy < NUM4_H[subSize]; ++yy)
            for (int xx = 0; xx < NUM4_W[subSize]; ++xx)
                if (r + yy < (int)InterTx.size() &&
                    c + xx < (int)InterTx[0].size())
                    InterTx[r + yy][c + xx] = TxSize;
        return TxSize;
    }

    void read_cfl_alphas(int& alphaU, int& alphaV) {
        int signs = read(row("cfl_sign"));
        int sign = signs + 1;
        int signU = sign / 3;
        int signV = sign % 3;
        alphaU = 0;
        alphaV = 0;
        if (signU != 0) {
            int ctx = (signU - 1) * 3 + signV;
            alphaU = 1 + read(row("cfl_alpha", ctx));
            if (signU == 1) alphaU = -alphaU;
        }
        if (signV != 0) {
            int ctx = signU + 3 * (signV - 1);
            alphaV = 1 + read(row("cfl_alpha", ctx));
            if (signV == 1) alphaV = -alphaV;
        }
    }

    // ---- block / partition tree (06) ------------------------------------

    void decode_block(int r, int c, int subSize, int eflags) {
        if (failed) return;
        int bw4 = NUM4_W[subSize], bh4 = NUM4_H[subSize];
        bool has_chroma;
        if (bh4 == 1 && s.sub_y && (r & 1) == 0) has_chroma = false;
        else if (bw4 == 1 && s.sub_x && (c & 1) == 0) has_chroma = false;
        else has_chroma = !s.mono;
        bool AvailU = is_inside(r - 1, c);
        bool AvailL = is_inside(r, c - 1);
        int skctx = (AvailU ? skips[r - 1][c] : 0) + (AvailL ? skips[r][c - 1] : 0);
        int skip = read(row("skip", skctx));
        int am = AvailU ? INTRA_MODE_CTX[y_modes[r - 1][c]] : INTRA_MODE_CTX[DC_PRED];
        int lm = AvailL ? INTRA_MODE_CTX[y_modes[r][c - 1]] : INTRA_MODE_CTX[DC_PRED];
        int y_mode = read(row("y_mode", am, lm));
        int ady = 0, ady2 = 0;
        if (subSize >= BLOCK_8X8 && y_mode >= V_PRED && y_mode <= D247_PRED) {
            ady = read(row("angle_delta", y_mode - V_PRED)) - 3;
        }
        int uv_mode = 0;
        int cflU = 0, cflV = 0;
        if (has_chroma) {
            int pres = get_plane_residual_size(subSize, 1, s.sub_x, s.sub_y);
            if ((h.lossless && pres == BLOCK_4X4) ||
                (!h.lossless && std::max(NUM4_W[subSize], NUM4_H[subSize]) * 4 <= 32)) {
                uv_mode = read(row("uv_cfl", y_mode));
            } else {
                uv_mode = read(row("uv_nocfl", y_mode));
            }
            if (uv_mode == UV_CFL_PRED) read_cfl_alphas(cflU, cflV);
            if (subSize >= BLOCK_8X8 && uv_mode >= V_PRED &&
                uv_mode <= D247_PRED) {
                ady2 = read(row("angle_delta", uv_mode - V_PRED)) - 3;
            }
        }
        std::vector<int> palY, palU, palV;
        bool have_palY = false, have_palUV = false;
        if (h.allow_screen_content && subSize >= BLOCK_8X8 &&
            NUM4_W[subSize] * 4 <= 64 && NUM4_H[subSize] * 4 <= 64) {
            int wl = 0, hl = 0;
            int t = NUM4_W[subSize];
            while (t > 1) { t >>= 1; ++wl; }
            t = NUM4_H[subSize];
            while (t > 1) { t >>= 1; ++hl; }
            int bsizeCtx = wl + hl - 2;
            if (y_mode == DC_PRED) {
                int ctx = (AvailU && pal_sizes[0][r - 1][c] > 0 ? 1 : 0) +
                          (AvailL && pal_sizes[0][r][c - 1] > 0 ? 1 : 0);
                int has = read(row("pal_ymode", bsizeCtx, ctx));
                if (has) {
                    int sz = read(row("pal_y_sz", bsizeCtx)) + 2;
                    palY = read_pal_plane_colors(0, r, c, sz, AvailL);
                    have_palY = true;
                }
            }
            if (has_chroma && uv_mode == DC_PRED) {
                int ctx = have_palY ? 1 : 0;
                int has = read(row("pal_uvmode", ctx));
                if (has) {
                    int sz = read(row("pal_uv_sz", bsizeCtx)) + 2;
                    read_palette_uv(r, c, sz, AvailL, palU, palV);
                    have_palUV = true;
                }
            }
        }
        int use_fi = 0, fi_mode = 0;
        if (s.enable_filter_intra && y_mode == DC_PRED && !have_palY &&
            std::max(NUM4_W[subSize], NUM4_H[subSize]) * 4 <= 32) {
            use_fi = read(row("fi", subSize));
            if (use_fi) fi_mode = read(row("fi_mode"));
        }
        palYon = palUVon = false;
        palR = r;
        palC = c;
        if (have_palY) {
            this->palY = palY;
            palYmap = palette_tokens(palY, s.sub_x, s.sub_y, r, c, bw4, bh4, false);
            palYon = true;
        }
        if (have_palUV) {
            this->palU = palU;
            this->palV = palV;
            palUVmap = palette_tokens(palU, s.sub_x, s.sub_y, r, c, bw4, bh4, true);
            palUVon = true;
        }
        for (int yy = 0; yy < bh4; ++yy) {
            for (int xx = 0; xx < bw4; ++xx) {
                if (r + yy < mi_rows && c + xx < mi_cols) {
                    pal_sizes[0][r + yy][c + xx] = have_palY ? (int)palY.size() : 0;
                    pal_colors[0][r + yy][c + xx] = palY;
                    if (has_chroma) {
                        pal_sizes[1][r + yy][c + xx] =
                            have_palUV ? (int)palU.size() : 0;
                        pal_colors[1][r + yy][c + xx] = palU;
                    }
                }
            }
        }
        int TxSize = read_tx_size(subSize, AvailU, AvailL, r, c, skip);
        if (skip) {
            for (int plane = 0; plane < 1 + 2 * has_chroma; ++plane) {
                int subX = plane ? s.sub_x : 0;
                int subY = plane ? s.sub_y : 0;
                int x4 = c >> subX;
                int y4 = r >> subY;
                for (int k = 0; k < (bw4 >> subX); ++k)
                    if (x4 + k < (int)above_level[plane].size()) {
                        above_level[plane][x4 + k] = 0;
                        above_dc[plane][x4 + k] = 0;
                    }
                for (int k = 0; k < (bh4 >> subY); ++k)
                    if (y4 + k < (int)left_level[plane].size()) {
                        left_level[plane][y4 + k] = 0;
                        left_dc[plane][y4 + k] = 0;
                    }
            }
        }
        for (int y = 0; y < bh4; ++y) {
            for (int x = 0; x < bw4; ++x) {
                if (r + y < mi_rows && c + x < mi_cols) {
                    mi_sizes[r + y][c + x] = subSize;
                    skips[r + y][c + x] = skip;
                    y_modes[r + y][c + x] = (uint8_t)y_mode;
                    uv_modes[r + y][c + x] = (uint8_t)uv_mode;
                }
            }
        }
        if (!skip) {
            residual(r, c, subSize, TxSize, y_mode, uv_mode, use_fi, fi_mode,
                     ady, ady2, cflU, cflV, eflags);
        } else {
            for (int plane = 0; plane < 1 + 2 * has_chroma; ++plane) {
                int subX = plane ? s.sub_x : 0;
                int subY = plane ? s.sub_y : 0;
                int x4 = c >> subX;
                int y4 = r >> subY;
                int w4 = bw4 >> subX;
                int h4 = bh4 >> subY;
                std::vector<std::vector<int>>& rec = recs[plane];
                int mode = plane == 0 ? y_mode : uv_mode;
                int ady_p = plane == 0 ? ady : ady2;
                std::vector<std::vector<int>> pred;
                bool have_pal = pal_pred(plane, x4, y4, w4, h4, pred);
                if (!have_pal) {
                    bool haveAR, haveBL;
                    tx_edge_flags(plane, eflags, c, r, bw4, bh4, 0, 0, w4, h4,
                                  haveAR, haveBL);
                    pred = predict_block(plane, x4, y4, w4, h4, rec, mode,
                                         use_fi, fi_mode, ady_p, haveAR, haveBL,
                                         c, r);
                }
                if (plane > 0 && mode == UV_CFL_PRED) {
                    int alpha = plane == 1 ? cflU : cflV;
                    std::vector<std::vector<int>> L(h4 * 4,
                                                    std::vector<int>(w4 * 4));
                    int64_t total = 0;
                    for (int i = 0; i < h4 * 4; ++i) {
                        int lumaY = std::min((y4 * 4 + i) << s.sub_y,
                                             (((y4 + h4) * 4) << s.sub_y) - (1 << s.sub_y));
                        for (int j = 0; j < w4 * 4; ++j) {
                            int lumaX = std::min((x4 * 4 + j) << s.sub_x,
                                                 (((x4 + w4) * 4) << s.sub_x) - (1 << s.sub_x));
                            int t = 0;
                            for (int dy = 0; dy < s.sub_y + 1; ++dy)
                                for (int dx = 0; dx < s.sub_x + 1; ++dx)
                                    t += recs[0][lumaY + dy][lumaX + dx];
                            int v = t << (3 - s.sub_x - s.sub_y);
                            L[i][j] = v;
                            total += v;
                        }
                    }
                    int area = (w4 * 4) * (h4 * 4);
                    int shift = 0;
                    while ((1 << shift) < area) ++shift;
                    int64_t lumaAvg = round2s(total, shift);
                    for (int i = 0; i < h4 * 4; ++i)
                        for (int j = 0; j < w4 * 4; ++j)
                            pred[i][j] =
                                clip1(pred[i][j] + round2s_signed(int64_t(alpha) *
                                                               (L[i][j] - lumaAvg),
                                                           6),
                                      s.bit_depth);
                }
                for (int i = 0; i < h4 * 4; ++i)
                    for (int j = 0; j < w4 * 4; ++j)
                        rec[y4 * 4 + i][x4 * 4 + j] = pred[i][j];
            }
        }
    }

    std::array<uint16_t, 3> split_or_cdf_buf{};
    std::span<uint16_t> split_or_cdf(std::span<uint16_t> part_cdf, int bSize,
                                     bool horz) {
        int p[6];
        int n = 0;
        if (horz) {
            p[n++] = PARTITION_VERT;
            p[n++] = PARTITION_SPLIT;
            p[n++] = PARTITION_HORZ_A;
            p[n++] = PARTITION_VERT_A;
            p[n++] = PARTITION_VERT_B;
            if (bSize != BLOCK_128X128) p[n++] = PARTITION_VERT_4;
        } else {
            p[n++] = PARTITION_HORZ;
            p[n++] = PARTITION_SPLIT;
            p[n++] = PARTITION_HORZ_A;
            p[n++] = PARTITION_HORZ_B;
            p[n++] = PARTITION_VERT_A;
            if (bSize != BLOCK_128X128) p[n++] = PARTITION_HORZ_4;
        }
        int psum = 0;
        for (int i = 0; i < n; ++i) {
            int k = p[i];
            psum += k > 0 ? (part_cdf[k] - part_cdf[k - 1]) : part_cdf[k];
        }
        split_or_cdf_buf[0] = (uint16_t)((1 << 15) - psum);
        split_or_cdf_buf[1] = 1 << 15;
        split_or_cdf_buf[2] = 0;
        return {split_or_cdf_buf.data(), 3};
    }

    // Superblock-relative partition gating (dav1d decode_sb): the
    // split tests compare the 64x64 (or 128x128) superblock origin
    // against the frame size in 8x8 units, never the frame's MI grid.
    // When neither split fits at this level the walk descends one
    // level without reading a symbol; when only one fits, a single
    // gathered bool chooses SPLIT vs the corresponding half.
    // Walk one superblock (dav1d decode_sb): sr/sc is its origin in
    // 4px cells; have_h/have_v are recomputed per level from the
    // frame size, and carried into the partition step for its level.
    void decode_partition_sb(int r, int c, int bSize, int sr, int sc,
                             int eflags) {
        if (failed) return;
        // dav1d counts in 4px cells from the superblock origin:
        // hsz = (sb size in 4px cells) >> (level + 1), bw = ceil(w/4).
        // The origin is the 64x64 (128x128) superblock containing the
        // block, so a block on the frame's right/bottom edge still
        // descends silently instead of reading a gathered bool.
        int hsz = NUM4_W[bSize] >> 1;  // half size in 4px units
        bool have_h = mi_cols > c + hsz;
        bool have_v = mi_rows > r + hsz;
        if (!have_h && !have_v) {
            int sub = partition_subsize(PARTITION_SPLIT, bSize);
            if (bSize == BLOCK_8X8) {
                decode_block(r, c, sub, EF_ALL);
            } else {
                decode_partition_sb(r, c, sub, sr, sc,
                                    edge_split_child(eflags, 0));
            }
            return;
        }
        decode_partition(r, c, bSize, have_h, have_v, sr, sc, eflags);
    }

    void decode_partition(int r, int c, int bSize, bool sb_have_h,
                          bool sb_have_v, int sr, int sc, int eflags) {
        if (failed) return;
        if (r >= mi_rows || c >= mi_cols) return;
        bool AvailU = is_inside(r - 1, c);
        bool AvailL = is_inside(r, c - 1);
        int num4x4 = NUM4_W[bSize];
        int half = num4x4 >> 1;
        int quarter = half >> 1;
        bool hasRows = sb_have_v;
        bool hasCols = sb_have_h;
        int part;
        if (bSize < BLOCK_8X8) {
            part = PARTITION_NONE;
        } else {
            int bsl = MI_WL[bSize];
            bool above = AvailU && (MI_WL[mi_sizes[r - 1][c]] < bsl);
            bool left = AvailL && (MI_HL[mi_sizes[r][c - 1]] < bsl);
            int pctx = (left ? 1 : 0) * 2 + (above ? 1 : 0);
            const char* nm = bsl == 1   ? "part_w8"
                             : bsl == 2 ? "part_w16"
                             : bsl == 3 ? "part_w32"
                             : bsl == 4 ? "part_w64"
                                        : "part_w128";
            if (hasRows && hasCols) {
                int nsym[6] = {0, 4, 10, 10, 10, 8};
                part = read(row(nm, pctx));
                if (part >= nsym[bsl]) {
                    failed = true;
                    return;
                }
            } else if (hasCols) {
                std::span<uint16_t> part_cdf = row(nm, pctx);
                int v = read(split_or_cdf(part_cdf, bSize, true));
                part = v ? PARTITION_SPLIT : PARTITION_HORZ;
            } else if (hasRows) {
                std::span<uint16_t> part_cdf = row(nm, pctx);
                int v = read(split_or_cdf(part_cdf, bSize, false));
                part = v ? PARTITION_SPLIT : PARTITION_VERT;
            } else {
                part = PARTITION_SPLIT;
            }
        }
        int subSize = partition_subsize(part, bSize);
        int splitSize = partition_subsize(PARTITION_SPLIT, bSize);
        EdgeNodeInfo en = edge_node_info(eflags, bSize);
        switch (part) {
            case PARTITION_NONE:
                decode_block(r, c, subSize, eflags);
                break;
            case PARTITION_HORZ:
                decode_block(r, c, subSize, en.h0);
                if (hasRows) decode_block(r + half, c, subSize, en.h1);
                break;
            case PARTITION_VERT:
                decode_block(r, c, subSize, en.v0);
                if (hasCols) decode_block(r, c + half, subSize, en.v1);
                break;
            case PARTITION_SPLIT:
                if (bSize == BLOCK_8X8) {
                    decode_block(r, c, subSize, EF_ALL);
                    decode_block(r, c + half, subSize, en.split[0]);
                    decode_block(r + half, c, subSize, en.split[1]);
                    decode_block(r + half, c + half, subSize, en.split[2]);
                } else {
                    // hasRows/hasCols say which children exist inside
                    // the superblock; a missing child is off-frame.
                    if (hasRows && hasCols) {
                        decode_partition_sb(r, c, subSize, sr, sc,
                                            edge_split_child(eflags, 0));
                        decode_partition_sb(r, c + half, subSize, sr, sc,
                                            edge_split_child(eflags, 1));
                        decode_partition_sb(r + half, c, subSize, sr, sc,
                                            edge_split_child(eflags, 2));
                        decode_partition_sb(r + half, c + half, subSize, sr, sc,
                                            edge_split_child(eflags, 3));
                    } else if (hasCols) {
                        decode_partition_sb(r, c, subSize, sr, sc,
                                            edge_split_child(eflags, 0));
                        decode_partition_sb(r, c + half, subSize, sr, sc,
                                            edge_split_child(eflags, 1));
                    } else {
                        decode_partition_sb(r, c, subSize, sr, sc,
                                            edge_split_child(eflags, 0));
                        decode_partition_sb(r + half, c, subSize, sr, sc,
                                            edge_split_child(eflags, 2));
                    }
                }
                break;
            case PARTITION_HORZ_A:
                decode_block(r, c, splitSize, EF_ALL);
                decode_block(r, c + half, splitSize, en.v1);
                decode_block(r + half, c, subSize, en.h1);
                break;
            case PARTITION_HORZ_B:
                decode_block(r, c, subSize, en.h0);
                decode_block(r + half, c, splitSize, en.v0);
                decode_block(r + half, c + half, splitSize, 0);
                break;
            case PARTITION_VERT_A:
                decode_block(r, c, splitSize, EF_ALL);
                decode_block(r + half, c, splitSize, en.h1);
                decode_block(r, c + half, subSize, en.v1);
                break;
            case PARTITION_VERT_B:
                decode_block(r, c, subSize, en.v0);
                decode_block(r, c + half, splitSize, en.h0);
                decode_block(r + half, c + half, splitSize, 0);
                break;
            case PARTITION_HORZ_4: {
                int fl[4] = {en.h0, en.h4, EF_ALL_BL, en.h1};
                for (int i = 0; i < 4; ++i)
                    if (r + quarter * i < mi_rows)
                        decode_block(r + quarter * i, c, subSize, fl[i]);
                break;
            }
            default: {
                int fl[4] = {en.v0, en.v4, EF_ALL_TR, en.v1};
                for (int i = 0; i < 4; ++i)
                    if (c + quarter * i < mi_cols)
                        decode_block(r, c + quarter * i, subSize, fl[i]);
                break;
            }
        }
    }

    // Run the partition tree and return the RGBA picture.
    bool run(std::vector<uint8_t>& rgba, std::string& error) {
        // Walk superblocks left-to-right, top-to-bottom (dav1d tile_sbrow).
        {
            int sb4 = s.use_128 ? 32 : 16;
            for (int sr2 = 0; sr2 < mi_rows; sr2 += sb4)
                for (int sc2 = 0; sc2 < mi_cols; sc2 += sb4)
                    decode_partition_sb(sr2, sc2,
                                        s.use_128 ? BLOCK_128X128
                                                  : BLOCK_64X64,
                                        sr2, sc2, EF_ALL_TR);
        }
        if (failed || !msac.valid()) {
            error = "malformed AV1 tile data";
            return false;
        }
        if (!msac.finish()) {
            error = "AV1 symbol decoder trailing-bit check failed";
            return false;
        }
        rgba.clear();
        rgba.reserve(size_t(s.w) * s.h * 4);
        for (int i = 0; i < s.h; ++i) {
            for (int j = 0; j < s.w; ++j) {
                int yy = recs[0][i][j];
                int ui = recs[1][i >> s.sub_y][j >> s.sub_x];
                int vi = recs[2][i >> s.sub_y][j >> s.sub_x];
                double rr, gg, bb;
                if (s.color_range) {
                    rr = yy + 1.402 * (vi - 128);
                    bb = yy + 1.772 * (ui - 128);
                    gg = yy - 0.344136 * (ui - 128) - 0.714136 * (vi - 128);
                } else {
                    double yy2 = (yy - 16) * 255.0 / 219.0;
                    double cb = (ui - 128) * 255.0 / 224.0;
                    double cr = (vi - 128) * 255.0 / 224.0;
                    rr = yy2 + 1.402 * cr;
                    bb = yy2 + 1.772 * cb;
                    gg = yy2 - 0.344136 * cb - 0.714136 * cr;
                }
                rgba.push_back((uint8_t)clip1(pyround(rr), 8));
                rgba.push_back((uint8_t)clip1(pyround(gg), 8));
                rgba.push_back((uint8_t)clip1(pyround(bb), 8));
                rgba.push_back(255);
            }
        }
        return true;
    }
};

}  // namespace

bool Av1IntraDecoder::decode_still(const uint8_t* data, size_t size,
                                   Image& out, std::string& error) {
    size_t pos = 0;
    const uint8_t* seq_payload = nullptr;
    size_t seq_size = 0;
    const uint8_t* frame_payload = nullptr;
    size_t frame_size = 0;
    while (pos < size) {
        uint8_t h0 = data[pos++];
        if (h0 & 0x80) {
            error = "obu_forbidden_bit set";
            return false;
        }
        int obu_type = (h0 >> 3) & 15;
        bool ext = (h0 >> 2) & 1;
        bool has_size = (h0 >> 1) & 1;
        if (ext) pos += 1;
        size_t sz = 0;
        if (has_size) {
            for (int k = 0; k < 8; ++k) {
                if (pos >= size) {
                    error = "truncated obu size";
                    return false;
                }
                uint8_t b = data[pos++];
                sz |= size_t(b & 0x7f) << (7 * k);
                if (!(b & 0x80)) break;
            }
        } else {
            sz = size - pos;
        }
        if (pos + sz > size) {
            error = "truncated obu payload";
            return false;
        }
        if (obu_type == 1 && !seq_payload) {
            seq_payload = data + pos;
            seq_size = sz;
        }
        if (obu_type == 6 && !frame_payload) {
            frame_payload = data + pos;
            frame_size = sz;
        }
        pos += sz;
    }
    if (!seq_payload || !frame_payload) {
        error = "still picture needs OBU_SEQUENCE_HEADER and one frame OBU";
        return false;
    }
    Bits sb;
    sb.data = seq_payload;
    sb.size = seq_size;
    Seq s;
    if (!parse_seq(sb, s, error)) return false;
    Bits fb;
    fb.data = frame_payload;
    fb.size = frame_size;
    FH h;
    if (!parse_frame_header(fb, s, h, error)) return false;
    if (h.allow_intrabc) {
        error = "intra block copy is out of scope";
        return false;
    }
    size_t header_bytes = fb.pos / 8;
    FrameDec dec(s, h, frame_payload + header_bytes,
                 frame_size - header_bytes);
    out.width = s.w;
    out.height = s.h;
    return dec.run(out.rgba, error);
}

}  // namespace litebird
