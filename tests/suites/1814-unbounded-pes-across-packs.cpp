// Phase 1814: an unbounded PES packet is one sample across its packs.
//
// Phase 1591 located PES packets by their lengths and refused the
// length-0 (unbounded) form. Phase 1636 landed this spanning on
// 30 December 2026 and the same day's lot revert (#1691) took the
// whole tree back (finding 1699); this suite is that suite,
// re-landed with the parser on today's tree and renumbered. A second
// test grades the media element's answer for an unbounded audio PES,
// whose payload chapters across packs are not one contiguous slice. This suite crafts the spanning form
// from the specification's tables (ISO/IEC 13818-1 §2.5): a PES
// header in one pack, coded segments in the packs that follow, and
// the end of the packet at the pack whose following item is a new
// top-level item or at the file's end. Coded payload deliberately
// carries start-code-like bytes (a picture start, a pack start code
// whose identifier byte no pack opens with, a video stream id),
// because a segment runs to the next pack header, not to the next
// start code of any kind.
namespace {

using Ps1814Bytes = std::vector<uint8_t>;

void append_u16_1814(Ps1814Bytes& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value & 0xFF));
}

void append_pts_1814(Ps1814Bytes& out, uint8_t prefix, uint64_t value) {
    out.push_back(static_cast<uint8_t>((prefix << 4) | (((value >> 30) & 0x07) << 1) | 0x01));
    out.push_back(static_cast<uint8_t>((value >> 22) & 0xFF));
    out.push_back(static_cast<uint8_t>(((value >> 15) & 0x7F) << 1 | 0x01));
    out.push_back(static_cast<uint8_t>((value >> 7) & 0xFF));
    out.push_back(static_cast<uint8_t>(((value & 0x7F) << 1) | 0x01));
}

/// MSB-first bit writer for the pack headers, whose fields are not
/// byte-aligned.
struct BitWriter1814 {
    Ps1814Bytes out;
    uint32_t acc = 0;
    unsigned nbits = 0;
    void put(uint32_t value, unsigned count) {
        for (int i = static_cast<int>(count) - 1; i >= 0; --i) {
            acc = (acc << 1) | ((value >> i) & 1u);
            ++nbits;
            if (nbits == 8) {
                out.push_back(static_cast<uint8_t>(acc));
                acc = 0;
                nbits = 0;
            }
        }
    }
    void flush() {
        if (nbits != 0) {
            out.push_back(static_cast<uint8_t>(acc << (8 - nbits)));
            acc = 0;
            nbits = 0;
        }
    }
};

Ps1814Bytes pack_mpeg2_1814(uint64_t scr, uint32_t mux_rate, uint32_t stuffing) {
    BitWriter1814 w;
    w.put(0x000001BA, 32);
    w.put(0x1, 2);
    w.put(static_cast<uint32_t>(scr >> 30) & 0x07, 3);
    w.put(1, 1);
    w.put(static_cast<uint32_t>(scr >> 15) & 0x7FFF, 15);
    w.put(1, 1);
    w.put(static_cast<uint32_t>(scr) & 0x7FFF, 15);
    w.put(1, 1);
    w.put(0, 9);
    w.put(1, 1);
    w.put(mux_rate & 0x3FFFFF, 22);
    w.put(1, 1);
    w.put(1, 1);
    w.put(0x1F, 5);
    w.put(stuffing & 0x07, 3);
    w.flush();
    for (uint32_t i = 0; i < stuffing; ++i) w.out.push_back(0xFF);
    return w.out;
}

Ps1814Bytes pack_mpeg1_1814(uint64_t scr, uint32_t mux_rate) {
    BitWriter1814 w;
    w.put(0x000001BA, 32);
    w.put(0x2, 4);
    w.put(static_cast<uint32_t>(scr >> 30) & 0x07, 3);
    w.put(1, 1);
    w.put(static_cast<uint32_t>(scr >> 15) & 0x7FFF, 15);
    w.put(1, 1);
    w.put(static_cast<uint32_t>(scr) & 0x7FFF, 15);
    w.put(1, 1);
    w.put(1, 1);
    w.put(mux_rate & 0x3FFFFF, 22);
    w.put(1, 1);
    w.flush();
    return w.out;
}

/// The head of an MPEG-2 PES packet with packet length 0; the coded
/// segments follow it in this and the following packs.
Ps1814Bytes pes2_unbounded_header_1814(uint8_t stream_id, bool has_pts, uint64_t pts, bool has_dts,
                                       uint64_t dts) {
    Ps1814Bytes stamps;
    if (has_pts) append_pts_1814(stamps, has_dts ? 0x3 : 0x2, pts);
    if (has_dts) append_pts_1814(stamps, 0x1, dts);
    Ps1814Bytes pes = {0x00, 0x00, 0x01, stream_id};
    append_u16_1814(pes, 0);
    pes.push_back(0x80);
    pes.push_back(static_cast<uint8_t>((has_pts ? 0x80 : 0x00) | (has_dts ? 0x40 : 0x00)));
    pes.push_back(static_cast<uint8_t>(stamps.size()));
    pes.insert(pes.end(), stamps.begin(), stamps.end());
    return pes;
}

/// The head of a bounded MPEG-2 PES packet (packet length named).
Ps1814Bytes pes2_bounded_1814(uint8_t stream_id, const Ps1814Bytes& coded) {
    Ps1814Bytes pes = {0x00, 0x00, 0x01, stream_id};
    append_u16_1814(pes, static_cast<uint16_t>(3 + coded.size()));
    pes.push_back(0x80);
    pes.push_back(0x00);
    pes.push_back(0x00);
    pes.insert(pes.end(), coded.begin(), coded.end());
    return pes;
}

/// The head of an MPEG-1 PES packet with packet length 0, a PTS, and
/// optionally the buffer-size field before the stamp.
Ps1814Bytes pes1_unbounded_header_1814(uint8_t stream_id, uint64_t pts, bool buffer_field) {
    Ps1814Bytes pes = {0x00, 0x00, 0x01, stream_id};
    append_u16_1814(pes, 0);
    if (buffer_field) {
        pes.push_back(0x40);
        pes.push_back(0x00);
    }
    append_pts_1814(pes, 0x2, pts);
    return pes;
}

Ps1814Bytes padding_1814(std::size_t length) {
    Ps1814Bytes packet = {0x00, 0x00, 0x01, 0xBE};
    append_u16_1814(packet, static_cast<uint16_t>(length));
    packet.insert(packet.end(), length, 0xFF);
    return packet;
}

} // namespace

TEST(an_unbounded_pes_packet_is_one_sample_across_its_packs) {
    using namespace litebird;

    // MPEG-2: a video PES with PTS and DTS spans three packs and ends
    // at the pack whose following item is a bounded audio PES. Its
    // first segment carries start-code-like bytes that are payload.
    {
        Ps1814Bytes stream;
        auto append_at = [&](const Ps1814Bytes& chunk) {
            const uint64_t offset = stream.size();
            stream.insert(stream.end(), chunk.begin(), chunk.end());
            return offset;
        };
        append_at(pack_mpeg2_1814(90000, 100000, 0));
        const uint64_t video_offset =
            append_at(pes2_unbounded_header_1814(0xE0, true, 180000, true, 180000));
        append_at(Ps1814Bytes{0x11, 0x00, 0x00, 0x01, 0x00, 0x22, 0x00, 0x00, 0x01, 0xBA});
        append_at(Ps1814Bytes{0x00, 0x33, 0x00, 0x00, 0x01, 0xE0, 0x44, 0x55, 0x66, 0x77});
        append_at(pack_mpeg2_1814(180000, 100000, 3));
        append_at(Ps1814Bytes{0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF});
        const uint64_t terminating_pack = append_at(pack_mpeg2_1814(270000, 100000, 0));
        const uint64_t audio_offset = append_at(pes2_bounded_1814(0xC0, Ps1814Bytes(4, 0x42)));
        append_at(Ps1814Bytes{0x00, 0x00, 0x01, 0xB9});

        const auto file = MpegPsContainer::parse(stream.data(), stream.size());
        assert(file.status == MpegPsContainer::Status::Ok);
        assert(file.pack_count == 3 && file.pack_count_mpeg2 == 3);
        assert(file.mux_rate == 100000);
        assert(file.has_first_scr && file.first_scr == 90000 && file.last_scr == 270000);
        assert(file.tracks.size() == 2);

        const auto& video = file.tracks[0];
        assert(video.stream_id == 0xE0);
        assert(video.samples.size() == 1);
        const auto& sample = video.samples[0];
        assert(sample.unbounded);
        assert(sample.offset == video_offset);
        assert(sample.pes_size == terminating_pack - video_offset);
        assert(sample.pes_size == 19 + 20 + 17 + 6);
        assert(sample.payload_size == 20 + 6);
        assert(sample.stream_id == 0xE0);
        assert(sample.has_pts && sample.pts == 180000);
        assert(sample.has_dts && sample.dts == 180000);

        const auto& audio = file.tracks[1];
        assert(audio.stream_id == 0xC0);
        assert(audio.samples.size() == 1);
        assert(!audio.samples[0].unbounded);
        assert(audio.samples[0].offset == audio_offset);
        assert(audio.samples[0].pes_size == 6 + 3 + 4);
        assert(audio.samples[0].payload_size == 4);
    }

    // MPEG-1: an audio PES behind a buffer field spans an MPEG-1 pack
    // header and runs to the file's end.
    {
        Ps1814Bytes stream;
        auto append_at = [&](const Ps1814Bytes& chunk) {
            stream.insert(stream.end(), chunk.begin(), chunk.end());
        };
        append_at(pack_mpeg1_1814(123456, 777));
        append_at(pes1_unbounded_header_1814(0xC0, 999, true));
        append_at(Ps1814Bytes{0x00, 0x00, 0x01, 0x01, 0x99});
        append_at(pack_mpeg1_1814(200000, 777));
        append_at(Ps1814Bytes{0x01, 0x02, 0x03});

        const auto file = MpegPsContainer::parse(stream.data(), stream.size());
        assert(file.status == MpegPsContainer::Status::Ok);
        assert(file.pack_count == 2 && file.pack_count_mpeg1 == 2);
        assert(file.mux_rate == 777 && file.first_scr == 123456 && file.last_scr == 200000);
        assert(file.tracks.size() == 1);
        const auto& audio = file.tracks[0];
        assert(audio.stream_id == 0xC0);
        assert(audio.codec_name == "audio stream");
        assert(audio.samples.size() == 1);
        const auto& sample = audio.samples[0];
        assert(sample.unbounded);
        assert(sample.offset == 12);
        assert(sample.pes_size == 13 + 5 + 12 + 3);
        assert(sample.payload_size == 5 + 3);
        assert(sample.has_pts && sample.pts == 999);
        assert(!sample.has_dts);
    }

    // A padding packet after the intervening pack ends the unbounded
    // PES there; the padding is counted and the walk goes on.
    {
        Ps1814Bytes stream;
        auto append_at = [&](const Ps1814Bytes& chunk) {
            stream.insert(stream.end(), chunk.begin(), chunk.end());
        };
        append_at(pack_mpeg2_1814(90000, 100000, 0));
        append_at(pes2_unbounded_header_1814(0xE0, false, 0, false, 0));
        append_at(Ps1814Bytes(4, 0x7E));
        append_at(pack_mpeg2_1814(180000, 100000, 0));
        append_at(padding_1814(3));
        append_at(pes2_bounded_1814(0xC0, Ps1814Bytes(2, 0x01)));

        const auto file = MpegPsContainer::parse(stream.data(), stream.size());
        assert(file.status == MpegPsContainer::Status::Ok);
        assert(file.pack_count == 2);
        assert(file.padding_bytes == 3);
        assert(file.tracks.size() == 2);
        assert(file.tracks[0].samples.size() == 1);
        assert(file.tracks[0].samples[0].unbounded);
        assert(file.tracks[0].samples[0].payload_size == 4);
        assert(!file.tracks[0].samples[0].has_pts);
        assert(file.tracks[1].samples.size() == 1);
        assert(file.tracks[1].samples[0].payload_size == 2);
    }

    // An intervening pack header with a cleared marker bit: Malformed.
    {
        Ps1814Bytes stream = pack_mpeg2_1814(90000, 100000, 0);
        const Ps1814Bytes header = pes2_unbounded_header_1814(0xE0, true, 90000, false, 0);
        stream.insert(stream.end(), header.begin(), header.end());
        const Ps1814Bytes filler(3, 0x55);
        stream.insert(stream.end(), filler.begin(), filler.end());
        Ps1814Bytes bad_pack = pack_mpeg2_1814(180000, 100000, 0);
        bad_pack[4] = static_cast<uint8_t>(bad_pack[4] & ~0x04);
        stream.insert(stream.end(), bad_pack.begin(), bad_pack.end());
        const auto parsed = MpegPsContainer::parse(stream.data(), stream.size());
        assert(parsed.status == MpegPsContainer::Status::Malformed);
        assert(parsed.error.find("marker bit") != std::string::npos);
    }

    // An unbounded MPEG-2 header whose header-data length runs past
    // the file: Malformed.
    {
        Ps1814Bytes stream = pack_mpeg2_1814(90000, 100000, 0);
        Ps1814Bytes pes = {0x00, 0x00, 0x01, 0xE0};
        append_u16_1814(pes, 0);
        pes.push_back(0x80);
        pes.push_back(0x80); // PTS flag
        pes.push_back(200);  // header_data_length: far past the file
        append_pts_1814(pes, 0x2, 90000);
        stream.insert(stream.end(), pes.begin(), pes.end());
        const auto parsed = MpegPsContainer::parse(stream.data(), stream.size());
        assert(parsed.status == MpegPsContainer::Status::Malformed);
        assert(parsed.error.find("runs past") != std::string::npos);
    }

    // A pack start code truncated at the file's end inside the span:
    // Malformed.
    {
        Ps1814Bytes stream = pack_mpeg2_1814(90000, 100000, 0);
        const Ps1814Bytes header = pes2_unbounded_header_1814(0xE0, false, 0, false, 0);
        stream.insert(stream.end(), header.begin(), header.end());
        const Ps1814Bytes filler(2, 0x66);
        stream.insert(stream.end(), filler.begin(), filler.end());
        stream.insert(stream.end(), {0x00, 0x00, 0x01, 0xBA});
        const auto parsed = MpegPsContainer::parse(stream.data(), stream.size());
        assert(parsed.status == MpegPsContainer::Status::Malformed);
        assert(parsed.error.find("truncated") != std::string::npos);
    }

    // An MPEG-1 unbounded header that is all stuffing bytes to the
    // file's end: Malformed.
    {
        Ps1814Bytes stream = pack_mpeg1_1814(90000, 100000);
        stream.insert(stream.end(), {0x00, 0x00, 0x01, 0xC0});
        append_u16_1814(stream, 0);
        stream.insert(stream.end(), {0xFF, 0xFF, 0xFF});
        const auto parsed = MpegPsContainer::parse(stream.data(), stream.size());
        assert(parsed.status == MpegPsContainer::Status::Malformed);
        assert(parsed.error.find("all stuffing bytes") != std::string::npos);
    }
using namespace litebird;
    TestPage page;

    // An unbounded audio PES: the form belongs to video streams, and
    // its payload is chapters across packs rather than one slice, so
    // the element refuses it by name instead of handing a
    // non-contiguous payload to the MPEG audio identity check. The
    // PTS is present, so the refusal is the guard's, not a missing
    // duration's.
    Ps1814Bytes stream;
    auto append = [&](const Ps1814Bytes& chunk) {
        stream.insert(stream.end(), chunk.begin(), chunk.end());
    };
    append(pack_mpeg2_1814(90000, 100000, 0));
    append(pes2_unbounded_header_1814(0xC0, true, 0, false, 0));
    append(Ps1814Bytes(8, 0x55));
    append(pack_mpeg2_1814(180000, 100000, 0));
    append(Ps1814Bytes(4, 0x66));
    append(pack_mpeg2_1814(270000, 100000, 0));
    append(padding_1814(2));

    const auto parsed = MpegPsContainer::parse(stream.data(), stream.size());
    assert(parsed.status == MpegPsContainer::Status::Ok);
    assert(parsed.tracks.size() == 1 && parsed.tracks[0].samples.size() == 1);
    assert(parsed.tracks[0].samples[0].unbounded);
    assert(parsed.tracks[0].samples[0].has_pts);

    const std::string uri = "data:video/mp2p;base64," + base64_encode(stream.data(), stream.size());
    const std::string js =
        "var a = document.createElement('audio'); a.src = '" + uri + "'; "
        "var m = (a.error && a.error.message) || ''; "
        "[a.readyState === 0, a.error && a.error.code === 4, "
        "m.indexOf('unbounded') >= 0, Number.isNaN(a.duration)].join(',');";
    const JsValue result = page.js.eval(js);
    const std::string got = result.to_string();
    if (got != "true,true,true,true") std::cerr << got << "\n";
    assert(got == "true,true,true,true");
}
