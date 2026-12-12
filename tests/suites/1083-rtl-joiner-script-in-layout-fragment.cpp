// Phase 1083, finding 1083: RTL joiner and default-ignorable script context
// across layout fragments, bidi splits, PaintCommand, FloatTable, and Canvas2D.
TEST(rtl_joiner_preserves_script_in_layout_fragments) {
    using namespace litebird;

    auto read_bytes = [](const std::string& path) {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        assert(f);
        const auto n = f.tellg();
        assert(n > 0);
        std::vector<uint8_t> buf(static_cast<std::size_t>(n));
        f.seekg(0);
        f.read(reinterpret_cast<char*>(buf.data()), n);
        assert(f);
        return buf;
    };

    const auto base_bytes = read_bytes("tests/font/927-base.ttf");
    const auto consume_space_bytes = read_bytes("tests/font/977-consume-space.ttf");
    const auto consume_no_space_bytes = read_bytes("tests/font/977-consume-no-space.ttf");
    const auto no_space_bytes = read_bytes("tests/font/977-no-space.ttf");

    auto& fr = FontRenderer::instance();
    struct Restore {
        FontRenderer& target;
        FontRenderer saved;
        explicit Restore(FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
        ~Restore() { target = std::move(saved); }
    } restore(fr);

    auto reset_fonts = [&] {
        fr.clear_webfonts();
        fr.set_fallbacks({});
        auto* regular = const_cast<TrueTypeFont*>(fr.face_for('X', 400));
        assert(regular && regular->load_memory(base_bytes));
        auto* bold = const_cast<TrueTypeFont*>(fr.face_for('X', 700));
        if (bold && bold != regular) assert(bold->load_memory(base_bytes));
    };

    struct InkStats {
        int black_area{0};
        int x_extent{0};
    };

    auto render_html = [&](const std::string& family, const std::string& body_html,
                           int w = 240, int h = 80, const std::string& extra_css = "") {
        auto doc = HtmlParser::parse(
            "<!doctype html><meta charset=utf-8><style>"
            "body{margin:0;background:#fff;color:#000;font-size:20px;line-height:40px;"
            "font-family:" + family + ";}"
            "div,span,bdi,bdo,td{font-family:" + family + ";font-size:20px;}" +
            extra_css + "</style><body>" + body_html + "</body>");
        StyleResolver sr = DocumentStyles::build_resolver(*doc, nullptr,
                                                          static_cast<float>(w),
                                                          static_cast<float>(h));
        auto root = LayoutTree::build(doc, sr, static_cast<float>(w), static_cast<float>(h));
        assert(root != nullptr);
        const DisplayList dl = DisplayList::build(root);
        BitmapRenderer bmp(w, h);
        bmp.render(dl);
        int black = 0;
        int min_x = w;
        int max_x = -1;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const Color c = bmp.get_pixel(x, y);
                if (c.r == 0 && c.g == 0 && c.b == 0 && c.a == 255) {
                    ++black;
                    min_x = std::min(min_x, x);
                    max_x = std::max(max_x, x);
                }
            }
        }
        InkStats stats;
        stats.black_area = black;
        stats.x_extent = (max_x >= min_x) ? (max_x - min_x + 1) : 0;
        return std::tuple<InkStats, DisplayList, std::shared_ptr<LayoutBox>, std::shared_ptr<Document>>{
            stats, dl, root, doc};
    };

    auto find_box_by_id = [](const std::shared_ptr<LayoutBox>& root,
                             const std::shared_ptr<Document>& doc,
                             const char* id) -> std::shared_ptr<LayoutBox> {
        auto el = doc->get_element_by_id(id);
        if (!el) return {};
        auto walk = [&](auto&& self, const std::shared_ptr<LayoutBox>& box) -> std::shared_ptr<LayoutBox> {
            if (!box) return {};
            if (box->node == el) return box;
            for (const auto& ch : box->children) {
                if (auto found = self(self, ch)) return found;
            }
            return {};
        };
        return walk(walk, root);
    };

    constexpr uint32_t kTagHebr =
        (uint32_t('h') << 24) | (uint32_t('e') << 16) | (uint32_t('b') << 8) | uint32_t('r');
    constexpr uint32_t kTagArab =
        (uint32_t('a') << 24) | (uint32_t('r') << 16) | (uint32_t('a') << 8) | uint32_t('b');
    constexpr uint32_t kTagLatn =
        (uint32_t('l') << 24) | (uint32_t('a') << 16) | (uint32_t('t') << 8) | uint32_t('n');

    // ---- 1. Helper contracts: `is_strong_script_tag` & `strong_script_endpoints` ----
    {
        assert(!FontRenderer::is_strong_script_tag(0u));
        assert(!FontRenderer::is_strong_script_tag(1u));
        assert(!FontRenderer::is_strong_script_tag(FontRenderer::kDfltScriptTag));
        assert(!FontRenderer::is_strong_script_tag(FontRenderer::kZzzzScriptTag));
        assert(FontRenderer::is_strong_script_tag(kTagHebr));
        assert(FontRenderer::is_strong_script_tag(kTagLatn));

        const auto none = FontRenderer::strong_script_endpoints("123 \u200d\u034f!");
        assert(none.first == 0u && none.second == 0u);
        const auto hebr = FontRenderer::strong_script_endpoints("\u034f\u05d0 123 \u200d");
        assert(hebr.first == kTagHebr && hebr.second == kTagHebr);
        const auto mixed = FontRenderer::strong_script_endpoints(" \u200dA\u05d0\u0628 ");
        assert(mixed.first == kTagLatn && mixed.second == kTagArab);
    }

    // ---- 2. The 10 Row-141 RTL joiner fragment cases + CGJ/ZWNJ + Latin positive control ----
    for (int font_idx = 0; font_idx < 2; ++font_idx) {
        reset_fonts();
        const char* fam = font_idx == 0 ? "fconsume" : "fconsumenosp";
        const auto& bytes = font_idx == 0 ? consume_space_bytes : consume_no_space_bytes;
        fr.register_webfont(fam, {[&bytes] { return bytes; }});

        // All 5 RTL scripts with trailing ZWJ (`\u200d`): Hebrew, Arabic, Syriac, N'Ko, Thaana.
        const char* rtl_bases[] = {"\u05d0", "\u0628", "\u0712", "\u07ca", "\u0780"};
        for (const char* base : rtl_bases) {
            const std::string text = std::string(base) + "\u200d";
            const auto [ink, dl, root, doc] = render_html(
                fam, std::string("<div id=t>") + text + "</div>");
            assert(ink.black_area == 160);
            assert(ink.x_extent == 10);
            auto box = find_box_by_id(root, doc, "t");
            assert(box && box->line_boxes.size() == 1);
            float w = 0.0f;
            for (const auto& frag : box->line_boxes[0].fragments) w += frag.rect.width;
            assert(std::fabs(w - 20.0f) < 0.01f);
            bool saw_cmd = false;
            for (const auto& cmd : dl.commands()) {
                if (const auto* dt = std::get_if<DrawTextCommand>(&cmd)) {
                    saw_cmd = true;
                    assert(dt->script_context != kTagLatn);
                }
            }
            assert(saw_cmd);
        }

        // Trailing CGJ (`\u034f`) and ZWNJ (`\u200c`) on RTL also suppress `latn` `ccmp`.
        for (const char* ign : {"\u034f", "\u200c"}) {
            const auto [ink, dl, root, doc] = render_html(
                fam, std::string("<div id=t>\u05d0") + ign + "</div>");
            assert(ink.black_area == 160);
            assert(ink.x_extent == 10);
        }

        // Latin positive control: `"A\u200d"`, `"A\u200c"`, `"A\u034f"` still execute `latn` `ccmp`.
        for (const char* latn_case : {"A\u200d", "A\u200c", "A\u034f"}) {
            const auto [ink, dl, root, doc] = render_html(
                fam, std::string("<div id=t>") + latn_case + "</div>");
            assert(ink.black_area == 356);
            auto box = find_box_by_id(root, doc, "t");
            assert(box && box->line_boxes.size() == 1);
            float w = 0.0f;
            for (const auto& frag : box->line_boxes[0].fragments) w += frag.rect.width;
            assert(std::fabs(w - 48.0f) < 0.01f);
        }
    }

    // Unsubstituted no-space font keeps Phase 977 zero-width deletion in both Latin and RTL.
    {
        reset_fonts();
        fr.register_webfont("fnosp", {[&] { return no_space_bytes; }});
        for (const char* text : {"A\u200d", "\u05d0\u200d"}) {
            const auto [ink, dl, root, doc] = render_html(
                "fnosp", std::string("<div id=t>") + text + "</div>");
            assert(ink.black_area == 160);
            assert(ink.x_extent == 10);
        }
    }

    // ---- 3. Cross-fragment inline propagation (`<span>`, `<bdi>`, `<br>`, whitespace, leading CGJ) ----
    {
        reset_fonts();
        fr.register_webfont("fc1083", {[&] { return consume_space_bytes; }});

        // Trailing ignorable in a sibling `<span>` inherits preceding RTL script.
        for (const char* html_case : {
                 "<div id=t><span>\u05d0</span>\u200d</div>",
                 "<div id=t>\u05d0<span>\u200d</span></div>",
                 "<div id=t><span>\u0628</span><span>\u200d</span></div>",
                 "<div id=t><span>\u05d0</span><span>\u200c</span></div>",
                 "<div id=t><span>\u05d0</span><span>\u034f</span></div>",
                 // Leading `CGJ`/`ZWJ` before RTL (including Bidi W1 NSM LTR-split `\u034f\u05d0`)
                 "<div id=t>\u034f\u05d0</div>",
                 "<div id=t>\u200d\u05d0</div>",
                 "<div id=t><span>\u200d</span>\u05d0</div>",
                 "<div id=t><span>\u034f</span>\u05d0</div>",
                 "<div id=t style='white-space:pre'>\u034f \u05d0</div>",
                 "<div id=t style='white-space:pre'>\u200d \u05d0</div>",
                 // Across `<br>` and `<bdi>`
                 "<div id=t>\u05d0<br>\u200d</div>",
                 "<div id=t><bdi>\u200d</bdi>\u05d0</div>",
                 "<div id=t><bdi>\u05d0</bdi>\u200d</div>",
                 // Inline-block (`U+FFFC`) and empty spans are transparent between `\u05d0` and `\u200d`
                 "<div id=t>\u05d0<span style='display:inline-block;width:0;height:0'></span>\u200d</div>",
                 "<div id=t>\u05d0<span></span>\u200d</div>",
                 "<div id=t>\u05d0 \u200d</div>",
             }) {
            const auto [ink, dl, root, doc] = render_html("fc1083", html_case, 240, 100);
            assert(ink.black_area == 160);
            assert(ink.x_extent == 10);
        }

        // Mixed LTR -> joiner -> RTL keeps preceding `Latn` (`alt` visible: 160+196+160 = 516).
        for (const char* html_case : {
                 "<div id=t>A\u200d\u05d0</div>",
                 "<div id=t>A<span>\u200d</span>\u05d0</div>",
                 "<div id=t><span>A</span>\u200d\u05d0</div>",
                 "<div id=t>A \u200d\u05d0</div>",
                 "<div id=t dir=rtl>A<span>\u200d</span>\u05d0</div>",
             }) {
            const auto [ink, dl, root, doc] = render_html("fc1083", html_case, 400, 80);
            assert(ink.black_area == 516);
        }

        // Mixed RTL -> joiner -> LTR keeps preceding `Hebr` (`0px`, only `\u05d0` + `A` = 320).
        for (const char* html_case : {
                 "<div id=t>\u05d0\u200dA</div>",
                 "<div id=t>\u05d0<span>\u200d</span>A</div>",
                 "<div id=t>\u05d0 \u200dA</div>",
                 "<div id=t dir=rtl>\u05d0<span>\u200d</span>A</div>",
             }) {
            const auto [ink, dl, root, doc] = render_html("fc1083", html_case, 400, 80);
            assert(ink.black_area == 320);
        }

        // Latin across `<br>` still propagates `Latn` (`356` black pixels).
        {
            const auto [ink, dl, root, doc] = render_html("fc1083", "<div>A<br>\u200d</div>", 240, 120);
            assert(ink.black_area == 356);
        }

        // Block boundaries isolate script context: standalone `\u200d` gets `DFLT`, `0` ink.
        for (const char* html_case : {
                 "<div>\u200d</div>",
                 "<div>A</div><div>\u200d</div>",
                 "<div>\u05d0</div><div>\u200d</div>",
             }) {
            const auto [ink, dl, root, doc] = render_html("fc1083", html_case, 240, 120);
            const int expected = std::string(html_case).find("<div>\u200d</div>") == 0 ? 0 : 160;
            assert(ink.black_area == expected);
        }

        // Phase 1035 `<bdo dir="rtl">` cluster behavior stays intact (`356` ink on `A\u200d`).
        {
            const auto [ink, dl, root, doc] = render_html("fc1083", "<bdo dir=rtl>A\u200d</bdo>");
            assert(ink.black_area == 356);
        }
    }

    // ---- 4. Flex, `fit-content`, floats, tables (`FloatTableLayout::max_content_width`), and `dir="rtl"` ----
    {
        reset_fonts();
        fr.register_webfont("fc1083", {[&] { return consume_space_bytes; }});

        // Flex items use `max_content_width` directly as auto `flex-basis`, proving
        // cross-`<span>` propagation in `FloatTableLayout::max_content_width`;
        // `fit-content` and `float:left` with two words keep `min_content < max_content`.
        {
            const auto [ink, dl, root, doc] = render_html(
                "fc1083",
                "<div style='display:flex'>"
                "  <div id=flex_hebr><span>\u05d0</span><span>\u200d</span></div>"
                "  <div id=flex_latn><span>A</span><span>\u200d</span></div>"
                "</div>"
                "<div id=fit_hebr style='width:fit-content'>\u05d0\u05d0\u05d0\u05d0\u05d0 \u05d0\u200d</div>"
                "<div id=fit_latn style='width:fit-content'>AAAAA A\u200d</div>"
                "<div id=flt style='float:left'>\u05d0\u05d0\u05d0\u05d0\u05d0 \u05d0\u200d</div>"
                "<table><tr><td id=cell><span>\u05d0</span><span>\u200d</span></td></tr></table>",
                400, 300);
            auto flex_h = find_box_by_id(root, doc, "flex_hebr");
            auto flex_l = find_box_by_id(root, doc, "flex_latn");
            auto fit_h = find_box_by_id(root, doc, "fit_hebr");
            auto fit_l = find_box_by_id(root, doc, "fit_latn");
            auto flt = find_box_by_id(root, doc, "flt");
            auto cell = find_box_by_id(root, doc, "cell");
            assert(flex_h && std::fabs(flex_h->dimensions.content.width - 20.0f) < 0.01f);
            assert(flex_l && std::fabs(flex_l->dimensions.content.width - 48.0f) < 0.01f);
            // 5*20 + 12 (space) + 20 = 132px vs 5*20 + 12 + 48 = 160px (`min_content` = 110px).
            assert(fit_h && std::fabs(fit_h->dimensions.content.width - 132.0f) < 0.01f);
            assert(fit_l && std::fabs(fit_l->dimensions.content.width - 160.0f) < 0.01f);
            assert(flt && std::fabs(flt->dimensions.content.width - 132.0f) < 0.01f);
            assert(cell && cell->line_boxes.size() == 1);
            float cell_w = 0.0f;
            for (const auto& f : cell->line_boxes[0].fragments) cell_w += f.rect.width;
            assert(std::fabs(cell_w - 20.0f) < 0.01f);
            (void)ink;
            (void)dl;
        }

        // Bidi-split X9-removed standalone fragment in `dir="rtl"` preserves `Hebr` context.
        {
            const auto [ink, dl, root, doc] = render_html(
                "fc1083", "<div id=t dir=rtl>\u05d0<span>\u200d</span></div>");
            assert(ink.black_area == 160);
            auto box = find_box_by_id(root, doc, "t");
            assert(box && box->line_boxes.size() == 1);
            bool saw_x9_piece = false;
            for (const auto& frag : box->line_boxes[0].fragments) {
                if (frag.text == "\u200d") {
                    saw_x9_piece = true;
                    assert(frag.script_context == kTagHebr);
                    assert(std::fabs(frag.rect.width) < 0.01f);
                }
            }
            assert(saw_x9_piece);
        }
    }

    // ---- 5. `Canvas2D` `measureText` & `fillText` across RTL/LTR/bidi/`U+200E`/`U+034F` splits ----
    {
        reset_fonts();
        fr.register_webfont("fc1083", {[&] { return consume_space_bytes; }});

        TestPage page(TestPage::WithUrl{});
        page.load("<!doctype html><html><body><canvas id=c width=200 height=80></canvas></body></html>");
        page.js.eval(R"JS(
            var c = document.getElementById('c');
            var g = c.getContext('2d');
            g.font = '20px fc1083';
            g.fillStyle = '#000';
            function mw(s) { return Math.round(g.measureText(s).width * 100) / 100; }
            function inkBlack(s) {
                g.clearRect(0, 0, 200, 80);
                g.fillText(s, 30, 50);
                var d = g.getImageData(0, 0, 200, 80).data;
                var n = 0;
                for (var i = 0; i < d.length; i += 4) {
                    if (d[i] === 0 && d[i + 1] === 0 && d[i + 2] === 0 && d[i + 3] === 255) ++n;
                }
                return n;
            }
        )JS");
        assert(page.js.eval("mw('\u200d')").to_string() == "0");
        assert(page.js.eval("inkBlack('\u200d')").to_string() == "0");
        assert(page.js.eval("mw('\u05d0\u200d')").to_string() == "20");
        assert(page.js.eval("inkBlack('\u05d0\u200d')").to_string() == "160");
        assert(page.js.eval("mw('\u05d0\u200d\u0628')").to_string() == "40");
        assert(page.js.eval("inkBlack('\u05d0\u200d\u0628')").to_string() == "320");
        assert(page.js.eval("mw('\u034f\u05d0')").to_string() == "20");
        assert(page.js.eval("inkBlack('\u034f\u05d0')").to_string() == "160");
        assert(page.js.eval("mw('\u05d0\u200e\u200d')").to_string() == "20");
        assert(page.js.eval("inkBlack('\u05d0\u200e\u200d')").to_string() == "160");
        assert(page.js.eval("mw('\u200d\u200e\u05d0')").to_string() == "20");
        assert(page.js.eval("inkBlack('\u200d\u200e\u05d0')").to_string() == "160");
        assert(page.js.eval("mw('A\u200e\u200d\u05d0')").to_string() == "68");
        assert(page.js.eval("inkBlack('A\u200e\u200d\u05d0')").to_string() == "516");
        assert(page.js.eval("mw('\u05d0\u200e\u200dA')").to_string() == "40");
        assert(page.js.eval("inkBlack('\u05d0\u200e\u200dA')").to_string() == "320");
        assert(page.js.eval("mw('A\u200d')").to_string() == "48");
        assert(page.js.eval("inkBlack('A\u200d')").to_string() == "356");
    }

    // ---- 6. Direct `TrueTypeFont::shape_glyphs` `pre_itemized_scripts` contract ----
    {
        const std::vector<uint32_t> zwj_only = {0x200Du};
        const std::vector<uint32_t> hebr_script = {kTagHebr};
        {
            TrueTypeFont font;
            assert(font.load_memory(consume_space_bytes));
            // Direct call without pre-itemized scripts preserves the legacy `latn` `alt` contract.
            const auto direct_latn = font.shape_glyphs(zwj_only, true, false);
            assert(direct_latn.size() == 1 && direct_latn[0].glyph != 0 &&
                   direct_latn[0].x_advance == 1400);
            // Caller-supplied `Hebr` script skips `latn` `ccmp` and hides via zero-advance `space`.
            const auto direct_hebr = font.shape_glyphs(zwj_only, true, true,
                                                       TrueTypeFont::kLigNormal, hebr_script);
            assert(direct_hebr.size() == 1 && direct_hebr[0].glyph == font.glyph_index(0x20u) &&
                   direct_hebr[0].x_advance == 0);
        }
        {
            TrueTypeFont font;
            assert(font.load_memory(consume_no_space_bytes));
            const auto direct_latn = font.shape_glyphs(zwj_only, true, false);
            assert(direct_latn.size() == 1 && direct_latn[0].glyph != 0 &&
                   direct_latn[0].x_advance == 1400);
            // Without a `space` glyph, unconsumed ignorable is deleted cleanly.
            const auto direct_hebr = font.shape_glyphs(zwj_only, true, true,
                                                       TrueTypeFont::kLigNormal, hebr_script);
            assert(direct_hebr.empty());
        }
    }
}
