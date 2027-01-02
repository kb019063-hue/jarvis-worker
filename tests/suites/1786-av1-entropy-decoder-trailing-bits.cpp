// Phase 1786, finding 1786: the symbol decoder's exit stops refusing the
// streams dav1d accepts.
//
// finish() used to enforce the strict AV1 §8.2.6 exit check — a trailing one
// bit, zero padding, byte alignment — against a cumulative bit counter. That
// is stricter than dav1d, which performs the check only under
// strict_std_compliance (default off), so honest libavif streams (pillow's
// wheel at every speed) were refused with "AV1 symbol decoder trailing-bit
// check failed". finish() now closes a valid decoder without inspecting the
// trailing bits; the guard rails (invalid decoder, idempotence, no reading
// after close) and the symbol decoding itself are unchanged.
TEST(av1_entropy_decoder_finish_closes_without_refusing_trailing_bits) {
    using namespace litebird;

    // Default_Intra_Frame_Y_Mode_Cdf in the engine's complement convention
    // (frequency = 32768 - cdf[i]); the same table Phase 565's suite decodes
    // Y mode 3 from the byte 0xbf with.
    std::array<uint16_t, 11> y_mode_cdf{
        15597, 20929, 24571, 26706, 27664, 28821, 29601, 30571, 31902, 32768, 0};

    // A tile whose first byte decodes Y mode 2 and whose trailing bytes are
    // zero. The strict §8.2.6 exit check requires a trailing one bit and zero
    // padding byte-aligned; trailing zero bytes are not that, so the old
    // finish() refused this stream. The new finish() closes it.
    {
        const uint8_t tile[] = {0xbf, 0x00, 0x00};
        Av1EntropyDecoder entropy;
        assert(!entropy.valid());
        assert(entropy.reset(tile, sizeof(tile)));
        assert(entropy.valid());
        std::array<uint16_t, 11> cdf = y_mode_cdf;
        uint8_t mode = 99;
        assert(entropy.read_symbol(cdf, mode));
        assert(mode == 2);
        // The fix: closing over non-conforming trailing bits succeeds.
        assert(entropy.finish());
        // Closing is idempotent.
        assert(entropy.finish());
        assert(entropy.valid());
        // No symbol can be read after the decoder is closed.
        assert(!entropy.read_symbol(cdf, mode));
    }

    // An overread decoder — many symbols decoded from a one-byte tile drive
    // the cumulative bit counter far below the old kMinimumExitBits (-14),
    // which the strict check refused outright. finish() closes it regardless.
    {
        const uint8_t tile[] = {0xbf};
        Av1EntropyDecoder entropy;
        assert(entropy.reset(tile, sizeof(tile)));
        std::array<uint16_t, 11> cdf = y_mode_cdf;
        uint8_t mode = 0;
        int decoded = 0;
        for (int i = 0; i < 20; ++i) {
            if (entropy.read_symbol(cdf, mode)) ++decoded;
            else break;
        }
        assert(decoded > 0);
        assert(entropy.finish());
        assert(entropy.finish());
    }

    // finish() on a decoder that was never reset is refused.
    {
        Av1EntropyDecoder entropy;
        assert(!entropy.finish());
        assert(!entropy.valid());
    }

    // finish() on a decoder reset over an empty span is refused.
    {
        Av1EntropyDecoder entropy;
        assert(!entropy.reset(nullptr, 0));
        assert(!entropy.finish());
        assert(!entropy.valid());
    }

    // The symbol decoding the fix protects is unchanged: the same byte still
    // decodes the same Y mode through the same CDF after a fresh reset.
    {
        const uint8_t tile[] = {0xbf};
        Av1EntropyDecoder entropy;
        assert(entropy.reset(tile, sizeof(tile)));
        std::array<uint16_t, 11> cdf = y_mode_cdf;
        uint8_t mode = 99;
        assert(entropy.read_symbol(cdf, mode));
        assert(mode == 2);
        assert(entropy.finish());
    }
}
