// Phase 1749, finding 1749: Storage's persist file goes through the kernel
// seam. A recording backend answers in the seam's place, so the test sees the
// asks the engine makes and can prove nothing is asked of the filesystem
// behind the interface any more.
TEST(storage_persist_goes_through_the_kernel_seam) {
    // Records every write, answers reads from memory: nothing reaches the
    // disk while this backend is in the seam.
    struct RecordingKernel final : litebird::Kernel {
        std::vector<std::pair<std::string, std::string>> writes;
        std::string read_answer;
        bool read_asked = false;
        bool read_whole_file(const std::string &path, std::string &out) override {
            (void)path;
            read_asked = true;
            out = read_answer;
            return !read_answer.empty();
        }
        bool write_whole_file(const std::string &path, const std::string &data) override {
            writes.emplace_back(path, data);
            return true;
        }
    } recorder;

    // A persist path no file can be at: the directory does not exist, so data
    // that appears under it can only have come through the seam.
    const std::string impossible =
        "/tmp/litebird-seam-1749-directory-that-is-not-there/localstorage.db";

    litebird::set_kernel(&recorder);

    // Constructing loads through the seam, and finds nothing: the recorder
    // holds nothing yet.
    litebird::Storage saved(impossible);
    assert(recorder.read_asked);

    // set_item persists when a path is set, as it always has -- through the
    // seam now, with the path and the whole body, in the line form the
    // persist file has always had.
    saved.set_item("theme", "dark");
    assert(recorder.writes.size() == 1);
    assert(recorder.writes[0].first == impossible);
    assert(recorder.writes[0].second == "theme=dark\n");

    // Reading back goes through the seam too, and what comes back is what the
    // backend holds: the file is still not there.
    recorder.read_answer = "lang=en\ntheme=dark\n";
    litebird::Storage loaded(impossible);
    assert(loaded.get_item("lang") == "en");
    assert(loaded.get_item("theme") == "dark");
    assert(loaded.length() == 2);

    // A read of nothing leaves the storage empty, as the ifstream did.
    recorder.read_answer.clear();
    litebird::Storage from_nothing(impossible);
    assert(from_nothing.length() == 0);

    // The default backend is the engine's own I/O again, and it still does
    // the round trip the persist file is for.
    litebird::set_kernel(nullptr);
    const std::string real_path = "/tmp/litebird-seam-1749-round-trip.db";
    litebird::Storage real_saved(real_path);
    real_saved.set_item("round", "trip");
    litebird::Storage real_loaded(real_path);
    assert(real_loaded.get_item("round") == "trip");
    std::remove(real_path.c_str());
}
