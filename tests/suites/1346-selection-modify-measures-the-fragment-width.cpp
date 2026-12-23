// Phase 1346, finding 1346: Selection.modify measured caret columns at the
// normal font width even when the inline fragment selected another face.
//
// The text fragments and their computed `font-stretch` values already reach
// layout. Selection.modify's line-movement geometry has its own FontRenderer
// measurements in DomTraversalBindings.cpp, and each omitted the fragment's
// width class. Three faces patched from 661-first.ttf make the mismatch
// observable: at 20px, a glyph advances 26px in class 3, 30px in class 5 and
// 34px in class 7.
TEST(selection_modify_measures_each_fragments_font_width) {
    using namespace litebird;

    std::size_t checks = 0;
    auto require = [&](bool condition) {
        ++checks;
        if (!condition) std::cerr << "selection font-width check " << checks << " failed\n";
        assert(condition);
    };

    FontRenderer& fonts = FontRenderer::instance();
    struct RestoreFonts {
        FontRenderer& target;
        FontRenderer saved;
        explicit RestoreFonts(FontRenderer& renderer) : target(renderer), saved(std::move(renderer)) {
            renderer = saved;
        }
        ~RestoreFonts() { target = std::move(saved); }
    } restore_fonts(fonts);
    fonts.clear_webfonts();

    auto read_file = [&](const std::string& path) {
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        require(static_cast<bool>(input));
        const std::streamsize size = input.tellg();
        require(size > 0);
        std::vector<uint8_t> bytes(static_cast<std::size_t>(size));
        input.seekg(0, std::ios::beg);
        input.read(reinterpret_cast<char*>(bytes.data()), size);
        require(static_cast<bool>(input));
        return bytes;
    };
    auto read_u16 = [&](const std::vector<uint8_t>& bytes, std::size_t offset) {
        require(offset + 2 <= bytes.size());
        return static_cast<uint16_t>((static_cast<uint16_t>(bytes[offset]) << 8) | bytes[offset + 1]);
    };
    auto write_u16 = [&](std::vector<uint8_t>& bytes, std::size_t offset, uint16_t value) {
        require(offset + 2 <= bytes.size());
        bytes[offset] = static_cast<uint8_t>(value >> 8);
        bytes[offset + 1] = static_cast<uint8_t>(value);
    };
    auto table = [&](const std::vector<uint8_t>& bytes, const char* tag) {
        require(bytes.size() >= 12);
        const uint16_t count = read_u16(bytes, 4);
        require(12u + static_cast<std::size_t>(count) * 16u <= bytes.size());
        for (uint16_t i = 0; i < count; ++i) {
            const std::size_t record = 12u + static_cast<std::size_t>(i) * 16u;
            if (std::memcmp(bytes.data() + record, tag, 4) != 0) continue;
            const uint32_t offset = (uint32_t(bytes[record + 8]) << 24) |
                                    (uint32_t(bytes[record + 9]) << 16) |
                                    (uint32_t(bytes[record + 10]) << 8) | bytes[record + 11];
            const uint32_t length = (uint32_t(bytes[record + 12]) << 24) |
                                    (uint32_t(bytes[record + 13]) << 16) |
                                    (uint32_t(bytes[record + 14]) << 8) | bytes[record + 15];
            require(static_cast<std::size_t>(offset) + length <= bytes.size());
            return std::pair<std::size_t, std::size_t>{offset, length};
        }
        require(false);
        return std::pair<std::size_t, std::size_t>{0, 0};
    };

    const std::vector<uint8_t> source = read_file("tests/font/661-first.ttf");
    const auto [os2_offset, os2_length] = table(source, "OS/2");
    const auto [hhea_offset, hhea_length] = table(source, "hhea");
    const auto [hmtx_offset, hmtx_length] = table(source, "hmtx");
    require(os2_length >= 8 && hhea_length >= 36);
    const uint16_t metric_count = read_u16(source, hhea_offset + 34);
    require(metric_count > 0 && static_cast<std::size_t>(metric_count) * 4 <= hmtx_length);

    std::map<int, std::vector<uint8_t>> width_faces;
    for (const int width_class : {3, 5, 7}) {
        std::vector<uint8_t> bytes = source;
        write_u16(bytes, os2_offset + 6, static_cast<uint16_t>(width_class));
        const uint16_t advance_units = static_cast<uint16_t>(1000 + width_class * 100);
        for (uint16_t i = 0; i < metric_count; ++i) {
            write_u16(bytes, hmtx_offset + static_cast<std::size_t>(i) * 4, advance_units);
        }
        width_faces.emplace(width_class, std::move(bytes));
    }

    auto data_url = [](const std::vector<uint8_t>& bytes) {
        std::string url = "data:font/ttf,";
        const char* hex = "0123456789ABCDEF";
        for (const uint8_t c : bytes) {
            url += '%';
            url += hex[c >> 4];
            url += hex[c & 15];
        }
        return url;
    };

    const std::string family = "SelectionWidth1346";
    const std::string faces =
        "@font-face{font-family:" + family + ";src:url('" + data_url(width_faces.at(3)) +
            "') format('truetype');font-stretch:condensed}" +
        "@font-face{font-family:" + family + ";src:url('" + data_url(width_faces.at(5)) +
            "') format('truetype');font-stretch:normal}" +
        "@font-face{font-family:" + family + ";src:url('" + data_url(width_faces.at(7)) +
            "') format('truetype');font-stretch:expanded}";

    // Register the synthetic faces directly, the same way Phase 1325 tests
    // their descriptor and advances. TestPage's Selection.modify call builds
    // its own layout resolver but does not need to own these fixtures.
    auto font_doc = HtmlParser::parse("<!doctype html><style>" + faces + "</style>");
    auto font_resolver = DocumentStyles::build_resolver(*font_doc, nullptr, 800, 600);
    (void)font_resolver;
    const auto facts = fonts.family_face_facts(family);
    require(facts.size() == 3);
    require(fonts.measure_text("XX", 20, 400, family, false, false, 3) == 52.0f);
    require(fonts.measure_text("XX", 20, 400, family, false, false, 5) == 60.0f);
    require(fonts.measure_text("XX", 20, 400, family, false, false, 7) == 68.0f);

    TestPage page(TestPage::WithUrl{});
    page.load("<!doctype html><html><head><style>"
              "html,body{margin:0}"
              "#p1,#p2,#p3{font-family:" + family + ";font-size:20px;line-height:24px;white-space:nowrap}"
              "#pre1{font-stretch:expanded}#from1{font-stretch:condensed}#to1{font-stretch:normal}"
              "#from2{font-stretch:normal}"
              "#pre2{font-stretch:condensed;color:red}#to2{font-stretch:condensed;color:blue}"
              "#from3{font-stretch:normal;font-size:12px}#pre3{font-stretch:condensed;color:red}"
              "#to3{font-stretch:condensed;color:blue}"
              "</style></head><body>"
              "<div id=p1><span id=pre1>X</span><span id=from1>XXXXX</span><br><span id=to1>XXXXXXXX</span></div>"
              "<div id=p2><span id=from2>XXXXX</span><br><span id=pre2>XX</span><span id=to2>XXXXXXXX</span></div>"
              "<div id=p3><span id=from3>XXXX</span><br><span id=pre3>XX</span><span id=to3>XXXXXXXX</span></div>"
              "</body></html>");

    require(page.js.eval("getComputedStyle(document.getElementById('from1')).fontStretch").to_string() == "75%");
    require(page.js.eval("getComputedStyle(document.getElementById('to1')).fontStretch").to_string() == "100%");

    // The previous fragment is expanded (34px); the caret is five letters
    // into a condensed fragment (5 * 26px). Its true column is 164px, which
    // maps to offset 5 on the normal-width target line. Measuring both source
    // fragments at class 5 instead gives 180px and incorrectly lands at 6.
    require(page.js.eval(
        "var s=getSelection(), a=document.getElementById('from1').firstChild, b=document.getElementById('to1').firstChild;"
        "s.collapse(a,5);s.modify('move','forward','line');"
        "String(s.focusNode===b)+':'+s.focusOffset").to_string() == "true:5");

    // The destination line begins with two condensed letters, then a separate
    // condensed fragment. With the source caret at 150px, correct target
    // fragment geometry lands at offset 4; normal-width fragment widths would
    // put the second fragment at 60px and land at offset 3.
    require(page.js.eval(
        "var s=getSelection(), a=document.getElementById('from2').firstChild, b=document.getElementById('to2').firstChild;"
        "s.collapse(a,5);s.modify('move','forward','line');"
        "String(s.focusNode===b)+':'+s.focusOffset").to_string() == "true:4");

    // A font-size 12px normal source advances 18px per glyph: offset 4 is at
    // 72px. The target's first condensed fragment is 52px wide, so 72px maps
    // to offset 1 in the next fragment (x=78), not offset 0 (x=52). This
    // catches the running x origin used by line_points across fragments.
    require(page.js.eval(
        "var s=getSelection(), a=document.getElementById('from3').firstChild, b=document.getElementById('to3').firstChild;"
        "s.collapse(a,4);s.modify('move','forward','line');"
        "String(s.focusNode===b)+':'+s.focusOffset").to_string() == "true:1");

    std::cout << "Phase 1346: " << checks
              << " checks passed (fragment widths in Selection.modify line movement)\n";
}
