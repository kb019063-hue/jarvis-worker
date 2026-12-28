// Phase 1506, finding 1506: a canvas measured a synthesised small capital at
// 0.7 em and then painted it at the run's own size, so the ink stood taller
// than the advance it had been given.
//
// Phase 1395 taught the shaper that a face with no `smcp` gets its capitals
// synthesised: the uppercase glyph at `round(0.7 * font-size)` whole pixels,
// carried per glyph in `ShapedGlyph::synth_px`. The DOM painter reads it
// (`FontRenderer::draw_text_run`), and so does the element that gave Phase
// 1395 its numbers. The Canvas painter did not: `layout_text` handed
// `get_glyph_shaped` the run's `px_size` for every glyph, synthesised or not.
// `measureText` was right -- the advance comes from the shaped run -- and the
// ink was the full-size glyph drawn over a 0.7 em step.
//
// The oracle is `tests/font/1395-nocaps.ttf` (Ahem with the `GSUB` table
// removed; `a` 400, `A` 1000, `b` 300, `B` 800 per 1000 em), so "which glyph,
// at what size" is an ink box and not an opinion. Chromium 158.0.0, read
// through `tools/watch/chrome.sh` on 27 December 2026 with the page and script
// this suite repeats in C++, 20px, `a` filled at (10, 40) on a 120x60 canvas:
//
//   case                               advance  ink w x h  ascent  descent  left  top
//   normal            a                     8    20 x 20      16        4    10   24
//   small-caps        a                    14    14 x 15      12        3    10   28
//   all-small-caps    a                    14    14 x 15      12        3    10   28
//   14px normal       A                    14    14 x 15      12        3    10   28
//   small-caps        M                    20    20 x 20      16        4    10   24
//   all-small-caps    A                    14    14 x 15      12        3    10   28
//   small-caps        ab                 25.2   28 x 15      12        3    10   28
//   small-caps        aB                   30    34 x 20      16        4    10   24
//   small-caps        a, stroked           14    16 x 16      12        3     9   28
//
// A synthesised capital is therefore exactly the uppercase glyph at 14px, in
// every one of the six numbers -- the same box as `14px NoCaps1395` draws for
// `A` -- and the canvas drew 17 x 20 with ascent 16 at top 24 before this
// change, the full-size capital clipped by the advance-sized ink buffer.
//
// Two things the table is not evidence about, and this suite does not ask: the
// width of the *normal* rows, where this engine cuts the ink buffer at the
// advance and Chromium does not (20px against 11px for a glyph whose box is
// its em), and the one-pixel wider stroke of the row above, both of which are
// there before and after this phase.
TEST(canvas_synthesised_caps_paint_at_the_size_they_measure) {
    using namespace litebird;

    std::size_t checks = 0;
    auto require_at = [&](bool condition, int line) {
        ++checks;
        if (!condition) std::cerr << "canvas caps ink check " << checks << " failed at line " << line << "\n";
        assert(condition);
    };
#define CHECK1506(condition) require_at((condition), __LINE__)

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
    CHECK1506(fonts.register_font_file("tests/font/1395-nocaps.ttf") != FontRenderer::kNoFamily);
    CHECK1506(fonts.register_font_file("tests/font/1349-caps.ttf") != FontRenderer::kNoFamily);

    TestPage page;
    JsInterpreter& js = page.js;
    js.eval("var ca = document.createElement('canvas'); ca.width = 120; ca.height = 60;"
            "var cx = ca.getContext('2d');"
            "var oc = new OffscreenCanvas(120, 60); var ox = oc.getContext('2d');"
            // The ink box of one drawn string, as "advance inkw inkh ascent
            // descent left top": the numbers the reference page measured, in
            // the order it printed them.
            "function capsBox(x, font, mode, text, stroke) {"
            "  x.clearRect(0, 0, 120, 60); x.font = font; x.fontVariantCaps = mode;"
            "  if (stroke) x.strokeText(text, 10, 40); else x.fillText(text, 10, 40);"
            "  var d = x.getImageData(0, 0, 120, 60).data, l = 1e9, r = -1, t = 1e9, b = -1;"
            "  for (var y = 0; y < 60; y++) for (var q = 0; q < 120; q++)"
            "    if (d[(y * 120 + q) * 4 + 3]) {"
            "      if (q < l) l = q; if (q > r) r = q; if (y < t) t = y; if (y > b) b = y; }"
            "  var m = x.measureText(text);"
            "  return [m.width, r - l + 1, b - t + 1, m.actualBoundingBoxAscent,"
            "          m.actualBoundingBoxDescent, l, t].join(' ');"
            "}");

    struct Ink {
        double advance = 0;   // measureText().width
        double width = 0;     // ink, left to right
        double height = 0;    // ink, top to bottom
        double ascent = 0;    // actualBoundingBoxAscent
        double descent = 0;   // actualBoundingBoxDescent
        double left = 0;      // leftmost painted column
        double top = 0;       // topmost painted row
    };
    auto ink = [&](const char* tag, const char* font, const char* mode, const char* text,
                   bool stroke) {
        const std::string line = js.eval(std::string("capsBox(") + tag + ", '" + font + "', '" +
                                         mode + "', '" + text + "', " +
                                         (stroke ? "true" : "false") + ")")
                                     .to_string();
        Ink out;
        std::istringstream fields(line);
        fields >> out.advance >> out.width >> out.height >> out.ascent >> out.descent >> out.left >>
            out.top;
        CHECK1506(fields.good() || fields.eof());
        return out;
    };
    auto near = [](double got, double want) { return std::fabs(got - want) < 0.001; };
    auto same_box = [&](const Ink& a, const Ink& b) {
        return near(a.width, b.width) && near(a.height, b.height) && near(a.ascent, b.ascent) &&
               near(a.descent, b.descent) && a.left == b.left && a.top == b.top;
    };

    // --- 1. the advance was already the synthesised one ---------------------
    //
    // The measurement is Phase 1395's and is repeated because the ink is only
    // wrong relative to it: 8 is `a`, 14 is `A` at 14px.
    for (const char* tag : {"cx", "ox"}) {
        CHECK1506(near(ink(tag, "20px NoCaps1395", "normal", "a", false).advance, 8.0));
        CHECK1506(near(ink(tag, "20px NoCaps1395", "small-caps", "a", false).advance, 14.0));
        CHECK1506(near(ink(tag, "20px NoCaps1395", "all-small-caps", "a", false).advance, 14.0));
    }

    // --- 2. the ink is the capital at round(0.7 * 20) = 14px ----------------
    //
    // Every number of the browser's row, and then the same box drawn as the
    // thing it claims to be: the uppercase glyph at 14px, which is what the
    // reference page measured beside it.
    for (const char* tag : {"cx", "ox"}) {
        const Ink small = ink(tag, "20px NoCaps1395", "small-caps", "a", false);
        CHECK1506(near(small.width, 14.0));
        CHECK1506(near(small.height, 15.0));
        CHECK1506(near(small.ascent, 12.0));
        CHECK1506(near(small.descent, 3.0));
        CHECK1506(small.left == 10.0);
        CHECK1506(small.top == 28.0);
        const Ink capital_at_14 = ink(tag, "14px NoCaps1395", "normal", "A", false);
        CHECK1506(same_box(small, capital_at_14));

        // The same glyph at the run's size is what a wrong painter drew: full
        // height, full ascent, ink starting at the baseline's own top.
        const Ink full = ink(tag, "20px NoCaps1395", "normal", "a", false);
        CHECK1506(near(full.ascent, 16.0));
        CHECK1506(full.top == 24.0);
        CHECK1506(small.height < full.height);
        CHECK1506(small.ascent < full.ascent);
        CHECK1506(small.top > full.top);

        // `all-small-caps` synthesises the capital as well, and gets the same box.
        CHECK1506(same_box(ink(tag, "20px NoCaps1395", "all-small-caps", "a", false), small));
        CHECK1506(same_box(ink(tag, "20px NoCaps1395", "all-small-caps", "A", false), small));

        // A capital under `small-caps` is not a small capital: unchanged, and
        // unchanged means the full-size box the same letter has with no caps.
        const Ink cap = ink(tag, "20px NoCaps1395", "small-caps", "M", false);
        CHECK1506(near(cap.advance, 20.0));
        CHECK1506(near(cap.ascent, 16.0));
        CHECK1506(cap.top == 24.0);
        CHECK1506(same_box(cap, ink(tag, "20px NoCaps1395", "normal", "M", false)));

        // A run of two synthesised glyphs, at the pen the advance put them:
        // the second `a` starts at 24 and its ink ends 4px later, which is the
        // browser's 28 (this engine's coverage buffer, one pixel wider at the
        // right edge, makes 29).
        const Ink two = ink(tag, "20px NoCaps1395", "small-caps", "ab", false);
        CHECK1506(near(two.advance, 25.2));
        CHECK1506(near(two.height, 15.0));
        CHECK1506(near(two.ascent, 12.0));
        CHECK1506(two.top == 28.0);
        CHECK1506(two.width >= 27.0 && two.width <= 29.0);

        // A capital and a synthesised letter side by side: the ink of the run
        // is as tall as the capital, and the capital's own box is untouched.
        const Ink mixed = ink(tag, "20px NoCaps1395", "small-caps", "aB", false);
        CHECK1506(near(mixed.advance, 30.0));
        CHECK1506(near(mixed.height, 20.0));
        CHECK1506(near(mixed.ascent, 16.0));
        CHECK1506(mixed.top == 24.0);
        CHECK1506(mixed.left == 10.0);

        // Stroked, the synthesised capital is still the 14px one: the browser
        // draws its outline 16 by 16 from y 28 (this engine's is one pixel
        // wider, and one pixel further left).
        const Ink stroked = ink(tag, "20px NoCaps1395", "small-caps", "a", true);
        CHECK1506(near(stroked.height, 16.0));
        CHECK1506(near(stroked.ascent, 12.0));
        CHECK1506(stroked.top == 28.0);
        CHECK1506(stroked.height < ink(tag, "20px NoCaps1395", "normal", "a", true).height);
    }

    // --- 3. a face that has the feature is drawn as it always was -----------
    //
    // `tests/font/1349-caps.ttf` (family `Caps1349`) substitutes `smcp`:
    // 600/1000 em glyphs, no synthesis, `synth_px` zero. Its ink is the full-size one before and
    // after, so the change cannot have reached it.
    for (const char* tag : {"cx", "ox"}) {
        const Ink real = ink(tag, "20px Caps1349", "small-caps", "a", false);
        const Ink plain = ink(tag, "20px Caps1349", "normal", "a", false);
        CHECK1506(near(real.advance, 12.0));
        CHECK1506(near(plain.advance, 20.0));
        // The vertical box is the run's either way: the small capital is a
        // glyph of the face, not a scaled one. The widths differ only because
        // the ink buffer is cut at the advance, which 12 and 20 are not.
        CHECK1506(near(real.height, 20.0));
        CHECK1506(near(real.ascent, 16.0));
        CHECK1506(near(real.descent, 4.0));
        CHECK1506(real.top == 24.0);
        CHECK1506(real.left == 10.0);
        CHECK1506(near(real.height, plain.height));
        CHECK1506(near(real.ascent, plain.ascent));
        CHECK1506(real.top == plain.top);
    }

    std::cout << "Canvas synthesised caps ink: " << checks << " checks\n";
}
