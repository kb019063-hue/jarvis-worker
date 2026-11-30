// Phase 565, finding 565: AV1 arithmetic-coded symbol reader foundation.
//
// This checks Q15 CDF symbol selection and adaptation independently of image
// syntax; it does not treat entropy-reader success as a decoded AV1 picture.

TEST(av1_entropy_reader_decodes_q15_symbols_and_updates_cdfs) {
    const uint8_t low_code[] = {0x00};
    const uint8_t high_code[] = {0xff};

    litebird::Av1EntropyDecoder low_reader;
    assert(low_reader.reset(low_code, sizeof(low_code)));
    std::array<uint16_t, 3> binary_cdf{{16384, 32768, 0}};
    uint8_t symbol = 99;
    assert(low_reader.read_symbol(binary_cdf, symbol, false));
    assert(symbol == 0);
    assert((binary_cdf == std::array<uint16_t, 3>{{16384, 32768, 0}}));

    litebird::Av1EntropyDecoder high_reader;
    assert(high_reader.reset(high_code, sizeof(high_code)));
    assert(high_reader.read_symbol(binary_cdf, symbol, false));
    assert(symbol == 1);

    litebird::Av1EntropyDecoder literal_reader;
    const uint8_t literal_bytes[] = {0x55, 0xaa};
    assert(literal_reader.reset(literal_bytes, sizeof(literal_bytes)));
    uint32_t literal = 0;
    assert(literal_reader.read_literal(8, literal));
    assert(literal == 0x55);

    litebird::Av1EntropyDecoder adapting_reader;
    assert(adapting_reader.reset(low_code, sizeof(low_code)));
    std::array<uint16_t, 4> ternary_cdf{{8192, 16384, 32768, 0}};
    assert(adapting_reader.read_symbol(ternary_cdf, symbol));
    assert(symbol == 0);
    assert((ternary_cdf == std::array<uint16_t, 4>{{9728, 17408, 32768, 1}}));

    litebird::Av1EntropyDecoder invalid_reader;
    assert(invalid_reader.reset(low_code, sizeof(low_code)));
    std::array<uint16_t, 4> invalid_cdf{{8192, 8192, 32768, 0}};
    assert(!invalid_reader.read_symbol(invalid_cdf, symbol));
    assert(!invalid_reader.valid());

    const uint8_t coded_symbol_and_termination[] = {0x20};
    litebird::Av1EntropyDecoder terminating_reader;
    assert(terminating_reader.reset(coded_symbol_and_termination,
                                    sizeof(coded_symbol_and_termination)));
    binary_cdf = {{16384, 32768, 0}};
    assert(terminating_reader.read_symbol(binary_cdf, symbol, false));
    assert(symbol == 0 && terminating_reader.finish());
    assert(terminating_reader.valid());

    const uint8_t bad_padding[] = {0x81};
    litebird::Av1EntropyDecoder padding_reader;
    assert(padding_reader.reset(bad_padding, sizeof(bad_padding)));
    assert(!padding_reader.finish());

    const uint8_t missing_marker[] = {0x00};
    litebird::Av1EntropyDecoder marker_reader;
    assert(marker_reader.reset(missing_marker, sizeof(missing_marker)));
    assert(!marker_reader.finish());

    litebird::Av1EntropyDecoder empty_reader;
    assert(!empty_reader.reset(nullptr, 0));
    assert(!empty_reader.valid());
}
