// Phase 902, finding 902: Canvas `fontStretch` selects faces using their
// OpenType width class, and both measurement and painting use the selected face.
TEST(canvas_font_stretch_selects_width_classes_for_measurement_and_painting) {
    using namespace litebird;
    namespace fs = std::filesystem;

    std::size_t checks = 0;
    auto require = [&](bool condition) {
        ++checks;
        if (!condition) std::cerr << "Canvas font-stretch check " << checks << " failed\n";
        assert(condition);
    };

    const fs::path temp_root = fs::temp_directory_path() /
        ("litebird_canvas_font_stretch_902_" + std::to_string(::getpid()));
    std::error_code ignored;
    fs::remove_all(temp_root, ignored);
    fs::create_directories(temp_root);
    struct RemoveTempDirectory {
        fs::path path;
        ~RemoveTempDirectory() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }
    } remove_temp{temp_root};

    FontRenderer& fonts = FontRenderer::instance();
    struct RestoreFonts {
        FontRenderer& target;
        FontRenderer saved;
        explicit RestoreFonts(FontRenderer& renderer) : target(renderer), saved(std::move(renderer)) {
            renderer = saved;
        }
        ~RestoreFonts() { target = std::move(saved); }
    } restore_fonts(fonts);

    auto read_font = [&]() {
        std::ifstream input("tests/font/661-first.ttf", std::ios::binary | std::ios::ate);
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

    const std::vector<uint8_t> source = read_font();
    const auto [os2_offset, os2_length] = table(source, "OS/2");
    const auto [hhea_offset, hhea_length] = table(source, "hhea");
    const auto [hmtx_offset, hmtx_length] = table(source, "hmtx");
    require(os2_length >= 8 && hhea_length >= 36);
    const uint16_t metric_count = read_u16(source, hhea_offset + 34);
    require(metric_count > 0 && static_cast<std::size_t>(metric_count) * 4 <= hmtx_length);

    int family_id = FontRenderer::kNoFamily;
    for (const int width_class : {3, 5, 7}) {
        std::vector<uint8_t> bytes = source;
        write_u16(bytes, os2_offset + 6, static_cast<uint16_t>(width_class));
        // Distinct advances make the chosen face observable without depending
        // on host fonts: at 20px, classes 3/5/7 advance 26/30/34 pixels.
        const uint16_t advance_units = static_cast<uint16_t>(1000 + width_class * 100);
        for (uint16_t i = 0; i < metric_count; ++i) {
            write_u16(bytes, hmtx_offset + static_cast<std::size_t>(i) * 4, advance_units);
        }
        const fs::path path = temp_root / ("width-class-" + std::to_string(width_class) + ".ttf");
        {
            std::ofstream output(path, std::ios::binary);
            output.write(reinterpret_cast<const char*>(bytes.data()),
                         static_cast<std::streamsize>(bytes.size()));
            require(static_cast<bool>(output));
        }

        TrueTypeFont::Names names;
        require(TrueTypeFont::read_names(path.string(), names));
        require(names.width_class == width_class);
        const int registered = fonts.register_font_file(path.string());
        require(registered != FontRenderer::kNoFamily);
        if (family_id == FontRenderer::kNoFamily) family_id = registered;
        else require(registered == family_id);
    }

    TestPage page;
    JsInterpreter& js = page.js;
    js.eval("var c = document.createElement('canvas'); c.width = 180; c.height = 60;"
            "var ck = c.getContext('2d'); ck.font = '20px ListFirst661';");

    // The sparse family makes the directional CSS search observable at both
    // boundaries: a missing semi-condensed face prefers class 3 over normal,
    // while a missing semi-expanded face prefers class 7 over normal.
    struct StretchCase { const char* keyword; double two_glyph_width; };
    const StretchCase cases[] = {
        {"ultra-condensed", 52}, {"extra-condensed", 52}, {"condensed", 52},
        {"semi-condensed", 52}, {"normal", 60}, {"semi-expanded", 68},
        {"expanded", 68}, {"extra-expanded", 68}, {"ultra-expanded", 68},
    };
    for (const StretchCase& test : cases) {
        js.eval(std::string("ck.fontStretch = '") + test.keyword + "';");
        require(js.eval("ck.fontStretch").to_string() == test.keyword);
        const double width = js.eval("ck.measureText('XX').width").to_number();
        require(std::fabs(width - test.two_glyph_width) < 0.01);
    }

    // The stateful drawing path consumes the same selected advance: two glyphs
    // expose the pen movement, unlike a one-glyph ink-box comparison.
    js.eval("function inkRight(stretch) {"
            "var canvas = document.createElement('canvas'); canvas.width = 180; canvas.height = 60;"
            "var cx = canvas.getContext('2d'); cx.font = '20px ListFirst661';"
            "cx.fontStretch = stretch; cx.fillStyle = '#000'; cx.fillText('XX', 10, 35);"
            "var pixels = cx.getImageData(0, 0, 180, 60).data; var right = -1;"
            "for (var x = 0; x < 180; x++) { for (var y = 0; y < 60; y++) {"
            "if (pixels[(y * 180 + x) * 4 + 3] > 0) { right = x; break; } } } return right; }"
            "var condensedRight = inkRight('condensed');"
            "var normalRight = inkRight('normal');"
            "var expandedRight = inkRight('expanded');");
    require(js.eval("condensedRight < normalRight && normalRight < expandedRight").to_string() == "true");

    js.eval("ck.fontStretch = 'condensed'; ck.save(); ck.fontStretch = 'expanded'; ck.restore();");
    require(js.eval("ck.measureText('XX').width").to_number() == 52.0);
    js.eval("ck.fontStretch = 'wide';");
    require(js.eval("ck.fontStretch").to_string() == "condensed");
    js.eval("ck.reset(); ck.font = '20px ListFirst661';");
    require(js.eval("ck.fontStretch").to_string() == "normal");
    require(js.eval("ck.measureText('XX').width").to_number() == 60.0);

    std::cout << "Canvas font-stretch: " << checks
              << " checks passed (OS/2 width classes, directional matching, measurement, paint)\n";
}
