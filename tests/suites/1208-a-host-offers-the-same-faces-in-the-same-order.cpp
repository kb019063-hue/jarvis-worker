// Phase 1208, finding 1208: the faces a host holds are tried in one order on
// every host, and the order is settled before the limit cuts it. Before this
// phase `discover_font_files` returned at its limit and sorted afterwards, so a
// host holding more faces than the limit kept the ones its `readdir` reached
// first, and `register_font_file`'s "first family whose name contains `sans`"
// was DejaVu Sans on one runner and Liberation Sans on the next.
TEST(a_host_offers_the_same_faces_in_the_same_order) {
    using namespace litebird;

    // A walk that hands its paths over in the worst order a `readdir` can:
    // backwards. The first 64 it meets are f079..f016; the 64 that a stable
    // order keeps are f000..f063, which is not the same set.
    std::vector<std::string> walked;
    for (int i = 79; i >= 0; --i) {
        char name[8];
        std::snprintf(name, sizeof name, "f%03d", i);
        walked.push_back(std::string("/usr/share/fonts/truetype/") + name + ".ttf");
    }

    const auto kept = ordered_face_paths(walked, 64);
    assert(kept.size() == 64);
    assert(kept.front() == "/usr/share/fonts/truetype/f000.ttf");
    assert(kept.back() == "/usr/share/fonts/truetype/f063.ttf");
    // The question the bug answers wrongly: the set is the first 64 in order,
    // not the first 64 the walk met.
    assert(kept.front() != walked.front());
    for (std::size_t i = 1; i < kept.size(); ++i) assert(kept[i - 1] < kept[i]);

    // A host with fewer faces than the limit keeps all of them, sorted.
    const auto few = ordered_face_paths({"/b.ttf", "/c/c.ttf", "/a.ttf"}, 64);
    assert(few.size() == 3);
    assert(few[0] == "/a.ttf" && few[1] == "/b.ttf" && few[2] == "/c/c.ttf");

    // A host with exactly the limit keeps exactly it, sorted.
    const auto exact = ordered_face_paths({"/z.ttf", "/a.ttf"}, 2);
    assert(exact.size() == 2 && exact[0] == "/a.ttf" && exact[1] == "/z.ttf");

    // The search roots nest -- `/usr/share/fonts` and
    // `/usr/share/fonts/truetype` are both walked -- so one file arrives once
    // per root it is under, as the same string each time, and is one face.
    const auto both = ordered_face_paths(
        {"/usr/share/fonts/truetype/a.ttf", "/usr/share/fonts/truetype/a.ttf",
         "/usr/share/fonts/truetype/b.ttf"},
        64);
    assert(both.size() == 2);
    assert(both[0] == "/usr/share/fonts/truetype/a.ttf" && both[1] == "/usr/share/fonts/truetype/b.ttf");

    // And the renderer this host built its face list from obeys the same rule,
    // whatever faces this host has: the fallbacks are in order, once each, and
    // the list is cut to the cap.
    const auto& fallbacks = FontRenderer::instance().fallback_paths();
    assert(fallbacks.size() <= FontRenderer::kMaxFallbackFaces);
    for (std::size_t i = 1; i < fallbacks.size(); ++i) assert(fallbacks[i - 1] < fallbacks[i]);
}
