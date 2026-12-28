// Phase 1505: the WebM container demuxes to tracks and blocks.
//
// The hand-built fixtures of tests/media/webm/ (built by
// tools/conformance/make_media_demux_fixtures.py; the bytes are the
// specification's own EBML), embedded as hex: the unit suites read no
// files. The suite grades the EBML layer alone — the tracks the document
// names, the frames the clusters locate (plain, Xiph-laced and
// fixed-laced), the timestamps the timecode scale carries, and the
// refusals a damaged document meets — the same rules the
// make verify-media-webgl-codecs demux half grades the corpus with.
namespace {

std::vector<uint8_t> unhex_webm(const char* hex) {
    const size_t n = std::strlen(hex);
    std::vector<uint8_t> out;
    out.reserve(n / 2);
    for (size_t i = 0; i + 1 < n; i += 2) {
        auto value = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            return c - 'A' + 10;
        };
        out.push_back(static_cast<uint8_t>((value(hex[i]) << 4) | value(hex[i + 1])));
    }
    return out;
}

// minimal_laced.webm: one VP8-named track, one cluster with a plain block,
// a Xiph-laced 3-frame block and a fixed-laced 2-frame block — six frames
// at 0, 40 and 83 milliseconds.
static const char kWebmLaced[] =
    "1a45dfa39f4286810242f7810242f2810442f381084282847765626d42878102428581021853806701ffffffffffffff1549a966922ad7b1"
    "830f424044898840450000000000001654ae6b97ae95d781018381018685565f565038e086b08140ba81401f43b675e5e78100a3ac810000"
    "8011111111111111111111111111111111111111111111111111111111111111111111111111111111a39f81002882020808222222222222"
    "222222222222222222222222222222222222a3918100530401333333333333333333333333"
    ;

// refused_doctype_matroska.webm: the same document, DocType says matroska.
static const char kWebmMatroska[] =
    "1a45dfa3a34286810242f7810242f2810442f381084282886d6174726f736b6142878102428581021853806701ffffffffffffff1549a966"
    "922ad7b1830f424044898840450000000000001654ae6b97ae95d781018381018685565f565038e086b08140ba81401f43b67591e78100a3"
    "8c810000801111111111111111"
    ;

// refused_block_track_undeclared.webm: the block names track 9.
static const char kWebmTrack9[] =
    "1a45dfa39f4286810242f7810242f2810442f381084282847765626d42878102428581021853806701ffffffffffffff1549a966922ad7b1"
    "830f424044898840450000000000001654ae6b97ae95d781018381018685565f565038e086b08140ba81401f43b67591e78100a38c890000"
    "801111111111111111"
    ;

} // namespace

TEST(the_webm_container_demuxes_to_tracks_and_blocks_and_refuses_damaged_ones) {
    using namespace litebird;
    const auto webm = unhex_webm(kWebmLaced);
    assert(WebmContainer::looks_like_webm(webm.data(), webm.size()));
    const auto file = WebmContainer::parse(webm.data(), webm.size());
    assert(file.status == WebmContainer::Status::Ok);
    assert(file.doc_type == "webm");
    assert(file.timecode_scale_ns == 1000000);
    assert(file.tracks.size() == 1);
    const WebmContainer::Track& track = file.tracks[0];
    assert(track.number == 1 && track.is_video && !track.is_audio);
    assert(track.codec_id == "V_VP8");
    assert(track.pixel_width == 64 && track.pixel_height == 64);
    assert(track.frame_count == 6);
    assert(file.frames.size() == 6);

    // The plain block's frame, then the laced ones: one frame at 0 ms, three
    // Xiph-laced frames at 40 ms, two fixed-laced frames at 83 ms.
    assert(file.frames[0].timestamp_ns == 0);
    assert(file.frames[0].size == 40 && file.frames[0].keyframe);
    assert(file.frames[1].timestamp_ns == 40000000);
    assert(file.frames[1].size == 8 && file.frames[2].size == 8 && file.frames[3].size == 8);
    assert(file.frames[4].timestamp_ns == 83000000);
    // Fixed lacing divides the block's 12 bytes evenly: two frames of six.
    assert(file.frames[4].size == 6 && file.frames[5].size == 6);
    assert(file.frames[4].keyframe == false);
    // Each frame's bytes sit where the block said they do.
    for (const auto& f : file.frames) {
        assert(f.offset + f.size <= webm.size());
    }
    const auto per_track = WebmContainer::frames_of_track(file, 1);
    assert(per_track.size() == 6);
    assert(WebmContainer::frames_of_track(file, 9).empty());

    // A document whose DocType says matroska is not WebM, and is refused
    // with its words.
    const auto matroska = unhex_webm(kWebmMatroska);
    const auto matroska_file = WebmContainer::parse(matroska.data(), matroska.size());
    assert(matroska_file.status == WebmContainer::Status::NotWebm);
    assert(matroska_file.doc_type == "matroska");
    assert(matroska_file.error.find("is not WebM") != std::string::npos);

    // A block naming a track no entry declares is refused, not guessed at.
    const auto track9 = unhex_webm(kWebmTrack9);
    const auto track9_file = WebmContainer::parse(track9.data(), track9.size());
    assert(track9_file.status == WebmContainer::Status::Malformed);
    assert(track9_file.error.find("no track entry declares") != std::string::npos);

    // Not EBML at all.
    const uint8_t not_ebml[] = {'t', 'h', 'i', 's', ' ', 'i', 's', ' '};
    assert(WebmContainer::parse(not_ebml, sizeof(not_ebml)).status == WebmContainer::Status::NotWebm);
    // A truncated document is Malformed, and the truncated header alone too.
    const auto cut = WebmContainer::parse(webm.data(), webm.size() / 3);
    assert(cut.status == WebmContainer::Status::Malformed || cut.status == WebmContainer::Status::NotWebm);
}
