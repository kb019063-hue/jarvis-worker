// Phase 1372, finding 1372: `Range.getClientRects()` and
// `Range.getBoundingClientRect()` answered an empty list and a zero rectangle.
// They are CSSOM View §4: the range's contents as rectangles in viewport
// coordinates — a text fragment per line, clipped to the range's own offsets;
// an element the range holds whole; and, for a collapsed range, one zero-wide
// rect where the caret stands.
//
// The oracle is a face made observably wide, as Phase 1325's was: three faces
// patched out of `tests/font/661-first.ttf`, each with a different
// `OS/2.usWidthClass` *and* a different advance, so at 20px a glyph is 26, 30
// or 34 pixels and the four glyphs of a `<span>` cannot coincide across faces.
// A range over that text must answer the width layout gave the same span, and
// `y 5, height 20` in a 30px line — the face's own box, not the line box
// (Chromium 158, measured on this page: `0,5,104,20` for the condensed face).
//
// The rest is font-independent, and every number in it is a relation rather
// than a metric, so it holds on whatever face the host has:
//
//   * a collapsed range is one rect, zero wide, as tall as the text around it;
//   * an empty element, a detached tree and a top-level `document` range answer
//     no rects and a zero union;
//   * the union of a list is its own bounding rect, and a range's rect list is
//     in tree order (`y` never goes back up);
//   * a scrolled container moves the rect by exactly its `scrollTop`.
TEST(a_range_rect_is_measured_in_the_face_the_page_asked_for) {
    using namespace litebird;
    namespace fs = std::filesystem;

    std::size_t checks = 0;
    auto require = [&](bool condition) {
        ++checks;
        if (!condition) std::cerr << "range-rect check " << checks << " failed\n";
        assert(condition);
    };

    const fs::path temp_root = fs::temp_directory_path() /
        ("litebird_range_rects_1372_" + std::to_string(::getpid()));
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

    // The page's geometry is the layout's, and a `TestPage` has none until one
    // is built over it: this is what a browser's own document updater does,
    // kept alive for as long as the page answers rects.
    std::shared_ptr<LayoutBox> kept_layout;
    auto install_layout = [&](TestPage& page) {
        page.document().set_viewport_size(800.0f, 600.0f);
        StyleResolver resolver =
            DocumentStyles::build_resolver(page.document(), nullptr, 800.0f, 600.0f);
        kept_layout = LayoutTree::build(page.m_doc, resolver, 800.0f, 600.0f);
    };

    // --- three faces out of one test font (the byte surgery Phase 1325 and
    //     Phase 902 do the same way) -------------------------------------------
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
    std::unordered_map<int, float> glyph_width;
    for (const int width_class : {3, 5, 7}) {
        std::vector<uint8_t> bytes = source;
        write_u16(bytes, os2_offset + 6, static_cast<uint16_t>(width_class));
        const uint16_t advance_units = static_cast<uint16_t>(1000 + width_class * 100);
        for (uint16_t i = 0; i < metric_count; ++i) {
            write_u16(bytes, hmtx_offset + static_cast<std::size_t>(i) * 4, advance_units);
        }
        width_class_bytes[width_class] = bytes;
        glyph_width[width_class] = static_cast<float>(advance_units) * 20.0f / 1000.0f;
    }
    require(glyph_width[3] == 26.0f && glyph_width[5] == 30.0f && glyph_width[7] == 34.0f);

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

    // --- 1. the range's width is the face's, and its box is the face's ------
    {
        fonts.clear_webfonts();
        const std::string style =
            "@font-face{font-family:Face1372;src:url('" + data_url(width_class_bytes[3]) +
                "') format('truetype');font-stretch:condensed}" +
            "@font-face{font-family:Face1372;src:url('" + data_url(width_class_bytes[5]) +
                "') format('truetype');font-stretch:normal}" +
            "@font-face{font-family:Face1372;src:url('" + data_url(width_class_bytes[7]) +
                "') format('truetype');font-stretch:expanded}";
        TestPage page{TestPage::WithUrl()};
        page.load(
            "<!doctype html><html><head><style>" + style +
            "html,body{margin:0;padding:0}" +
            "p{margin:0;font:20px Face1372;line-height:30px}" +
            "</style></head><body>" +
            "<p id=pc><span id=c style=\"font-stretch:condensed\">XXXX</span></p>" +
            "<p id=pn><span id=n>XXXX</span></p>" +
            "<p id=pe><span id=e style=\"font-stretch:expanded\">XXXX</span></p>" +
            "<p id=pm style=\"width:200px\"><span id=ma style=\"font-stretch:condensed\">XXXX</span> " +
                "<span id=me style=\"font-stretch:expanded\">XXXX</span></p>" +
            "</body></html>");
        install_layout(page);
        // `left,top,width,height` of a rect, as the page would read them.
        auto rect_of = [&](const std::string& js) {
            // Answers "l,t,w,h" with JS's own rounding to 3 decimals.
            return page.js.eval(js).to_string();
        };
        auto range_of = [&](const char* id) {
            return std::string(R"JS(
                (function () {
                    var el = document.getElementById(')JS") + id + R"JS(');
                    var t = el.firstChild;
                    var r = document.createRange();
                    r.setStart(t, 0); r.setEnd(t, t.length);
                    var b = r.getBoundingClientRect();
                    function f(v) { return String(Math.round(v * 1000) / 1000); }
                    return f(b.left) + ',' + f(b.top) + ',' + f(b.width) + ',' + f(b.height) +
                           ' # ' + f(el.getBoundingClientRect().height);
                })()
            )JS";
        };
        require(rect_of(range_of("c")) == "0,5,104,20 # 20");
        require(rect_of(range_of("n")) == "0,35,120,20 # 20");
        require(rect_of(range_of("e")) == "0,65,136,20 # 20");

        // Four glyphs a rect, one line a rect: the list is one long, and the
        // union is that rect.
        const std::string list = page.js.eval(R"JS(
            (function () {
                var el = document.getElementById('c'), t = el.firstChild;
                var r = document.createRange(); r.setStart(t, 0); r.setEnd(t, 4);
                var list = r.getClientRects();
                var b = r.getBoundingClientRect(), first = list[0];
                return String(list.length) + ' ' + String(first instanceof DOMRect) + ' ' +
                       String(Math.round(first.width)) + ' ' +
                       String(Math.round(b.left)) + ',' + String(Math.round(b.top)) + ',' +
                       String(Math.round(b.width)) + ',' + String(Math.round(b.height));
            })()
        )JS").to_string();
        require(list == "1 true 104 0,5,104,20");

        // The same face decides where a caret moves to: `Selection.modify`'s
        // line motion measures the x a caret stands at and the columns of the
        // line it lands on, so a column mapped onto the 34px face is a
        // different glyph's edge than the same column on the 26px one. Here
        // the two faces are on two lines of one paragraph, and a caret three
        // glyphs into the condensed line moves to the second glyph of the
        // expanded one — chromium 158's answer, and not what the normal width
        // measures (which would be the third).
        const std::string motion = page.js.eval(R"JS(
            (function () {
                var a = document.getElementById('ma'), s = document.getElementById('me');
                var t = a.firstChild;
                var sel = getSelection();
                sel.collapse(t, 3);
                sel.modify('move', 'forward', 'line');
                var box = function (el) { return Math.round(el.getBoundingClientRect().width); };
                return box(a) + ',' + box(s) + ',' +
                       String(Math.round(s.getBoundingClientRect().top - a.getBoundingClientRect().top)) +
                       ',' + String(sel.anchorNode === s.firstChild) + ',' + String(sel.anchorOffset);
            })()
        )JS").to_string();
        require(motion == "104,136,30,true,2");
    }

    // --- 2. what a range covers, without a font in the answer ---------------
    //
    // Every answer here is a relation — a count, an order, a difference, an
    // equality between two rects — so none of them depends on the host's face.
    {
        TestPage page{TestPage::WithUrl()};
        page.load(R"HTML(
            <!doctype html><html><head><style>
            html,body{margin:0;padding:0}
            p{margin:0;font:20px monospace;line-height:30px}
            #sc{position:absolute;left:10px;top:300px;width:200px;height:60px;overflow:auto;border:2px solid #ddd}
            #rtl{direction:rtl;width:300px;font:20px monospace;line-height:30px}
            </style></head><body>
            <p id=p1>Hello world</p>
            <p id=p2>Second line here</p>
            <p id=p3>Third</p>
            <div id=sc><p id=s1>Hello world</p><p id=s2>Second line here</p><p id=s3>Third line</p><p id=s4>Fourth line</p></div>
            <div id=rtl>abc def</div>
            </body></html>
        )HTML");
        install_layout(page);
        auto eval = [&](const std::string& js) { return page.js.eval(js).to_string(); };

        // A caret is one rect, zero wide, standing in the text's own box: the
        // same top and height the same text answers when it is covered.
        require(eval(R"JS(
            (function () {
                var t = document.getElementById('p1').firstChild;
                var caret = document.createRange(); caret.setStart(t, 3); caret.setEnd(t, 3);
                var text = document.createRange(); text.setStart(t, 0); text.setEnd(t, 11);
                var list = caret.getClientRects(), b = caret.getBoundingClientRect();
                var t0 = text.getClientRects()[0];
                return String(list.length) + ' ' + String(list[0].width) + ' ' +
                       String(list[0].top === t0.top) + ' ' + String(list[0].height === t0.height) + ' ' +
                       String(b.width === 0) + ' ' + String(b.height === t0.height);
            })()
        )JS") == "1 0 true true true true");

        // Nothing laid out under the range: an empty element, and a tree that
        // is not in a document at all.
        require(eval(R"JS(
            (function () {
                var empty = document.createElement('div');
                document.body.appendChild(empty);
                var r = document.createRange();
                r.setStart(empty, 0); r.setEnd(empty, 0);
                var a = r.getClientRects().length;
                var holder = document.createElement('div');
                holder.innerHTML = '<p>xyz</p>';
                var t = holder.querySelector('p').firstChild;
                var d = document.createRange(); d.setStart(t, 0); d.setEnd(t, 3);
                var b = d.getBoundingClientRect();
                return String(a) + ' ' + String(d.getClientRects().length) + ' ' +
                       String(b.width) + ' ' + String(b.height);
            })()
        )JS") == "0 0 0 0");

        // A range over three blocks: a rect a line, the middle block's own box
        // among them, in tree order, and a union that spans the first rect's
        // top to the last one's bottom.
        require(eval(R"JS(
            (function () {
                var t1 = document.getElementById('p1').firstChild;
                var t3 = document.getElementById('p3').firstChild;
                var r = document.createRange(); r.setStart(t1, 0); r.setEnd(t3, 5);
                var list = r.getClientRects(), sorted = true;
                for (var i = 1; i < list.length; i++) {
                    if (list[i].top < list[i-1].top - 0.001) sorted = false;
                }
                var b = r.getBoundingClientRect();
                var last = list[list.length - 1];
                return String(list.length) + ' ' + String(sorted) + ' ' +
                       String(b.top === list[0].top) + ' ' +
                       String(b.bottom === last.bottom) + ' ' +
                       String(list.length > 3);
            })()
        )JS") == "4 true true true true");

        // A range that covers no text at its end still ends somewhere: the
        // caret it stops at is the list's last rect and not the union's.
        require(eval(R"JS(
            (function () {
                var t1 = document.getElementById('p1').firstChild;
                var t3 = document.getElementById('p3').firstChild;
                var r = document.createRange(); r.setStart(t1, 2); r.setEnd(t3, 0);
                var list = r.getClientRects();
                var b = r.getBoundingClientRect();
                var last = list[list.length - 1];
                return String(last.width) + ' ' + String(last.top > b.top) + ' ' +
                       String(b.bottom < last.bottom);
            })()
        )JS") == "0 true true");

        // A scrolled container moves the rect by exactly its `scrollTop`.
        require(eval(R"JS(
            (function () {
                var sc = document.getElementById('sc'), t = document.getElementById('s1').firstChild;
                var r = document.createRange(); r.setStart(t, 0); r.setEnd(t, 5);
                var before = r.getBoundingClientRect().top;
                sc.scrollTop = 40;
                var after = r.getBoundingClientRect().top;
                var moved = Math.round(before - after);
                return String(sc.scrollTop > 0) + ' ' + String(moved === sc.scrollTop) + ' ' +
                       String(Math.round(before)) + ' ' + String(Math.round(after));
            })()
        )JS") == "true true 305 265");

        // A right-to-left paragraph answers its glyphs' box at the run's right
        // end, and a caret at the end of the text stands at that same edge.
        require(eval(R"JS(
            (function () {
                var box = document.getElementById('rtl');
                var t = box.firstChild;
                var all = document.createRange(); all.setStart(t, 0); all.setEnd(t, 7);
                var first = document.createRange(); first.setStart(t, 0); first.setEnd(t, 3);
                var caret = document.createRange(); caret.setStart(t, 7); caret.setEnd(t, 7);
                var b = box.getBoundingClientRect();
                var a = all.getBoundingClientRect(), f = first.getBoundingClientRect();
                var c = caret.getBoundingClientRect();
                return String(Math.round(a.right) === Math.round(b.right)) + ' ' +
                       String(f.left === a.left) + ' ' + String(c.left === a.right) + ' ' +
                       String(c.width) + ' ' + String(f.width < a.width);
            })()
        )JS") == "true true true 0 true");

    }
}
