// Phase 565, finding 565: bounded AV1 OBU framing refusals.
//
// A container parser is not a bitstream parser: each AV1 OBU has its own
// declared size and reserved bits, and those have to be refused before any
// sequence-header or frame syntax reads from them.

namespace {

litebird::AvifContainer::Item av1_4x4_black_item_for_obu_test() {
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

} // namespace

TEST(av1_obu_envelopes_refuse_bad_lengths_and_unimplemented_profiles) {
    litebird::Av1Decoder::Stream stream;
    std::string error;

    auto forbidden = av1_4x4_black_item_for_obu_test();
    forbidden.payload[0] |= 0x80;
    assert(litebird::Av1Decoder::inspect(forbidden, stream, error) ==
           litebird::Av1Decoder::Status::Malformed);
    assert(error.find("obu_forbidden_bit") != std::string::npos);

    auto overlong_body = av1_4x4_black_item_for_obu_test();
    overlong_body.payload[3] = 0x7f; // Sequence OBU claims 127 bytes; only 15 remain.
    assert(litebird::Av1Decoder::inspect(overlong_body, stream, error) ==
           litebird::Av1Decoder::Status::Malformed);
    assert(error.find("extends past") != std::string::npos);

    auto other_profile = av1_4x4_black_item_for_obu_test();
    other_profile.payload[4] = 0x38; // seq_profile=1, still_picture=1, reduced=1.
    assert(litebird::Av1Decoder::inspect(other_profile, stream, error) ==
           litebird::Av1Decoder::Status::Unsupported);
    assert(error.find("seq_profile") != std::string::npos);

    auto too_many_pixels = av1_4x4_black_item_for_obu_test();
    too_many_pixels.width = 8193;
    too_many_pixels.height = 8192;
    assert(litebird::Av1Decoder::inspect(too_many_pixels, stream, error) ==
           litebird::Av1Decoder::Status::TooLarge);
}
