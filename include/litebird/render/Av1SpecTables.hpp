#pragma once

// Generated from the AV1 v1.0.0 Errata 1 normative spec tables. Do not
// edit by hand; regenerate with tools/conformance/gen_cpp_tables.py.
#include <cstddef>
#include <cstdint>

namespace litebird::av1spec {

struct Table {
    const uint16_t* data;
    std::size_t count;
    int dims[6];
    int ndims;
    const uint16_t* at(int i0 = 0, int i1 = 0, int i2 = 0,
                       int i3 = 0, int i4 = 0, int i5 = 0) const;
};

struct QTable {
    const int16_t* data;  // rows x cols, row = 8/10/12-bit
    int rows;
    int cols;
    int at(int row, int col) const { return data[row * cols + col]; }
};

extern const Table t_angle_delta;
extern const Table t_base;
extern const Table t_base_eob;
extern const Table t_base_off_2d;
extern const Table t_br;
extern const Table t_cfl_alpha;
extern const Table t_cfl_sign;
extern const Table t_dc_sign;
extern const Table t_eob_extra;
extern const Table t_eob_pt_1024;
extern const Table t_eob_pt_128;
extern const Table t_eob_pt_16;
extern const Table t_eob_pt_256;
extern const Table t_eob_pt_32;
extern const Table t_eob_pt_512;
extern const Table t_eob_pt_64;
extern const Table t_fi;
extern const Table t_fi_mode;
extern const Table t_filter_taps;
extern const Table t_intra_filter_taps;
extern const Table t_pal_uv_c;
extern const Table t_pal_uv_sz;
extern const Table t_pal_uvmode;
extern const Table t_pal_y_c;
extern const Table t_pal_y_sz;
extern const Table t_pal_ymode;
extern const Table t_part_w128;
extern const Table t_part_w16;
extern const Table t_part_w32;
extern const Table t_part_w64;
extern const Table t_part_w8;
extern const Table t_scan_16x16;
extern const Table t_scan_16x32;
extern const Table t_scan_16x4;
extern const Table t_scan_16x8;
extern const Table t_scan_32x16;
extern const Table t_scan_32x32;
extern const Table t_scan_32x8;
extern const Table t_scan_4x16;
extern const Table t_scan_4x8;
extern const Table t_scan_8x16;
extern const Table t_scan_8x32;
extern const Table t_scan_8x4;
extern const Table t_scan_8x8;
extern const Table t_sig_ref_off;
extern const Table t_skip;
extern const Table t_tx16;
extern const Table t_tx32;
extern const Table t_tx64;
extern const Table t_tx8;
extern const Table t_txb_skip;
extern const Table t_txtp_intra1;
extern const Table t_txtp_intra2;
extern const Table t_uv_cfl;
extern const Table t_uv_nocfl;
extern const Table t_y_mode;

extern const QTable dcQ;
extern const QTable acQ;

}  // namespace litebird::av1spec
