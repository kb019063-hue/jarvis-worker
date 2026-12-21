// Phase 1325, finding 1325: `font-stretch` was a computed value with no face
// behind it.
//
// Two halves of one property, both missing and both measured here:
//
//   * the cascade accepted `font-stretch`, inherited it, reset it with the
//     `font` shorthand and answered `getComputedStyle` with it -- and layout
//     measured and painted every run at the *normal* width, so a page that
//     asked for the condensed face of a family got the regular one;
//   * a `@font-face` rule's `font-stretch` descriptor was read as an unknown
//     descriptor and dropped, so every webfont was width class 5 and a family
//     served as three files was whichever file was registered last.
//
// The oracle is the face that was chosen, made observable without depending on
// what the host has installed: three faces are patched out of one test font,
// each with a different `OS/2.usWidthClass` *and* a different advance, so at
// 20px the widths of `font-stretch: condensed`, `normal` and `expanded` are
// 26, 30 and 34 pixels per glyph and a wrong face cannot coincidentally match.
// `tests/font/661-first.ttf` is the base, and the patching is the same byte
// surgery Phase 902's canvas suite does for `ctx.fontStretch`.
TEST(font_stretch_selects_the_face_the_page_asked_for) {
    using namespace litebird;
    namespace fs = std::filesystem;

    std::size_t checks = 0;
    auto require = [&](bool condition) {
        ++checks;
        if (!condition) std::cerr << "font-stretch check " << checks << " failed\n";
        assert(condition);
    };

    const fs::path temp_root = fs::temp_directory_path() /
        ("litebird_font_stretch_1325_" + std::to_string(::getpid()));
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

    // The registry is a process-wide singleton: give every other suite back
    // exactly the one it had, webfonts and loaded faces included.
    FontRenderer& fonts = FontRenderer::instance();
    struct RestoreFonts {
        FontRenderer& target;
        FontRenderer saved;
        explicit RestoreFonts(FontRenderer& renderer) : target(renderer), saved(std::move(renderer)) {
            renderer = saved;
        }
        ~RestoreFonts() { target = std::move(saved); }
    } restore_fonts(fonts);

    // --- the three faces ---------------------------------------------------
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

    // At 20px: class 3 advances 26px per glyph, class 5 30px, class 7 34px.
    std::unordered_map<int, std::vector<uint8_t>> width_class_bytes;
    std::unordered_map<int, float> two_glyph_width;
    for (const int width_class : {3, 5, 7}) {
        std::vector<uint8_t> bytes = source;
        write_u16(bytes, os2_offset + 6, static_cast<uint16_t>(width_class));
        const uint16_t advance_units = static_cast<uint16_t>(1000 + width_class * 100);
        for (uint16_t i = 0; i < metric_count; ++i) {
            write_u16(bytes, hmtx_offset + static_cast<std::size_t>(i) * 4, advance_units);
        }
        width_class_bytes[width_class] = bytes;
        two_glyph_width[width_class] = 2.0f * static_cast<float>(advance_units) * 20.0f / 1000.0f;
    }
    require(two_glyph_width[3] == 52.0f && two_glyph_width[5] == 60.0f && two_glyph_width[7] == 68.0f);

    auto data_url = [](const std::vector<uint8_t>& bytes) {
        std::string url = "data:font/ttf,";
        const char* hex = "0123456789ABCDEF";
        for (const auto c : bytes) {
            url += '%';
            url += hex[c >> 4];
            url += hex[c & 15];
        }
        return url;
    };

    // --- 1. the `@font-face` descriptor reaches the registry ----------------
    //
    // A page may serve one family from several files, and the descriptor is how
    // it says which file is which width: the file's own `OS/2` table is not
    // consulted for a webfont, because the rule is what the page means. So the
    // same three faces are registered by rules that name their width *and* the
    // files disagree with their rules on purpose below.
    fonts.clear_webfonts();
    {
        const std::string style =
            "@font-face{font-family:Row1325;src:url('" + data_url(width_class_bytes[3]) +
                "') format('truetype');font-stretch:condensed}" +
            "@font-face{font-family:Row1325;src:url('" + data_url(width_class_bytes[5]) +
                "') format('truetype');font-stretch:normal}" +
            "@font-face{font-family:Row1325;src:url('" + data_url(width_class_bytes[7]) +
                "') format('truetype');font-stretch:expanded}" +
            // A range makes one face answer every width in it (a variable
            // font's own axis would; this engine draws its default instance).
            "@font-face{font-family:Range1325;src:url('" + data_url(width_class_bytes[5]) +
                "') format('truetype');font-stretch:50% 200%}" +
            "@font-face{font-family:Pct1325;src:url('" + data_url(width_class_bytes[3]) +
                "') format('truetype');font-stretch:75%}" +
            // CSS Fonts 4 §2.4's grammar is `<percentage [0,∞]>`: a face may
            // say it is narrower than ultra-condensed or wider than
            // ultra-expanded, and Chromium 158 registers both. Only a negative
            // percentage (and a non-percentage) falls back to `normal`.
            "@font-face{font-family:Narrow1325;src:url('" + data_url(width_class_bytes[3]) +
                "') format('truetype');font-stretch:30%}" +
            "@font-face{font-family:Wide1325;src:url('" + data_url(width_class_bytes[7]) +
                "') format('truetype');font-stretch:300%}" +
            "@font-face{font-family:Neg1325;src:url('" + data_url(width_class_bytes[7]) +
                "') format('truetype');font-stretch:-10%}" +
            "@font-face{font-family:Bad21325;src:url('" + data_url(width_class_bytes[7]) +
                "') format('truetype');font-stretch:sideways}";
        auto doc = HtmlParser::parse("<!doctype html><style>" + style + "</style><div id=x>XX</div>");
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 400, 100);
        (void)resolver;

        auto facts_of = [&](const char* family) {
            const auto facts = fonts.family_face_facts(family);
            require(facts.size() >= 1);
            std::vector<std::pair<int, int>> ranges;
            for (const auto& f : facts) ranges.push_back({f.width_min_class, f.width_max_class});
            std::sort(ranges.begin(), ranges.end());
            return ranges;
        };
        require((facts_of("Row1325") ==
                 std::vector<std::pair<int, int>>{{3, 3}, {5, 5}, {7, 7}}));
        require((facts_of("Range1325") == std::vector<std::pair<int, int>>{{1, 9}}));
        require((facts_of("Pct1325") == std::vector<std::pair<int, int>>{{3, 3}}));
        require((facts_of("Narrow1325") == std::vector<std::pair<int, int>>{{1, 1}}));
        require((facts_of("Wide1325") == std::vector<std::pair<int, int>>{{9, 9}}));
        require((facts_of("Neg1325") == std::vector<std::pair<int, int>>{{5, 5}}));
        require((facts_of("Bad21325") == std::vector<std::pair<int, int>>{{5, 5}}));

        // --- 2. layout asks for it -----------------------------------------
        auto doc2 = HtmlParser::parse(
            "<!doctype html><style>" + style +
            "body{margin:0}div{font:20px Row1325;height:24px}"
            "#c{font-stretch:condensed}#n{font-stretch:normal}#e{font-stretch:expanded}"
            "#u{font-stretch:ultra-expanded}#uc{font-stretch:ultra-condensed}"
            "</style><div id=c>XX</div><div id=n>XX</div><div id=e>XX</div>"
            "<div id=u>XX</div><div id=uc>XX</div>");
        auto resolver2 = DocumentStyles::build_resolver(*doc2, nullptr, 800, 600);
        auto root2 = LayoutTree::build(doc2, resolver2, 800, 600);
        auto text_width = [&](const char* id) {
            auto el = doc2->get_element_by_id(id);
            require(bool(el));
            return laid_out_width(root2, el->first_child());
        };
        require(text_width("c") == two_glyph_width[3]);
        require(text_width("n") == two_glyph_width[5]);
        require(text_width("e") == two_glyph_width[7]);
        // A width no face covers takes the nearest one in the direction CSS
        // Fonts 4 §5.2 searches: wider first above normal, narrower first below.
        require(text_width("u") == two_glyph_width[7]);
        require(text_width("uc") == two_glyph_width[3]);

        // The same family served by descriptors that are not rungs at all:
        // 30% / 100% / 300% over the same three files, asked for at 30%, 0%,
        // 100% and 300%. Chromium 158 answers 52/60/68 for the three rung-less
        // requests and 52 for `0%`, which is the trial that sent this phase
        // back once already.
        const std::string ends =
            "@font-face{font-family:Ends1325;src:url('" + data_url(width_class_bytes[3]) +
                "') format('truetype');font-stretch:30%}" +
            "@font-face{font-family:Ends1325;src:url('" + data_url(width_class_bytes[5]) +
                "') format('truetype');font-stretch:100%}" +
            "@font-face{font-family:Ends1325;src:url('" + data_url(width_class_bytes[7]) +
                "') format('truetype');font-stretch:300%}";
        auto doc3 = HtmlParser::parse(
            "<!doctype html><style>" + ends +
            "body{margin:0}div{font:20px Ends1325;height:24px}"
            "#n30{font-stretch:30%}#n0{font-stretch:0%}#n100{font-stretch:100%}"
            "#n300{font-stretch:300%}</style>"
            "<div id=n30>XX</div><div id=n0>XX</div><div id=n100>XX</div><div id=n300>XX</div>");
        auto resolver3 = DocumentStyles::build_resolver(*doc3, nullptr, 800, 600);
        auto root3 = LayoutTree::build(doc3, resolver3, 800, 600);
        auto text_width3 = [&](const char* id) {
            auto el = doc3->get_element_by_id(id);
            require(bool(el));
            return laid_out_width(root3, el->first_child());
        };
        require(text_width3("n30") == two_glyph_width[3]);
        require(text_width3("n0") == two_glyph_width[3]);
        require(text_width3("n100") == two_glyph_width[5]);
        require(text_width3("n300") == two_glyph_width[7]);
    }

    // --- 3. paint asks for the same face --------------------------------
    {
        const std::string style =
            "@font-face{font-family:Row1325;src:url('" + data_url(width_class_bytes[3]) +
                "') format('truetype');font-stretch:condensed}" +
            "@font-face{font-family:Row1325;src:url('" + data_url(width_class_bytes[5]) +
                "') format('truetype');font-stretch:normal}";
        auto paint_right_edge = [&](const char* stretch) {
            auto doc = HtmlParser::parse(
                "<!doctype html><html><body style=\"margin:0;background:#fff\"><style>" + style +
                "</style><div style=\"color:#000;font-family:Row1325;font-size:20px;font-stretch:" +
                stretch + "\">XX</div></body></html>");
            auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 160.0f, 40.0f);
            auto root = LayoutTree::build(doc, resolver, 160.0f, 40.0f);
            const DisplayList list = DisplayList::build(root);
            int width_class = 0;
            for (const auto& command : list.commands()) {
                if (const auto* text = std::get_if<DrawTextCommand>(&command)) {
                    if (text->text == "XX") width_class = text->font_width_class;
                }
            }
            BitmapRenderer bitmap(160, 40);
            bitmap.render(list);
            int right = -1;
            for (int y = 0; y < 40; ++y) {
                for (int x = 0; x < 160; ++x) {
                    if (bitmap.get_pixel(x, y).r < 200) right = std::max(right, x);
                }
            }
            return std::pair<int, int>{width_class, right};
        };
        const auto [class_c, right_c] = paint_right_edge("condensed");
        const auto [class_n, right_n] = paint_right_edge("normal");
        require(class_c == 3 && class_n == 5);
        // Two glyphs at a 26px advance are four pixels narrower than two at
        // 30px, and the ink of `X` stops a pixel short of the advance on both:
        // the painted runs differ by four columns (45 against 49, measured).
        require(right_c >= 0 && right_n >= right_c + 4);
    }

    // --- 4. a host face is asked for its own `OS/2.usWidthClass` ------------
    //
    // The other half of the same property: a family the host declares, matched
    // by the width class the file states rather than by a descriptor. This is
    // the path `font-family: DejaVu Sans Condensed` would take if the host had
    // one, and the path the canvas suite's `ctx.fontStretch` already takes.
    fonts.clear_webfonts();
    int host_family = FontRenderer::kNoFamily;
    for (const int width_class : {3, 5, 7}) {
        const fs::path path = temp_root / ("width-class-" + std::to_string(width_class) + ".ttf");
        {
            std::ofstream output(path, std::ios::binary);
            output.write(reinterpret_cast<const char*>(width_class_bytes[width_class].data()),
                         static_cast<std::streamsize>(width_class_bytes[width_class].size()));
            require(static_cast<bool>(output));
        }
        const int registered = fonts.register_font_file(path.string());
        require(registered != FontRenderer::kNoFamily);
        if (host_family == FontRenderer::kNoFamily) host_family = registered;
        else require(registered == host_family);
    }
    {
        auto doc = HtmlParser::parse(
            "<!doctype html><style>body{margin:0}div{font:20px ListFirst661;height:24px}"
            "#c{font-stretch:condensed}#n{font-stretch:normal}#e{font-stretch:expanded}"
            "#s{font-stretch:semi-condensed}#x{font-stretch:ultra-expanded}"
            "#narrow{font-stretch:30%}#zero{font-stretch:0%}#wide{font-stretch:300%}"
            "</style><div id=c>XX</div><div id=n>XX</div><div id=e>XX</div>"
            "<div id=s>XX</div><div id=x>XX</div><div id=narrow>XX</div>"
            "<div id=zero>XX</div><div id=wide>XX</div>");
        auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        auto root = LayoutTree::build(doc, resolver, 800, 600);
        auto text_width = [&](const char* id) {
            auto el = doc->get_element_by_id(id);
            require(bool(el));
            return laid_out_width(root, el->first_child());
        };
        require(text_width("c") == two_glyph_width[3]);
        require(text_width("n") == two_glyph_width[5]);
        require(text_width("e") == two_glyph_width[7]);
        // A rung the family has no face on: 87.5% (class 4) is below normal, so
        // the narrower class 3 answers before the wider class 5 does.
        require(text_width("s") == two_glyph_width[3]);
        require(text_width("x") == two_glyph_width[7]);
        // Below `ultra-condensed` and above `ultra-expanded` are widths a page
        // may ask for (`<percentage [0,∞]>`), and they take the end rungs.
        require(text_width("narrow") == two_glyph_width[3]);
        require(text_width("zero") == two_glyph_width[3]);
        require(text_width("wide") == two_glyph_width[7]);
    }

    // --- 5. the cascade's own semantics ------------------------------------
    {
        auto doc = HtmlParser::parse(R"(<!doctype html><style>
            body{margin:0}
            #outer{font-stretch:condensed}
            #inh{}
            #pct{font-stretch:68.75%}
            #tie_wide{font-stretch:118.75%}
            #bad{font-stretch:-10%}
            #low{font-stretch:50%}
            #high{font-stretch:200%}
            #sh{font:condensed 20px serif}
            #sh_reset{font:20px serif}
            #all{all:unset}
            #init{font-stretch:initial}
            #zero{font-stretch:0%}
            #narrow{font-stretch:30%}
            #wide{font-stretch:300%}
        </style>
        <div id="outer"><div id="inh">x</div><div id="pct">x</div>
          <div id="tie_wide">x</div><div id="bad">x</div><div id="low">x</div>
          <div id="high">x</div><div id="sh">x</div><div id="sh_reset">x</div>
          <div id="all">x</div><div id="init">x</div><div id="zero">x</div>
          <div id="narrow">x</div><div id="wide">x</div></div>)");
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        auto root = LayoutTree::build(doc, resolver, 800, 600);
        std::function<std::shared_ptr<LayoutBox>(const std::shared_ptr<LayoutBox>&, const std::string&)> find =
            [&](const std::shared_ptr<LayoutBox>& box, const std::string& id) -> std::shared_ptr<LayoutBox> {
                if (!box) return nullptr;
                if (box->node && box->node->is_element() &&
                    box->node->as_element()->get_attribute("id") == id) return box;
                for (const auto& child : box->children) if (auto found = find(child, id)) return found;
                return nullptr;
            };
        auto width_class_of = [&](const char* id) {
            auto box = find(root, id);
            require(bool(box));
            return box->style->font_width_class();
        };
        require(width_class_of("outer") == 3);
        require(width_class_of("inh") == 3);          // inherited
        // 68.75% is exactly halfway between 62.5% (2) and 75% (3), and a tie
        // below normal goes to the narrower rung.
        require(width_class_of("pct") == 2);
        require(width_class_of("tie_wide") == 7);     // halfway above normal goes wider
        require(width_class_of("bad") == 3);          // negative: dropped, inherited
        // `<percentage [0,∞]>`: 0% and 30% are narrower than the ladder's
        // first rung and 300% is wider than its last, and all three are legal.
        require(width_class_of("zero") == 1);
        require(width_class_of("narrow") == 1);
        require(width_class_of("wide") == 9);
        require(width_class_of("low") == 1);
        require(width_class_of("high") == 9);
        require(width_class_of("sh") == 3);           // `font: condensed 20px serif`
        require(width_class_of("sh_reset") == 5);     // the shorthand resets it
        require(width_class_of("all") == 3);          // `all: unset` inherits
        require(width_class_of("init") == 5);         // `initial` is normal
        // The shorthand read the keyword as a width and not as the first word
        // of the family list.
        require(find(root, "sh")->style->font_family == "serif");

        // The script-facing computed value has been right since before this
        // phase, and must stay in step with the one layout uses: it is the same
        // property, and a page that reads 68.75% back must also be laid out at
        // the width that percentage selects.
        TestPage page(TestPage::WithUrl{});
        page.load(R"(<!doctype html><style>#a{font-stretch:68.75%}#b{font-stretch:condensed}
                    #c{font-stretch:300%}#d{font-stretch:-10%}</style>
                    <div id="a">x</div><div id="b">x</div><div id="c">x</div><div id="d">x</div>)");
        require(page.js.eval("getComputedStyle(document.getElementById('a')).fontStretch").to_string() == "68.75%");
        require(page.js.eval("getComputedStyle(document.getElementById('b')).fontStretch").to_string() == "75%");
        // A percentage past the ladder is still the computed value; a negative
        // one is not a declaration and the initial value stands.
        require(page.js.eval("getComputedStyle(document.getElementById('c')).fontStretch").to_string() == "300%");
        require(page.js.eval("getComputedStyle(document.getElementById('d')).fontStretch").to_string() == "100%");
    }

    fonts.clear_webfonts();
    std::cout << "font-stretch: " << checks
              << " checks passed (descriptor ranges, host OS/2 width classes, layout widths, "
                 "inheritance, the `font` shorthand, painted runs)\n";
}
