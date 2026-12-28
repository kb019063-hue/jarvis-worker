// Phase 565, finding 565: reduced still-picture frame headers and tile spans.
//
// The uncompressed frame header determines the image extent and tile layout
// before any entropy-coded tile bytes may be consumed. This suite checks both
// the combined OBU_FRAME form and the frame-header/tile-group OBU split.

namespace {

litebird::AvifContainer::Item av1_4x4_black_frame_item() {
    litebird::AvifContainer::Item item;
    item.type = "av01";
    item.has_ispe = true;
    item.width = 4;
    item.height = 4;
    item.has_pixi = true;
    item.bit_depth = {8, 8, 8};
    item.has_av1c = true;
    item.av1c.seq_profile = 0;
    item.av1c.seq_level_idx_0 = 0;
    item.av1c.subsampling_x = true;
    item.av1c.subsampling_y = true;
    item.payload = {
        0x12, 0x00,
        0x0a, 0x05, 0x18, 0x04, 0x7d, 0x81, 0x08,
        0x32, 0x09, 0x10, 0x00, 0x00, 0x00, 0x07, 0xc8, 0x24, 0xc6, 0x62,
    };
    return item;
}

litebird::AvifContainer::Item av1_4097x64_two_tile_item() {
    litebird::AvifContainer::Item item;
    item.type = "av01";
    item.has_ispe = true;
    item.width = 4097;
    item.height = 64;
    item.has_pixi = true;
    item.bit_depth = {8, 8, 8};
    item.has_av1c = true;
    item.av1c.seq_profile = 0;
    item.av1c.seq_level_idx_0 = 4;
    item.av1c.subsampling_x = true;
    item.av1c.subsampling_y = true;
    // Reduced still-picture headers from a 4097x64 libheif AVIF force a
    // two-column tile grid. The two one-byte tile payloads are placeholders:
    // this layer validates tile spans, not the entropy-coded contents.
    item.payload = {
        0x12, 0x00,
        0x0a, 0x07, 0x19, 0x31, 0x60, 0x01, 0xfb, 0x02, 0x10,
        0x32, 0x0b, 0x10, 0x24, 0x00, 0x10, 0x41, 0x04, 0x50,
        0x00, 0x00, 0xc0, 0xae,
    };
    return item;
}

void av1_append_leb128(std::vector<uint8_t>& bytes, size_t value) {
    do {
        uint8_t byte = static_cast<uint8_t>(value & 0x7fu);
        value >>= 7;
        if (value != 0) byte |= 0x80u;
        bytes.push_back(byte);
    } while (value != 0);
}

struct SplitAv1Frame {
    std::vector<uint8_t> payload;
    size_t frame_header_body_offset = 0;
    size_t tile_group_size_offset = 0;
    size_t tile_group_body_offset = 0;
};

SplitAv1Frame av1_split_frame_obu(const litebird::AvifContainer::Item& item,
                                  const litebird::Av1Decoder::Stream& stream) {
    assert(!stream.obus.empty());
    const auto& frame_obu = stream.obus.back();
    assert(frame_obu.type == 6); // OBU_FRAME
    assert(frame_obu.payload_size < 128); // This fixture uses a one-byte LEB128 size.
    assert(frame_obu.payload_offset >= 2);
    const size_t frame_obu_start = frame_obu.payload_offset - 2;
    assert(item.payload[frame_obu_start] == 0x32); // OBU_FRAME, has_size_field=1

    const size_t header_bits = stream.frame.header_bits;
    const size_t header_size = (header_bits + 1u + 7u) / 8u;
    assert(header_size > 0);
    assert(stream.frame.header_bytes <= frame_obu.payload_size);
    std::vector<uint8_t> header(header_size, 0);
    for (size_t bit = 0; bit < header_bits; ++bit) {
        const uint8_t source = item.payload[frame_obu.payload_offset + (bit >> 3u)];
        if (((source >> (7u - static_cast<unsigned>(bit & 7u))) & 1u) != 0) {
            header[bit >> 3u] |= static_cast<uint8_t>(1u << (7u - (bit & 7u)));
        }
    }
    header[header_bits >> 3u] |= static_cast<uint8_t>(1u << (7u - (header_bits & 7u)));

    const size_t tile_offset = frame_obu.payload_offset + stream.frame.header_bytes;
    const size_t tile_size = frame_obu.payload_size - stream.frame.header_bytes;
    assert(tile_size > 0);
    SplitAv1Frame split;
    split.payload.assign(item.payload.begin(), item.payload.begin() + frame_obu_start);
    split.payload.push_back(0x1au); // OBU_FRAME_HEADER with a size field.
    av1_append_leb128(split.payload, header.size());
    split.frame_header_body_offset = split.payload.size();
    split.payload.insert(split.payload.end(), header.begin(), header.end());
    split.payload.push_back(0x22u); // OBU_TILE_GROUP with a size field.
    split.tile_group_size_offset = split.payload.size();
    av1_append_leb128(split.payload, tile_size);
    split.tile_group_body_offset = split.payload.size();
    split.payload.insert(split.payload.end(), item.payload.begin() + tile_offset,
                         item.payload.begin() + tile_offset + tile_size);
    return split;
}

} // namespace

TEST(av1_reduced_frame_header_and_tile_group_bounds_are_inspected) {
    auto item = av1_4x4_black_frame_item();
    litebird::Av1Decoder::Stream combined;
    std::string error;
    assert(litebird::Av1Decoder::inspect(item, combined, error) == litebird::Av1Decoder::Status::Ok);
    assert(error.empty());
    assert(combined.frame.parsed);
    assert(!combined.frame.disable_cdf_update);
    assert(!combined.frame.segmentation_enabled);
    assert(combined.frame.upscaled_width == 4 && combined.frame.frame_height == 4);
    assert(combined.frame.frame_width == 4);
    assert(combined.frame.render_width == 4 && combined.frame.render_height == 4);
    assert(combined.frame.header_bits > 0 && combined.frame.header_bytes > 0);
    assert(combined.frame.tile_cols == 1 && combined.frame.tile_rows == 1);
    assert(combined.frame.tile_group_count == 1);
    assert(combined.tiles.size() == 1);
    assert(combined.tiles[0].index == 0 && combined.tiles[0].payload_size > 0);
    assert(combined.tiles[0].payload_offset + combined.tiles[0].payload_size <= item.payload.size());
    assert(combined.frame.tile_data_bytes == combined.tiles[0].payload_size);

    // The inspected tile span can initialize tile-local entropy/CDF state.
    // For this tightly gated 4x4 lossless frame, consume the first block's
    // skip and keyframe luma-mode symbols, optional filter-intra syntax,
    // txb_skip, and its full 4x4 luma coefficient block. Later tile syntax,
    // neighbor contexts, dequantization, and pixel reconstruction remain
    // unsupported.
    litebird::Av1TileEntropyDecoder tile_entropy;
    assert(tile_entropy.reset_from_tile(item, combined.frame, combined.tiles[0]));
    assert(tile_entropy.valid());
    auto unsupported_prefix_frame = combined.frame;
    unsupported_prefix_frame.segmentation_enabled = true;
    litebird::Av1TileEntropyDecoder::Intra4x4BlockPrefix block_prefix;
    block_prefix.skip = 99;
    block_prefix.y_mode = 99;
    assert(tile_entropy.decode_4x4_intra_block_prefix(
               combined.sequence, unsupported_prefix_frame, block_prefix) ==
           litebird::Av1TileEntropyDecoder::PrefixStatus::Unsupported);
    assert(tile_entropy.valid()); // unsupported syntax did not consume the tile
    unsupported_prefix_frame = combined.frame;
    unsupported_prefix_frame.all_lossless = false;
    assert(tile_entropy.decode_4x4_intra_block_prefix(
               combined.sequence, unsupported_prefix_frame, block_prefix) ==
           litebird::Av1TileEntropyDecoder::PrefixStatus::Unsupported);
    assert(tile_entropy.valid());
    assert(block_prefix.skip == 99 && block_prefix.y_mode == 99);
    assert(tile_entropy.decode_4x4_intra_block_prefix(
               combined.sequence, combined.frame, block_prefix) ==
           litebird::Av1TileEntropyDecoder::PrefixStatus::Decoded);
    assert(block_prefix.skip == 0);
    assert(block_prefix.y_mode == 0); // DC_PRED
    assert(block_prefix.use_filter_intra == 0);
    assert(block_prefix.filter_intra_mode == 0);
    assert(block_prefix.txb_skip_present);
    assert(block_prefix.txb_all_zero == 0);
    std::array<int32_t, 16> coefficients{};
    assert(tile_entropy.decode_4x4_luma_txb(coefficients) ==
           litebird::Av1TileEntropyDecoder::CoefficientStatus::Decoded);
    assert(coefficients ==
           (std::array<int32_t, 16>{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    // EOB=1, base level 1, positive DC sign; all scan positions beyond the
    // EOB stay zero. A second call is refused without touching its output.
    std::array<int32_t, 16> repeated{};
    repeated.fill(123);
    assert(tile_entropy.decode_4x4_luma_txb(repeated) ==
           litebird::Av1TileEntropyDecoder::CoefficientStatus::InvalidState);
    assert(repeated[0] == 123);
    assert(tile_entropy.decode_4x4_intra_block_prefix(
               combined.sequence, combined.frame, block_prefix) ==
           litebird::Av1TileEntropyDecoder::PrefixStatus::InvalidState);
    assert(tile_entropy.valid());

    auto cdf_updates_disabled_item = item;
    const auto& combined_frame_obu = combined.obus.back();
    assert(combined_frame_obu.type == 6 && combined_frame_obu.payload_size > 0);
    cdf_updates_disabled_item.payload[combined_frame_obu.payload_offset] |= 0x80u;
    litebird::Av1Decoder::Stream cdf_updates_disabled_stream;
    assert(litebird::Av1Decoder::inspect(cdf_updates_disabled_item,
                                        cdf_updates_disabled_stream, error) ==
           litebird::Av1Decoder::Status::Ok);
    assert(cdf_updates_disabled_stream.frame.disable_cdf_update);
    litebird::Av1TileEntropyDecoder cdf_updates_disabled_tile;
    assert(cdf_updates_disabled_tile.reset_from_tile(
        cdf_updates_disabled_item, cdf_updates_disabled_stream.frame,
        cdf_updates_disabled_stream.tiles[0]));
    litebird::Av1TileEntropyDecoder::Intra4x4BlockPrefix disabled_prefix;
    assert(cdf_updates_disabled_tile.decode_4x4_intra_block_prefix(
               cdf_updates_disabled_stream.sequence,
               cdf_updates_disabled_stream.frame, disabled_prefix) ==
           litebird::Av1TileEntropyDecoder::PrefixStatus::Decoded);
    assert(disabled_prefix.skip == block_prefix.skip &&
           disabled_prefix.y_mode == block_prefix.y_mode &&
           disabled_prefix.use_filter_intra == block_prefix.use_filter_intra &&
           disabled_prefix.filter_intra_mode == block_prefix.filter_intra_mode &&
           disabled_prefix.txb_skip_present == block_prefix.txb_skip_present &&
           disabled_prefix.txb_all_zero == block_prefix.txb_all_zero);
    std::array<int32_t, 16> disabled_coefficients{};
    assert(cdf_updates_disabled_tile.decode_4x4_luma_txb(disabled_coefficients) ==
           litebird::Av1TileEntropyDecoder::CoefficientStatus::Decoded);
    assert(disabled_coefficients == coefficients);

    // Deterministic single-byte changes within the same tile form focused
    // arithmetic vectors for the coefficient branches: EOB groups and their
    // extra bits, base-range continuations, the exp-Golomb suffix, the DC and
    // AC sign alphabets, and zeros below the EOB.
    const auto decode_variant = [&](std::size_t tile_byte, uint8_t byte) {
        auto variant = item;
        variant.payload[combined.tiles[0].payload_offset + tile_byte] = byte;
        litebird::Av1TileEntropyDecoder variant_tile;
        assert(variant_tile.reset_from_tile(variant, combined.frame,
                                            combined.tiles[0]));
        litebird::Av1TileEntropyDecoder::Intra4x4BlockPrefix variant_prefix;
        assert(variant_tile.decode_4x4_intra_block_prefix(
                   combined.sequence, combined.frame, variant_prefix) ==
               litebird::Av1TileEntropyDecoder::PrefixStatus::Decoded);
        std::array<int32_t, 16> variant_coefficients{};
        assert(variant_tile.decode_4x4_luma_txb(variant_coefficients) ==
               litebird::Av1TileEntropyDecoder::CoefficientStatus::Decoded);
        return variant_coefficients;
    };

    // Base-range continuations on the single EOB coefficient: level 9 = 3 + 6.
    assert(decode_variant(0, 0x12) ==
           (std::array<int32_t, 16>{9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    // Negative DC sign with a base level of 2.
    assert(decode_variant(0, 0x39) ==
           (std::array<int32_t, 16>{-2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    // The former multi-position-EOB refusal now decodes: an EOB at scan
    // index 5 with all lower scan positions zero (raster position 5 only).
    assert(decode_variant(0, 0x01) ==
           (std::array<int32_t, 16>{0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    // Zeros below the EOB at scan indices 1..3 (DC and raster position 4).
    assert(decode_variant(1, 0x9a) ==
           (std::array<int32_t, 16>{2, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    // Level 18 = 15 + golomb(3) on DC: the DC sign precedes the golomb suffix.
    assert(decode_variant(1, 0x77) ==
           (std::array<int32_t, 16>{18, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    // AC golomb suffix at raster position 4 (17 = 15 + golomb(2)), AC sign bit.
    assert(decode_variant(1, 0xce) ==
           (std::array<int32_t, 16>{15, 1, 0, 0, 17, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
    // EOB at scan index 16 uses all three extra bits; signs alternate and
    // raster positions 2, 8 stay zero below the EOB.
    assert(decode_variant(0, 0x2c) ==
           (std::array<int32_t, 16>{14, 5, 0, -6, 2, -4, -1, -3, 0, 1, -1, 2, 1, -1, -1, -6}));

    auto all_zero_item = item;
    all_zero_item.payload[combined.tiles[0].payload_offset] = 0x11;
    litebird::Av1TileEntropyDecoder all_zero_tile;
    assert(all_zero_tile.reset_from_tile(all_zero_item, combined.frame,
                                         combined.tiles[0]));
    litebird::Av1TileEntropyDecoder::Intra4x4BlockPrefix all_zero_prefix;
    assert(all_zero_tile.decode_4x4_intra_block_prefix(
               combined.sequence, combined.frame, all_zero_prefix) ==
           litebird::Av1TileEntropyDecoder::PrefixStatus::Decoded);
    assert(all_zero_prefix.skip == 0 && all_zero_prefix.txb_all_zero == 1);
    std::array<int32_t, 16> all_zero_coefficients{};
    all_zero_coefficients.fill(99);
    assert(all_zero_tile.decode_4x4_luma_txb(all_zero_coefficients) ==
           litebird::Av1TileEntropyDecoder::CoefficientStatus::AllZero);
    assert(all_zero_coefficients ==
           (std::array<int32_t, 16>{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));

    // The same bytes with CDF adaptation disabled take different symbols
    // after the first; both streams are normative and stay pinned.
    auto golomb_item = item;
    golomb_item.payload[combined.tiles[0].payload_offset + 1] = 0x77;
    golomb_item.payload[combined_frame_obu.payload_offset] |= 0x80u;
    litebird::Av1Decoder::Stream golomb_disabled_stream;
    assert(litebird::Av1Decoder::inspect(golomb_item, golomb_disabled_stream,
                                        error) == litebird::Av1Decoder::Status::Ok);
    assert(golomb_disabled_stream.frame.disable_cdf_update);
    litebird::Av1TileEntropyDecoder golomb_disabled_tile;
    assert(golomb_disabled_tile.reset_from_tile(golomb_item,
                                               golomb_disabled_stream.frame,
                                               golomb_disabled_stream.tiles[0]));
    litebird::Av1TileEntropyDecoder::Intra4x4BlockPrefix golomb_disabled_prefix;
    assert(golomb_disabled_tile.decode_4x4_intra_block_prefix(
               golomb_disabled_stream.sequence, golomb_disabled_stream.frame,
               golomb_disabled_prefix) ==
           litebird::Av1TileEntropyDecoder::PrefixStatus::Decoded);
    std::array<int32_t, 16> golomb_disabled_coefficients{};
    assert(golomb_disabled_tile.decode_4x4_luma_txb(
               golomb_disabled_coefficients) ==
           litebird::Av1TileEntropyDecoder::CoefficientStatus::Decoded);
    assert(golomb_disabled_coefficients ==
           (std::array<int32_t, 16>{-13, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));

    // The coefficient decoder resets through the tile entry point and can
    // re-decode the original sample after a full block.
    litebird::Av1TileEntropyDecoder reset_tile;
    assert(reset_tile.reset_from_tile(item, combined.frame, combined.tiles[0]));
    litebird::Av1TileEntropyDecoder::Intra4x4BlockPrefix reset_prefix;
    assert(reset_tile.decode_4x4_intra_block_prefix(combined.sequence,
                                                    combined.frame,
                                                    reset_prefix) ==
           litebird::Av1TileEntropyDecoder::PrefixStatus::Decoded);
    std::array<int32_t, 16> reset_coefficients{};
    assert(reset_tile.decode_4x4_luma_txb(reset_coefficients) ==
           litebird::Av1TileEntropyDecoder::CoefficientStatus::Decoded);
    assert(reset_coefficients == coefficients);

    const auto split = av1_split_frame_obu(item, combined);
    auto split_item = item;
    split_item.payload = split.payload;
    litebird::Av1Decoder::Stream split_stream;
    assert(litebird::Av1Decoder::inspect(split_item, split_stream, error) == litebird::Av1Decoder::Status::Ok);
    assert(error.empty());
    assert(split_stream.frame_obu_count == 1);
    assert(split_stream.frame.parsed);
    assert(split_stream.frame.header_bits == combined.frame.header_bits);
    assert(split_stream.frame.tile_group_count == 1);
    assert(split_stream.tiles.size() == 1);
    assert(split_stream.tiles[0].payload_size == combined.tiles[0].payload_size);
    assert(split_stream.tiles[0].payload_offset == split.tile_group_body_offset);

    auto two_tile_item = av1_4097x64_two_tile_item();
    litebird::Av1Decoder::Stream two_tile_stream;
    assert(litebird::Av1Decoder::inspect(two_tile_item, two_tile_stream, error) ==
           litebird::Av1Decoder::Status::Ok);
    assert(two_tile_stream.frame.tile_cols == 2 && two_tile_stream.frame.tile_rows == 1);
    assert(two_tile_stream.frame.tile_size_bytes == 1);
    assert(two_tile_stream.frame.tile_group_count == 1 && two_tile_stream.tiles.size() == 2);
    assert(two_tile_stream.tiles[0].index == 0 && two_tile_stream.tiles[0].payload_size == 1);
    assert(two_tile_stream.tiles[1].index == 1 && two_tile_stream.tiles[1].payload_size == 1);
    assert(two_tile_stream.frame.tile_data_bytes == 2);

    auto oversized_tile = two_tile_item;
    const size_t tile_size_offset = two_tile_stream.tiles[0].payload_offset - 1u;
    oversized_tile.payload[tile_size_offset] = 0xff;
    assert(litebird::Av1Decoder::inspect(oversized_tile, two_tile_stream, error) ==
           litebird::Av1Decoder::Status::Malformed);
    assert(error.find("tile payload extends") != std::string::npos);

    auto bad_marker = split_item;
    const size_t marker_bit = combined.frame.header_bits;
    const uint8_t marker_mask = static_cast<uint8_t>(1u << (7u - (marker_bit & 7u)));
    bad_marker.payload[split.frame_header_body_offset + (marker_bit >> 3u)] &=
        static_cast<uint8_t>(~marker_mask);
    assert(litebird::Av1Decoder::inspect(bad_marker, split_stream, error) ==
           litebird::Av1Decoder::Status::Malformed);
    assert(error.find("trailing bits") != std::string::npos);

    auto empty_tile_group = split_item;
    empty_tile_group.payload.resize(split.tile_group_body_offset);
    empty_tile_group.payload[split.tile_group_size_offset] = 0;
    assert(litebird::Av1Decoder::inspect(empty_tile_group, split_stream, error) ==
           litebird::Av1Decoder::Status::Malformed);
    assert(error.find("tile-group") != std::string::npos);

    auto wrong_dimensions = item;
    wrong_dimensions.width = 5;
    assert(litebird::Av1Decoder::inspect(wrong_dimensions, split_stream, error) ==
           litebird::Av1Decoder::Status::Malformed);
    assert(error.find("ispe") != std::string::npos);
}
