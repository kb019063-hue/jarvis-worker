#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace litebird {

/// Mutable tile-local copies of the AV1 default CDFs used by the intra-frame
/// block/mode path and the 4x4 luma transform-block coefficient path. The
/// values come from the normative AV1 v1.0.0 Errata 1 §10 tables; each returned
/// span includes its trailing adaptation counter and can be passed to
/// Av1EntropyDecoder::read_symbol(). Use a distinct context for each tile.
/// Coefficient tables cover q-context 0 (base_q_idx <= 20, hence lossless),
/// txSzCtx 0 (TX_4X4), luma, and every context the 4x4 2D coefficient scan
/// can reach.
class Av1CdfContext {
public:
    /// Create fresh mutable tile-local state from the normative defaults.
    static Av1CdfContext from_defaults();

    /// Map a y_mode value (the spec's INTRA_MODES index) to its context.
    static bool intra_mode_context(unsigned mode, unsigned& context);
    /// Map a BLOCK_SIZES index (0..21) to the spec's Size_Group value.
    static bool block_size_group(unsigned block_size, unsigned& group);
    /// Apply the spec's uv_mode rule for whether CFL is in the alphabet.
    static bool uv_cfl_allowed(bool lossless, bool plane_residual_is_4x4,
                               unsigned max_luma_block_dimension);
    /// Compute partition ctx from a square block width in pixels and neighbor
    /// width/height log2 values measured in 4x4 units.
    static bool partition_context(unsigned block_width,
                                  bool above_available, unsigned above_width_log2,
                                  bool left_available, unsigned left_height_log2,
                                  unsigned& context);
    /// Skip ctx is the count of available neighbors whose skip flag is set.
    static unsigned skip_context(bool above_available, bool above_skip,
                                 bool left_available, bool left_skip);

    /// `block_width` is one of 8, 16, 32, 64, or 128 pixels; context is 0..3.
    std::span<uint16_t> partition(unsigned block_width, unsigned context);
    std::span<uint16_t> partition_for_block(unsigned block_width,
                                            bool above_available, unsigned above_width_log2,
                                            bool left_available, unsigned left_height_log2);
    std::span<uint16_t> skip(unsigned context);
    std::span<uint16_t> skip_for_neighbors(bool above_available, bool above_skip,
                                           bool left_available, bool left_skip);
    std::span<uint16_t> intra_frame_y_mode(unsigned above_context, unsigned left_context);
    std::span<uint16_t> intra_frame_y_mode_for_neighbors(bool above_available,
                                                         unsigned above_mode,
                                                         bool left_available,
                                                         unsigned left_mode);
    std::span<uint16_t> y_mode(unsigned block_size_group);
    std::span<uint16_t> y_mode_for_block_size(unsigned block_size);
    std::span<uint16_t> uv_mode(bool cfl_allowed, unsigned luma_mode);
    std::span<uint16_t> uv_mode_for_block(bool lossless, bool plane_residual_is_4x4,
                                          unsigned max_luma_block_dimension,
                                          unsigned luma_mode);
    std::span<uint16_t> angle_delta(unsigned directional_mode);
    /// Select angle_delta_y/uv CDF from the AV1 intra-mode value (V_PRED..D67_PRED).
    std::span<uint16_t> angle_delta_for_mode(unsigned intra_mode);
    std::span<uint16_t> intrabc();
    /// Select by maxTxDepth's corresponding square transform size: 8, 16, 32, or 64.
    std::span<uint16_t> tx_size(unsigned max_transform_size, unsigned context);
    std::span<uint16_t> filter_intra_mode();
    /// `block_size` is the zero-based AV1 BLOCK_SIZES index, not pixels.
    std::span<uint16_t> filter_intra(unsigned block_size);
    /// CDF indices are q-context 0..3, square tx-size index 0..4, context 0..12.
    std::span<uint16_t> txb_skip(unsigned q_context, unsigned tx_size,
                                 unsigned context);

    /// q-context 0, luma, 4x4 2D-transform EOB-point alphabet.
    std::span<uint16_t> eob_pt_16_luma_2d();
    /// EOB-extra context 0..2 (eobPt 3..5) for q-context 0, 4x4 luma.
    std::span<uint16_t> eob_extra_4x4_luma(unsigned context);
    /// EOB coefficient context 0..3 for q-context 0, 4x4 luma.
    std::span<uint16_t> coeff_base_eob_4x4_luma(unsigned context);
    /// Coefficient-base 2D nz-map context 0..25 for q-context 0, 4x4 luma.
    std::span<uint16_t> coeff_base_4x4_luma(unsigned context);
    /// Coefficient base-range context 0..20 for q-context 0, 4x4 luma.
    std::span<uint16_t> coeff_br_4x4_luma(unsigned context);
    /// DC sign context 0..2 for q-context 0, luma.
    std::span<uint16_t> dc_sign_luma(unsigned context);

    /// Palette (spec 10:1755-1920). bsizeCtx = Mi_WL + Mi_HL - 2 for the
    /// 8x8..64x64 palette-eligible sizes; color_context is 0..4 from
    /// palette_color_context(); size_minus_2 selects the palette size 2..8.
    std::span<uint16_t> pal_y_mode(unsigned bsize_ctx, unsigned context);
    std::span<uint16_t> pal_uv_mode(unsigned context);
    std::span<uint16_t> pal_y_size(unsigned bsize_ctx);
    std::span<uint16_t> pal_uv_size(unsigned bsize_ctx);
    std::span<uint16_t> pal_y_color(unsigned size_minus_2, unsigned color_context);
    std::span<uint16_t> pal_uv_color(unsigned size_minus_2, unsigned color_context);
    /// 10 Palette_Color_Context: score -> symbol context 0..4 (false when the
    /// score has no context).
    static bool palette_color_context(unsigned score, unsigned& context);
    /// 10 Color_Weight: { 1, 2, 2 } for Y, U, V.
    static unsigned palette_color_multiplier(unsigned plane);

private:
    Av1CdfContext() = default;

    std::array<uint16_t, 4 * 5> partition_w8_{};
    std::array<uint16_t, 4 * 11> partition_w16_{};
    std::array<uint16_t, 4 * 11> partition_w32_{};
    std::array<uint16_t, 4 * 11> partition_w64_{};
    std::array<uint16_t, 4 * 9> partition_w128_{};
    std::array<uint16_t, 3 * 3> skip_{};
    std::array<uint16_t, 5 * 5 * 14> intra_frame_y_mode_{};
    std::array<uint16_t, 4 * 14> y_mode_{};
    std::array<uint16_t, 13 * 14> uv_mode_cfl_not_allowed_{};
    std::array<uint16_t, 13 * 15> uv_mode_cfl_allowed_{};
    std::array<uint16_t, 8 * 8> angle_delta_{};
    std::array<uint16_t, 3> intrabc_{};
    std::array<uint16_t, 3 * 3> tx_8x8_{};
    std::array<uint16_t, 3 * 4> tx_16x16_{};
    std::array<uint16_t, 3 * 4> tx_32x32_{};
    std::array<uint16_t, 3 * 4> tx_64x64_{};
    std::array<uint16_t, 6> filter_intra_mode_{};
    std::array<uint16_t, 22 * 3> filter_intra_{};
    std::array<uint16_t, 4 * 5 * 13 * 3> txb_skip_{};
    std::array<uint16_t, 6> eob_pt_16_luma_2d_{};
    std::array<uint16_t, 3 * 3> eob_extra_4x4_luma_{};
    std::array<uint16_t, 4 * 4> coeff_base_eob_4x4_luma_{};
    std::array<uint16_t, 26 * 5> coeff_base_4x4_luma_{};
    std::array<uint16_t, 21 * 5> coeff_br_4x4_luma_{};
    std::array<uint16_t, 3 * 3> dc_sign_luma_{};
    std::array<uint16_t, 63> pal_y_mode_{};
    std::array<uint16_t, 6> pal_uv_mode_{};
    std::array<uint16_t, 56> pal_y_size_{};
    std::array<uint16_t, 56> pal_uv_size_{};
    std::array<uint16_t, 210> pal_y_color_{};
    std::array<uint16_t, 210> pal_uv_color_{};
};

} // namespace litebird
