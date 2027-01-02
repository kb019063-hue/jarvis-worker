// Phase 1395, finding 1395: a face with no caps features drew the lowercase
// glyphs at full size, which is the same page with `font-variant-caps` ignored.
//
// Phase 1349 asks a face for `smcp`/`c2sc`/`pcap`/`c2pc`/`unic`/`titl` and gets
// what the face has. What it did not do is what a browser does when the answer
// is "nothing": Chromium 158 *synthesises* the small capitals, and this phase
// draws them as it does. The rule is measured rather than assumed --
// `tools/shaping/caps_synthesis.py` asks the reference engine the same page --
// and it is:
//
//   round(0.7 * font-size) whole pixels is the size a synthesised capital is
//   drawn at; the lowercase letters become their uppercase glyphs at that size,
//   an `all-` value scales every other character too (digits, punctuation, the
//   space), `unicase` scales everything *but* the lowercase, and `titling-caps`
//   is never synthesised.
//
// The oracle is `tests/font/1395-nocaps.ttf`: `tests/wpt/fonts/Ahem.ttf` with
// no `GSUB` at all and an advance of its own per glyph, so which glyph was drawn
// and at what size are numbers:
//
//   a 400  A 1000    b 300  B 800    f 500  F 900    c 350  C 850
//   d 320  D 820     space 500       1 600  2 620    - 250
//
// At 20px `abf` is 24px and `ABF` is 54px; under `small-caps` Chromium draws
// A/B/F at 14px -- 14 + 11.2 + 12.6 = 37.8px, and 37.813 as the browser lays it
// out, the extra 1/64 being its LayoutUnit snapping that this engine does not
// do. The browser's own numbers are written beside every expectation here.
TEST(small_caps_a_font_does_not_have_are_synthesized) {
    using namespace litebird;

    std::size_t checks = 0;
    auto require_at = [&](bool condition, int line) {
        ++checks;
        if (!condition) std::cerr << "caps-synthesis check " << checks << " failed at line " << line << "\n";
        assert(condition);
    };
#define CHECK1395(condition) require_at((condition), __LINE__)

    auto read_file = [&](const std::string& path) {
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        CHECK1395(static_cast<bool>(input));
        const std::streamsize size = input.tellg();
        CHECK1395(size > 0);
        std::vector<uint8_t> bytes(static_cast<std::size_t>(size));
        input.seekg(0, std::ios::beg);
        input.read(reinterpret_cast<char*>(bytes.data()), size);
        CHECK1395(static_cast<bool>(input));
        return bytes;
    };

    // The registry is a process-wide singleton, and the faces this suite
    // registers must not be left for the suites that count the family list.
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

    const std::vector<uint8_t> bare_bytes = read_file("tests/font/1395-nocaps.ttf");
    const std::vector<uint8_t> full_bytes = read_file("tests/font/1349-caps.ttf");

    // --- 1. the face says which features it has, and this one has none ------
    {
        TrueTypeFont bare;
        CHECK1395(bare.load_memory(bare_bytes));
        CHECK1395(bare.units_per_em() == 1000);
        // Not "the feature list is empty": there is no `GSUB` table at all.
        CHECK1395(!bare.has_gsub());
        CHECK1395(bare.caps_feature_mask() == TrueTypeFont::kCapsNone);
        // The face from Phase 1349 has all six, and is not synthesised below.
        TrueTypeFont full;
        CHECK1395(full.load_memory(full_bytes));
        CHECK1395(full.caps_feature_mask() ==
                static_cast<uint8_t>(TrueTypeFont::kCapsSmallCaps |
                                     TrueTypeFont::kCapsCapsToSmallCaps |
                                     TrueTypeFont::kCapsPetiteCaps |
                                     TrueTypeFont::kCapsCapsToPetiteCaps |
                                     TrueTypeFont::kCapsUnicase |
                                     TrueTypeFont::kCapsTitlingCaps));
    }

    CHECK1395(fonts.register_webfont("NoCaps1395", {[&] { return bare_bytes; }}) >= 0);

    // --- 2. the widths: the uppercase glyph at round(0.7 em) ----------------
    auto width = [&](const char* text, float size, uint8_t caps) {
        return fonts.measure_text(text, size, 400, "NoCaps1395", false, true, 5, true, false,
                                  TrueTypeFont::kLigNormal, 0u, /*script_context_danda=*/0u, 0.0f, 0.0f, caps);
    };
    const auto small = static_cast<uint8_t>(TrueTypeFont::kCapsSmallCaps);
    const auto all_small = static_cast<uint8_t>(TrueTypeFont::kCapsSmallCaps |
                                                TrueTypeFont::kCapsCapsToSmallCaps);
    const auto petite = static_cast<uint8_t>(TrueTypeFont::kCapsPetiteCaps);
    const auto all_petite = static_cast<uint8_t>(TrueTypeFont::kCapsPetiteCaps |
                                                 TrueTypeFont::kCapsCapsToPetiteCaps);
    const auto unicase = static_cast<uint8_t>(TrueTypeFont::kCapsUnicase);
    const auto titling = static_cast<uint8_t>(TrueTypeFont::kCapsTitlingCaps);
    const auto none = static_cast<uint8_t>(TrueTypeFont::kCapsNone);

    // Chromium 158: 24, 37.813, 54.
    CHECK1395(std::abs(width("abf", 20.0f, none) - 24.0f) < 0.001f);
    CHECK1395(std::abs(width("abf", 20.0f, small) - 37.8f) < 0.001f);
    CHECK1395(std::abs(width("abf", 20.0f, small) - 37.8125f) < 0.02f);
    // `small-caps` leaves the capitals alone -- 54 either way -- and an `all-`
    // value turns them over: Chromium 37.813 for both cases.
    CHECK1395(std::abs(width("ABF", 20.0f, none) - 54.0f) < 0.001f);
    CHECK1395(std::abs(width("ABF", 20.0f, small) - 54.0f) < 0.001f);
    CHECK1395(std::abs(width("ABF", 20.0f, all_small) - 37.8f) < 0.001f);
    CHECK1395(std::abs(width("ABF", 20.0f, all_small) - 37.8125f) < 0.02f);
    // `petite-caps` synthesises at the same 7/10 as `small-caps` (Chromium does
    // not use a smaller factor for the face that has neither), and `titling-
    // caps` synthesises nothing at all: Chromium 37.813 and 54.
    CHECK1395(std::abs(width("abf", 20.0f, petite) - 37.8f) < 0.001f);
    CHECK1395(std::abs(width("abf", 20.0f, all_petite) - 37.8f) < 0.001f);
    CHECK1395(std::abs(width("ABF", 20.0f, titling) - 54.0f) < 0.001f);
    // `unicase` leaves the lowercase where it was and scales the rest:
    // `abf` 24 (Chromium 24), `aA1-` 8 + 14 + 8.4 + 3.5 = 33.9 (Chromium
    // 33.906).
    CHECK1395(std::abs(width("abf", 20.0f, unicase) - 24.0f) < 0.001f);
    CHECK1395(std::abs(width("aA1-", 20.0f, none) - 45.0f) < 0.001f);
    CHECK1395(std::abs(width("aA1-", 20.0f, small) - 51.0f) < 0.001f);
    CHECK1395(std::abs(width("aA1-", 20.0f, all_small) - 39.9f) < 0.001f);
    CHECK1395(std::abs(width("aA1-", 20.0f, all_small) - 39.90625f) < 0.02f);
    CHECK1395(std::abs(width("aA1-", 20.0f, unicase) - 33.9f) < 0.001f);
    CHECK1395(std::abs(width("aA1-", 20.0f, unicase) - 33.90625f) < 0.02f);
    // The space is a character like any other under an `all-` value: 14 + 7 +
    // 11.2 = 32.2 (Chromium 32.203), where `small-caps` leaves it at 10 --
    // `a` 14, the space 10, `b` 11.2, so 35.2 (Chromium 35.216).
    CHECK1395(std::abs(width("a b", 20.0f, all_small) - 32.2f) < 0.001f);
    CHECK1395(std::abs(width("a b", 20.0f, small) - 35.2f) < 0.001f);
    CHECK1395(std::abs(width("a b", 20.0f, small) - 35.21875f) < 0.02f);

    // The size is a whole number of pixels: `round(0.7 * size)`, which is what
    // Chromium does and is visible as soon as the size is not a multiple of 10.
    // 21px: 15 + 12 + 13.5 = 40.5 (Chromium 40.516); 40px: 28 + 22.4 + 25.2 =
    // 75.6 (Chromium 75.609).
    CHECK1395(std::abs(width("abf", 21.0f, small) - 40.5f) < 0.001f);
    CHECK1395(std::abs(width("abf", 21.0f, small) - 40.515625f) < 0.02f);
    CHECK1395(std::abs(width("abf", 40.0f, all_small) - 75.6f) < 0.001f);
    CHECK1395(std::abs(width("abf", 40.0f, all_small) - 75.609375f) < 0.02f);

    // --- 3. the shaped run says which glyph, and at what size ---------------
    //
    // A width could in principle come from the lowercase glyph drawn narrow, so
    // the glyph id and the size are checked too: `a` becomes `A`'s glyph, drawn
    // at 14px, with 14px of advance -- and every other glyph of the run keeps
    // the run's own size.
    auto shaped = [&](const char* text, float size, uint8_t caps) {
        return fonts.shape_text(text, size, 400, "NoCaps1395", false, true, true, false, 5,
                                TrueTypeFont::kLigNormal, 0u, /*script_context_danda=*/0u, kSyntheticObliqueSkew, caps);
    };
    {
        const auto plain = shaped("abf", 20.0f, none);
        const auto scaled = shaped("abf", 20.0f, small);
        CHECK1395(plain.size() == 3 && scaled.size() == 3);
        CHECK1395(plain[0].glyph != scaled[0].glyph);
        CHECK1395(scaled[0].synth_px == 14);
        CHECK1395(scaled[1].synth_px == 14);
        CHECK1395(scaled[2].synth_px == 14);
        CHECK1395(plain[0].synth_px == 0);
        CHECK1395(std::abs(scaled[0].advance - 14.0f) < 0.001f);
        CHECK1395(std::abs(scaled[1].advance - 11.2f) < 0.001f);
        CHECK1395(std::abs(scaled[2].advance - 12.6f) < 0.001f);
        // A capital under `small-caps` is not a small capital, and keeps both.
        const auto capitals = shaped("ABF", 20.0f, small);
        CHECK1395(capitals[0].synth_px == 0);
        CHECK1395(std::abs(capitals[0].advance - 20.0f) < 0.001f);
        // ... and under `all-small-caps` it is: drawn at 14px, same glyph.
        const auto all = shaped("ABF", 20.0f, all_small);
        CHECK1395(all[0].synth_px == 14);
        CHECK1395(all[0].glyph == capitals[0].glyph);
        CHECK1395(std::abs(all[0].advance - 14.0f) < 0.001f);
        // `unicase`: the capital keeps its glyph at 14px, the lowercase keeps
        // both its glyph and its size.
        const auto uni = shaped("aA", 20.0f, unicase);
        CHECK1395(uni[0].synth_px == 0);
        CHECK1395(std::abs(uni[0].advance - 8.0f) < 0.001f);
        CHECK1395(uni[1].synth_px == 14);
        CHECK1395(std::abs(uni[1].advance - 14.0f) < 0.001f);
    }
    // Whitening one glyph at a time: `titling-caps` asks for a feature this
    // face has not got and synthesises nothing, so the run is the plain one.
    {
        const auto plain = shaped("ABF", 20.0f, none);
        const auto titl = shaped("ABF", 20.0f, titling);
        CHECK1395(plain.size() == titl.size());
        for (std::size_t i = 0; i < plain.size(); ++i) {
            CHECK1395(plain[i].glyph == titl[i].glyph);
            CHECK1395(titl[i].synth_px == 0);
        }
    }

    // --- 4. a face that has the feature is not synthesised -----------------
    //
    // The same string on `tests/font/1349-caps.ttf`, whose `smcp` glyphs are
    // 600/1000 em and already small: 36px at 20px, three glyphs of 12, and no
    // synthesised size anywhere -- 37.8 would be this engine ignoring the face.
    CHECK1395(fonts.register_webfont("Caps1395", {[&] { return full_bytes; }}) >= 0);
    CHECK1395(std::abs(fonts.measure_text("abf", 20.0f, 400, "Caps1395", false, true, 5, true,
                                        false, TrueTypeFont::kLigNormal, 0u, /*script_context_danda=*/0u, 0.0f, 0.0f, small) -
                     36.0f) < 0.001f);
    for (const auto& glyph : fonts.shape_text("abf", 20.0f, 400, "Caps1395", false, true, true,
                                              false, 5, TrueTypeFont::kLigNormal, 0u,
                                              /*script_context_danda=*/0u, kSyntheticObliqueSkew,
                                              small)) {
        CHECK1395(glyph.synth_px == 0);
    }

    // --- 5. the painter draws the glyph at the size the shaper named --------
    //
    // Ahem's ink is a square of one em at the size drawn, so the synthetic
    // capital is *shorter* than the lowercase it replaced: 14 rows against 20.
    // The two runs are painted through the same `draw_text` the display list
    // calls, into a coverage grid this reads back.
    auto ink = [&](float size, uint8_t caps) {
        std::vector<uint8_t> grid(80 * 60, 0);
        fonts.draw_text(0.0f, 0.0f, "a", size, 400,
                        [&](int px, int py, uint8_t coverage) {
                            if (px < 0 || py < 0 || px >= 80 || py >= 60) return;
                            uint8_t& cell = grid[static_cast<std::size_t>(py * 80 + px)];
                            if (coverage > cell) cell = coverage;
                        },
                        "NoCaps1395", false, true, true, false, 5, TrueTypeFont::kLigNormal,
                        -1.0f, 0u, /*script_context_danda=*/0u, kSyntheticObliqueSkew, 0.0f, 0.0f, caps);
        int left = 80, right = -1, top = 60, bottom = -1;
        for (int y = 0; y < 60; ++y) {
            for (int x = 0; x < 80; ++x) {
                if (grid[static_cast<std::size_t>(y * 80 + x)] == 0) continue;
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
        return std::array<int, 4>{left, right, top, bottom};
    };
    {
        const auto plain = ink(20.0f, none);
        const auto small_ink = ink(20.0f, small);
        CHECK1395(plain[1] >= 0 && small_ink[1] >= 0);
        // The square is one em at the size drawn: 20 columns of ink and 20 rows
        // for the glyph as it is, 14 columns and 15 rows for the synthetic
        // capital -- the 14px size Ahem's square rasterizes to, whose last row
        // is the emitter's edge (the pen is on the same baseline, so the ink
        // starts four rows lower and ends one row higher).
        CHECK1395(plain[1] - plain[0] + 1 == 20);
        CHECK1395(plain[3] - plain[2] + 1 == 20);
        CHECK1395(small_ink[1] - small_ink[0] + 1 == 14);
        CHECK1395(small_ink[3] - small_ink[2] + 1 == 15);
        CHECK1395(small_ink[2] > plain[2]);
        CHECK1395(small_ink[3] < plain[3]);
    }

    // --- 6. the page: cascade, layout and paint, one number ----------------
    //
    // The whole path on a page, so that the value a stylesheet carries is the
    // one the shaper synthesises: at 20px the three rows measure 24, 37.8 and
    // 54, and the painted ink of the small-caps row is smaller than the ink of
    // the row that asked for nothing.
    {
        auto paint_row = [&](const char* caps) {
            auto doc = HtmlParser::parse(
                "<!doctype html><html><body style=\"margin:0;background:#fff\"><style>"
                "div{color:#000;font-family:NoCaps1395;font-size:20px;white-space:pre;"
                "height:25px;line-height:20px;font-variant-caps:" + std::string(caps) +
                "}</style><div id=row>abf</div></body></html>");
            auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 60.0f);
            auto root = LayoutTree::build(doc, resolver, 400.0f, 60.0f);
            auto el = doc->get_element_by_id("row");
            CHECK1395(bool(el));
            const float measured = laid_out_width(root, el->first_child());
            const DisplayList list = DisplayList::build(root);
            bool saw_text = false;
            for (const auto& command : list.commands()) {
                if (const auto* text = std::get_if<DrawTextCommand>(&command)) {
                    if (text->text == "abf") saw_text = true;
                }
            }
            CHECK1395(saw_text);
            BitmapRenderer bitmap(400, 60);
            bitmap.render(list);
            int right = -1, bottom = -1;
            for (int y = 0; y < 60; ++y) {
                for (int x = 0; x < 400; ++x) {
                    if (bitmap.get_pixel(x, y).r < 200) {
                        right = std::max(right, x);
                        bottom = std::max(bottom, y);
                    }
                }
            }
            return std::array<int, 3>{static_cast<int>(std::lround(measured * 1000.0f)), right,
                                      bottom};
        };
        const auto plain = paint_row("normal");
        const auto small_row = paint_row("small-caps");
        // 24px and 37.8px, in thousandths: the line box is the advances.
        CHECK1395(plain[0] == 24000);
        CHECK1395(small_row[0] == 37800);
        CHECK1395(plain[1] > 0 && small_row[1] > 0);
        // The three squares sit at pen 0, 8, 14 normally and at 0, 14, 25.2
        // under the synthetic capitals: the ink reaches 33 either way, and the
        // *height* is what shrinks -- 20 rows against 14.
        CHECK1395(plain[2] > small_row[2]);
    }

    std::cout << "caps-synthesis: " << checks
              << " checks passed (the plan, the widths against Chromium, the glyphs and sizes,"
                 " the face that has the feature, the ink, and the page)\n";
}
