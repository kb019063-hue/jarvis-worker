// Phase 565, finding 565: tile-bounded, context-selected AV1 symbols.
//
// This verifies the bridge from tile data through the arithmetic reader to
// normative, tile-local CDFs. It does not parse the remaining tile syntax or
// reconstruct samples.
TEST(av1_tile_entropy_decoder_uses_default_cdfs_and_frame_update_flag) {
    using namespace litebird;

    // Independently checked with libaom's od_ec_decode_cdf_q15: Default_Y_Mode_Cdf[0]
    // maps this byte to symbol 3. The wrapper must select the same row by
    // Size_Group[BLOCK_4X4] and validate the symbol-decoder exit bits.
    const uint8_t default_y_mode_vector[] = {0xbf};
    AvifContainer::Item item;
    item.payload.assign(default_y_mode_vector,
                        default_y_mode_vector + sizeof(default_y_mode_vector));
    Av1Decoder::FrameHeader frame;
    frame.parsed = true;
    frame.tile_cols = 1;
    frame.tile_rows = 1;
    Av1Decoder::Tile tile_span;
    tile_span.index = 0;
    tile_span.payload_offset = 0;
    tile_span.payload_size = sizeof(default_y_mode_vector);

    Av1TileEntropyDecoder tile;
    uint8_t mode = 99;
    assert(!tile.valid());
    assert(tile.reset_from_tile(item, frame, tile_span));
    assert(tile.valid());
    assert(tile.read_y_mode(0, mode));
    assert(mode == 3);
    assert(tile.finish());
    assert(tile.finish()); // successful tile exit is idempotent
    assert(tile.valid());

    // The reduced frame header's disable_cdf_update flag suppresses only the
    // adaptive update; the same bounded tile span still decodes its symbol.
    frame.disable_cdf_update = true;
    assert(tile.reset_from_tile(item, frame, tile_span));
    assert(tile.read_y_mode(0, mode));
    assert(mode == 3 && tile.finish());

    // Reset creates fresh default state and reinitializes the bounded symbol
    // decoder after either a successful finish or an invalid CDF selection.
    assert(tile.reset(default_y_mode_vector));
    assert(!tile.read_y_mode(22, mode)); // not a valid BLOCK_SIZES index
    assert(!tile.valid());
    assert(tile.reset(default_y_mode_vector, true));
    assert(tile.read_y_mode(0, mode) && mode == 3);
    assert(tile.finish());

    // Tile offsets are checked against the item before a span is formed.
    auto invalid_tile_span = tile_span;
    invalid_tile_span.payload_offset = item.payload.size() + 1;
    assert(!tile.reset_from_tile(item, frame, invalid_tile_span));
    assert(!tile.valid());

    // An unusable tile span is rejected, and no symbol can be read before a
    // successful reset.
    assert(!tile.reset(std::span<const uint8_t>{}));
    assert(!tile.valid());
    assert(!tile.read_y_mode(0, mode));
}
