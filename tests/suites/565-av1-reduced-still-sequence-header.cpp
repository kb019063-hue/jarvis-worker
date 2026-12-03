// Phase 565, finding 565: the first AV1 still-image syntax layer.
//
// This is a parser milestone, not a pixel-decoding test. It holds the low-
// overhead OBU walker and reduced Profile 0 sequence-header parser to their
// agreement with an AVIF item's ispe, pixi and av1C properties. Frame-header
// syntax, tile entropy decoding and pixels remain open.

namespace {

litebird::AvifContainer::Item av1_4x4_black_item() {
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
    item.av1c.high_bitdepth = false;
    item.av1c.twelve_bit = false;
    item.av1c.monochrome = false;
    item.av1c.subsampling_x = true;
    item.av1c.subsampling_y = true;
    item.av1c.chroma_sample_position = 0;

    // The AV1 item bytes from solid_black_4x4 in the checked-in AVIF corpus:
    // temporal delimiter, reduced still-picture sequence header, one frame.
    item.payload = {
        0x12, 0x00,
        0x0a, 0x05, 0x18, 0x04, 0x7d, 0x81, 0x08,
        0x32, 0x09, 0x10, 0x00, 0x00, 0x00, 0x07, 0xc8, 0x24, 0xc6, 0x62,
    };
    return item;
}

} // namespace

TEST(av1_reduced_still_sequence_header_is_bounded_and_agrees_with_avif) {
    auto item = av1_4x4_black_item();
    litebird::Av1Decoder::Stream stream;
    std::string error;
    assert(litebird::Av1Decoder::inspect(item, stream, error) == litebird::Av1Decoder::Status::Ok);
    assert(error.empty());
    assert(stream.obus.size() == 3);
    assert(stream.obus[0].type == 2 && stream.obus[0].payload_size == 0);
    assert(stream.obus[1].type == 1 && stream.obus[1].payload_size == 5);
    assert(stream.obus[2].type == 6 && stream.obus[2].payload_size == 9);
    assert(stream.frame_obu_count == 1 && stream.has_coded_frame);
    assert(stream.sequence.seq_profile == 0);
    assert(stream.sequence.seq_level_idx_0 == 0);
    assert(stream.sequence.still_picture);
    assert(stream.sequence.reduced_still_picture_header);
    assert(stream.sequence.max_frame_width == 4 && stream.sequence.max_frame_height == 4);
    assert(stream.sequence.bit_depth == 8 && !stream.sequence.monochrome);
    assert(stream.sequence.subsampling_x && stream.sequence.subsampling_y);
    assert(stream.sequence.full_range);

    // The sequence header must not silently disagree with either the declared
    // AVIF dimensions or the decoder configuration box.
    auto wrong_size = item;
    wrong_size.width = 5;
    assert(litebird::Av1Decoder::inspect(wrong_size, stream, error) ==
           litebird::Av1Decoder::Status::Malformed);
    assert(error.find("ispe") != std::string::npos);

    auto wrong_config = item;
    wrong_config.av1c.subsampling_x = false;
    assert(litebird::Av1Decoder::inspect(wrong_config, stream, error) ==
           litebird::Av1Decoder::Status::Malformed);
    assert(error.find("av1C") != std::string::npos);
}
