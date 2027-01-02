// Phase 1788, finding 1788: the image decoder's file reads and writes go
// through the kernel seam. A recording backend answers in the seam's place,
// so the test sees the asks the decoder makes and can prove nothing is asked
// of the filesystem behind the interface any more.
TEST(image_decoder_goes_through_the_kernel_seam) {
    // Records every write, answers reads from memory: nothing reaches the
    // disk while this backend is in the seam.
    struct RecordingKernel final : litebird::Kernel {
        std::vector<std::pair<std::string, std::string>> writes;
        std::string read_answer;
        bool read_whole_file(const std::string &path, std::string &out) override {
            (void)path;
            out = read_answer;
            return !read_answer.empty();
        }
        bool write_whole_file(const std::string &path, const std::string &data) override {
            writes.emplace_back(path, data);
            return true;
        }
    } recorder;

    // A path no file can be at: the directory does not exist, so data that
    // appears under it can only have come through the seam.
    const std::string impossible =
        "/tmp/litebird-seam-1788-directory-that-is-not-there/image.png";

    auto image = litebird::ImageDecoder::create_test_pattern(7, 5, litebird::Color(255, 0, 0));
    assert(image && image->width == 7 && image->height == 5);

    litebird::set_kernel(&recorder);

    // Saving goes through the seam, with the path and the whole encoded PNG.
    assert(litebird::ImageDecoder::save_png(*image, impossible));
    assert(recorder.writes.size() == 1);
    assert(recorder.writes[0].first == impossible);
    assert(recorder.writes[0].second.compare(0, 4, "\x89PNG") == 0);

    // The bytes the seam carried decode back to the image that was saved.
    const std::vector<uint8_t> encoded(recorder.writes[0].second.begin(),
                                       recorder.writes[0].second.end());
    auto round = litebird::ImageDecoder::decode(encoded);
    assert(round && round->width == 7 && round->height == 5);
    assert(round->get_pixel(0, 0) == image->get_pixel(0, 0));
    assert(round->get_pixel(6, 4) == image->get_pixel(6, 4));

    // Reading a file goes through the seam too: decode_file answers from the
    // backend's bytes while the file is still not there.
    recorder.read_answer = recorder.writes[0].second;
    auto back = litebird::ImageDecoder::decode_file(impossible);
    assert(back && back->width == 7 && back->height == 5);
    assert(back->get_pixel(3, 2) == image->get_pixel(3, 2));

    // A read of nothing decodes to nothing, as the ifstream did.
    recorder.read_answer.clear();
    assert(litebird::ImageDecoder::decode_file(impossible) == nullptr);

    // The default backend is the engine's own I/O again, and it still does
    // the round trip through the real disk.
    litebird::set_kernel(nullptr);
    const std::string real_path = "/tmp/litebird-seam-1788-round-trip.png";
    assert(litebird::ImageDecoder::save_png(*image, real_path));
    auto from_disk = litebird::ImageDecoder::decode_file(real_path);
    assert(from_disk && from_disk->width == 7 && from_disk->height == 5);
    assert(from_disk->get_pixel(0, 0) == image->get_pixel(0, 0));
    std::remove(real_path.c_str());
}
