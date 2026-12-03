// Phase 669, finding 669: failed loading is an entry state, not a glyph-cache miss.
TEST(failed_webfonts_stay_failed_until_a_fresh_registration) {
    std::size_t checks = 0;
    auto require = [&](bool yes) {
        ++checks;
        if (!yes) std::cerr << "failed-webfont check " << checks << " failed\n";
        assert(yes);
    };
    auto equal = [&](float actual, float expected) { require(std::fabs(actual - expected) < 0.01f); };
    auto read = [](const char* path) {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        assert(f); auto n = f.tellg(); assert(n > 0);
        std::vector<uint8_t> bytes(static_cast<std::size_t>(n)); f.seekg(0);
        f.read(reinterpret_cast<char*>(bytes.data()), n); assert(f); return bytes;
    };
    // Independently generated/read-back fontTools fixtures from Phase 661:
    // First covers X at 20px, Second covers Y at 40px, Third covers XYZ at 60px.
    const auto first = read("tests/font/661-first.ttf");
    const auto second = read("tests/font/661-second.ttf");
    const auto third = read("tests/font/661-third.ttf");
    FontRenderer& fr = FontRenderer::instance();
    struct Restore {
        FontRenderer& target; FontRenderer saved;
        explicit Restore(FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
        ~Restore() { target = std::move(saved); }
    } restore(fr);
    fr.clear_webfonts();
    auto add = [&](std::string name, const std::vector<uint8_t>& bytes, int& loads,
                   int weight = 400, bool italic = false,
                   std::vector<std::pair<uint32_t,uint32_t>> ranges = {{0,0x10ffff}}) {
        return fr.register_webfont(std::move(name), {[&bytes,&loads] { ++loads; return bytes; }},
                                   weight, weight, italic, std::move(ranges));
    };
    int good_loads = 0;
    add("Good669", third, good_loads);
    std::vector<int> order;
    bool recovered = false;
    const int bad = fr.register_webfont("Bad669", {
        {}, // An absent callback is not a source success.
        [&] { order.push_back(1); return std::vector<uint8_t>{}; },
        [&] { order.push_back(2); return std::vector<uint8_t>{0,1,2}; },
        [&] { order.push_back(3); return recovered ? first : std::vector<uint8_t>{}; }
    });
    require(bad >= 0);
    require(fr.family_id_for("Bad669, Good669") == bad);
    require(fr.family_face_facts("Bad669").size() == 1);
    require(fr.face_path("Bad669").empty());
    require(order.empty() && good_loads == 0); // Introspection stays lazy.
    equal(fr.glyph_advance_px('X', 20, 400, "Bad669, Good669"), 60);
    require((order == std::vector<int>{1,2,3}));
    equal(fr.glyph_advance_px('Y', 20, 400, "Bad669, Good669"), 60);
    require((order == std::vector<int>{1,2,3})); // Red on the old per-glyph retry.
    recovered = true; // Resource changes do not reset a failed registration.
    for (int i = 0; i < 16; ++i) {
        equal(fr.measure_text("XYZ", 20, 400, "Bad669, Good669"), 180);
        auto shaped = fr.shape_text("XYX", 20, 400, "Bad669, Good669", false);
        require(shaped.size() == 3);
        for (const auto& glyph : shaped) equal(fr.get_glyph_shaped(glyph,20,400).advance,60);
        equal(fr.get_glyph('X',20,400,bad).advance,
              fr.get_glyph('X',20,400,FontRenderer::kDefaultFamily).advance);
    }
    require((order == std::vector<int>{1,2,3}));
    require(good_loads == 1);
    // A new entry of the same family is independent, even without clearing.
    int replacement_loads = 0;
    require(add("Bad669", first, replacement_loads) == bad);
    equal(fr.measure_text("XYX",20,400,"Bad669, Good669"),100);
    require(replacement_loads == 1 && order.size() == 3);

    // Do not mistake one source's failure for the whole entry failing.
    std::vector<int> source_order;
    fr.register_webfont("Ordered669", {
        [&] { source_order.push_back(1); return std::vector<uint8_t>{}; },
        [&] { source_order.push_back(2); return std::vector<uint8_t>{0,1,2}; },
        [&] { source_order.push_back(3); return second; },
        [&] { source_order.push_back(4); return third; }
    });
    equal(fr.measure_text("YYY",20,400,"Ordered669"),120);
    equal(fr.measure_text("YYY",20,400,"Ordered669"),120);
    require((source_order == std::vector<int>{1,2,3}));

    // A valid cmap miss is not a failed load, and the same-style earlier
    // composite member must remain available when the newest one fails.
    int older = 0, newer = 0;
    const std::vector<uint8_t> invalid{0,1,2};
    add("Composite669", second, older);
    add("Composite669", invalid, newer);
    equal(fr.measure_text("YYY",20,400,"Composite669, Good669"),120);
    equal(fr.measure_text("XYX",20,400,"Composite669, Good669"),160);
    require(older == 1 && newer == 1);

    // Range-ineligible and unrequested style entries must not be attempted.
    int restricted = 0, bold = 0, slanted = 0;
    add("Restricted669", invalid, restricted,400,false,{{'X','X'}});
    add("Styled669", third, bold,700);
    add("Styled669", invalid, slanted,400,true);
    int regular = 0; add("Styled669", first, regular);
    equal(fr.measure_text("YYY",20,400,"Restricted669, Good669"),180);
    require(restricted == 0);
    equal(fr.measure_text("XXX",20,400,"Restricted669, Good669"),180);
    equal(fr.measure_text("XXX",20,400,"Restricted669, Good669"),180);
    require(restricted == 1);
    equal(fr.measure_text("XXX",20,400,"Styled669, Good669"),60);
    require(regular == 1 && bold == 0 && slanted == 0);
    equal(fr.measure_text("XXX",20,400,"Styled669, Good669",true),180);
    equal(fr.measure_text("XXX",20,400,"Styled669, Good669",true),180);
    require(slanted == 1 && bold == 0);
    equal(fr.measure_text("XXX",20,700,"Styled669, Good669"),180);
    require(bold == 1);
    // Check BOTH supplementary range boundaries before failure can mask an
    // incorrect range match. Each endpoint is the first eligible lookup of
    // an independent entry, and later in-range lookups retain that failure.
    for (uint32_t endpoint : {0x1f600u, 0x1f64fu}) {
        int attempts = 0;
        const std::string name = "SupplementRange669_" + std::to_string(endpoint);
        const int id = add(name,invalid,attempts,400,false,{{0x1f600,0x1f64f}});
        fr.face_for(0x1f5ff,400,id); require(attempts == 0);
        fr.face_for(0x1f650,400,id); require(attempts == 0);
        fr.face_for(endpoint,400,id); require(attempts == 1);
        fr.face_for(endpoint == 0x1f600u ? 0x1f64fu : 0x1f600u,400,id);
        require(attempts == 1);
        // Remove the callbacks before their local counter goes out of scope.
        fr.clear_webfonts();
    }

    // Fill all eight loaded-face slots in an otherwise fresh registry. A
    // failed ninth load must not evict those successes. Failure state must
    // also survive a genuine ninth-success eviction and reloading a success.
    fr.clear_webfonts();
    std::vector<int> counts(10,0);
    std::vector<int> ids;
    for (int i = 0; i < 9; ++i) ids.push_back(add("Pressure669_"+std::to_string(i),first,counts[i]));
    for (int i = 0; i < 8; ++i) equal(fr.glyph_advance_px('X',20,400,"Pressure669_"+std::to_string(i)),20);
    auto pinned = fr.shape_text("X",20,400,"Pressure669_0",false);
    require(pinned.size() == 1 && bool(pinned[0].face_owner));
    const int failed = add("PressureBad669",invalid,counts[9]);
    require(fr.face_for('X',400,failed) != nullptr); // visible installed fallback
    for (int i = 0; i < 8; ++i) {
        equal(fr.glyph_advance_px('X',20,400,"Pressure669_"+std::to_string(i)),20);
        require(counts[i] == 1);
    }
    require(counts[9] == 1);
    equal(fr.glyph_advance_px('X',20,400,"Pressure669_8"),20);
    require(counts[8] == 1);
    require(fr.face_for('Y',400,failed) != nullptr);
    require(counts[9] == 1);
    equal(fr.glyph_advance_px('X',20,400,"Pressure669_0"),20);
    require(counts[0] == 2); // Positive eviction policy is deliberately unchanged.
    equal(fr.get_glyph_shaped(pinned[0],20,400).advance,20);

    // Clearing removes failed entries too, including after registry-index
    // compaction. No shared URL/family/global negative cache can poison a new
    // entry, a new weight or a new document.
    fr.clear_webfonts();
    int fresh = 0;
    require(add("PressureBad669",second,fresh) == failed);
    equal(fr.measure_text("YYY",20,400,"PressureBad669"),120);
    require(fresh == 1 && counts[9] == 1);
    fr.clear_webfonts();
    for (int i = 0; i < 12; ++i) {
        int failure_loads = 0, success_loads = 0;
        add("Lifetime669",invalid,failure_loads);
        equal(fr.measure_text("XXX",20,400,"Lifetime669"),fr.measure_text("XXX",20));
        require(failure_loads == 1);
        fr.clear_webfonts();
        add("Lifetime669",first,success_loads);
        equal(fr.measure_text("XXX",20,400,"Lifetime669"),60);
        require(success_loads == 1);
        fr.clear_webfonts();
    }
    std::cout << "failed-webfont lifecycle: " << checks << " checks passed (ordered sources, terminal failure, cache pressure, fresh registrations)\n";
}
