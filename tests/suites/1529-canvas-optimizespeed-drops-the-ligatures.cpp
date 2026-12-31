// Phase 1529, finding 1529: Canvas 2D's `textRendering: "optimizeSpeed"` asked
// for fewer glyphs in the kerning lane only, and kept the ligatures.
//
// SVG 2 §11.3's `optimizeSpeed` is "disable kerning and optional ligatures".
// Phase 717 gave the canvas the first half — an `auto` `fontKerning` follows
// `textRendering`, so `AV` unkerns — and the row that phase left open records
// the second as waiting on a shaper parameter, on the belief that the canvas
// "cannot gate GSUB without breaking combining marks". It can: the shaper's
// ligature bits are per feature group, `kLigCommon` is `liga`/`clig` and
// `kLigContextual` is `calt`, while the required features (`rlig`, `ccmp`,
// Arabic joining, Hangul jamo) are `kGsubFeatGlobal` and always on. So
// `optimizeSpeed` shapes with `kLigContextual` and not `kLigNone`.
//
// The oracle is the CC0 fixture `tests/font/977-space.ttf` (1000 upem, `A`
// 1000, `B` 1200, the `AB` ligature 1600, the space 600 — at 20px, 20, 24, 32
// and 12), registered as `dunlinlig`. Chromium 158.0.0 through
// `tools/watch/chrome.sh` on 27 December 2026, 20px, a canvas 200 by 60 with
// `fillText` at (10, 40), each case on a fresh state:
//
//   case                            measureText("AB")   ink width
//   auto                                        32          18
//   optimizeSpeed                               44          28   (20 + 24)
//   optimizeLegibility                          32          18
//   geometricPrecision                          32          18
//   optimizeSpeed, fontKerning "normal"         44          28
//   `A B` (no ligature to drop)                 56          40   either way
//   optimizeSpeed, letterSpacing 10px           64          38
//   auto, letterSpacing 10px                    64          38
//   save() / "auto" / restore()                 44          28
//
// Every one of those lines was 32 before this change, the ligature kept under
// all four values. The Arabic word `مان` at 20px is 31.494 either way — the
// joining forms survive, which is the fear that kept this row open — and so is
// `A`, `B` and `A B`, which no value may touch.
TEST(canvas_optimizespeed_drops_the_optional_ligatures) {
    using namespace litebird;

    std::size_t checks = 0;
    auto require_at = [&](bool condition, int line) {
        ++checks;
        if (!condition) std::cerr << "optimizeSpeed check " << checks << " failed at line " << line << "\n";
        assert(condition);
    };
#define CHECK1529(condition) require_at((condition), __LINE__)

    std::ifstream file("tests/font/977-space.ttf", std::ios::binary | std::ios::ate);
    CHECK1529(static_cast<bool>(file));
    const std::streamsize size = file.tellg();
    CHECK1529(size > 0);
    std::vector<uint8_t> bytes(static_cast<std::size_t>(size));
    file.seekg(0, std::ios::beg);
    file.read(reinterpret_cast<char*>(bytes.data()), size);
    CHECK1529(static_cast<bool>(file));

    // The registry is a process-wide singleton, and the face this suite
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
    CHECK1529(fonts.register_webfont("dunlinlig", {[&] { return bytes; }}) >= 0);

    TestPage page;
    JsInterpreter& js = page.js;
    js.eval("var ca = document.createElement('canvas'); ca.width = 200; ca.height = 60;"
            "var cx = ca.getContext('2d');"
            "var oc = new OffscreenCanvas(200, 60); var ox = oc.getContext('2d');"
            // The advance and the ink width of one drawn string, on a state
            // `setup` writes after the three attributes are put back: "advance
            // ink" as the reference page printed them.
            "function speedBox(x, text, setup) {"
            "  x.clearRect(0, 0, 200, 60);"
            "  x.font = '20px dunlinlig'; x.textRendering = 'auto';"
            "  x.letterSpacing = '0px'; x.fontKerning = 'auto';"
            "  setup(x);"
            "  x.fillText(text, 10, 40);"
            "  var d = x.getImageData(0, 0, 200, 60).data, l = 1e9, r = -1;"
            "  for (var y = 0; y < 60; y++) for (var q = 0; q < 200; q++)"
            "    if (d[(y * 200 + q) * 4 + 3]) { if (q < l) l = q; if (q > r) r = q; }"
            "  return [+x.measureText(text).width.toFixed(3), r - l + 1].join(' ');"
            "}");

    struct Ink {
        double advance = 0;
        double width = 0;
    };
    auto ink = [&](const char* tag, const char* text, const char* setup) {
        const std::string line =
            js.eval(std::string("speedBox(") + tag + ", '" + text + "', function (x) { " + setup +
                    " })").to_string();
        Ink out;
        std::istringstream fields(line);
        fields >> out.advance >> out.width;
        CHECK1529(fields.good() || fields.eof());
        return out;
    };
    auto near = [](double got, double want) { return std::fabs(got - want) < 0.001; };

    // --- 1. the fixture, so a width means a glyph ---------------------------
    //
    // `AB` is one glyph of 32px; `A` and `B` are 20 and 24, and `A B` — a
    // ligature across a space, which the fixture also has — is 56 either way.
    for (const char* tag : {"cx", "ox"}) {
        CHECK1529(near(ink(tag, "A", "").advance, 20.0));
        CHECK1529(near(ink(tag, "B", "").advance, 24.0));
        CHECK1529(near(ink(tag, "AB", "").advance, 32.0));
        CHECK1529(near(ink(tag, "AB", "").width, 18.0));
        CHECK1529(near(ink(tag, "A B", "").advance, 56.0));
    }

    // --- 2. optimizeSpeed draws the two letters ----------------------------
    //
    // 44 is 20 + 24: `A` and `B` themselves, not a narrower ligature, and the
    // ink grows by the ten columns the second glyph's box adds.
    for (const char* tag : {"cx", "ox"}) {
        const Ink speed = ink(tag, "AB", "x.textRendering = 'optimizeSpeed';");
        CHECK1529(near(speed.advance, 44.0));
        CHECK1529(near(speed.width, 28.0));
        // The other three values keep the ligature, as Chromium does.
        CHECK1529(near(ink(tag, "AB", "x.textRendering = 'optimizeLegibility';").advance, 32.0));
        CHECK1529(near(ink(tag, "AB", "x.textRendering = 'geometricPrecision';").advance, 32.0));
        CHECK1529(near(ink(tag, "AB", "x.textRendering = 'auto';").advance, 32.0));
        // A string with no ligature to drop is untouched.
        CHECK1529(near(ink(tag, "A B", "x.textRendering = 'optimizeSpeed';").advance, 56.0));
        CHECK1529(near(ink(tag, "A", "x.textRendering = 'optimizeSpeed';").advance, 20.0));
    }

    // --- 3. it is the ligatures and not the kerning ------------------------
    //
    // Phase 717's half stands: an explicit `fontKerning` wins either way, and
    // the ligature answer is the same whether kerning is asked for or not,
    // because they are two features.
    for (const char* tag : {"cx", "ox"}) {
        CHECK1529(near(ink(tag, "AB", "x.textRendering = 'optimizeSpeed'; x.fontKerning = 'normal';").advance,
                       44.0));
        CHECK1529(near(ink(tag, "AB", "x.textRendering = 'optimizeSpeed'; x.fontKerning = 'none';").advance,
                       44.0));
        // And the letter spacing of Phase 1483 still wins over both: two
        // glyphs and two 10px spaces, 64, under either value.
        CHECK1529(near(ink(tag, "AB", "x.textRendering = 'optimizeSpeed'; x.letterSpacing = '10px';").advance,
                       64.0));
        CHECK1529(near(ink(tag, "AB", "x.letterSpacing = '10px';").advance, 64.0));
    }

    // --- 4. the attribute is state ----------------------------------------
    //
    // It is in §4.12.5.1's saved state, and the saved value is what shapes:
    // setting `auto` inside a `save()` leaves `optimizeSpeed` in effect until
    // the `restore()`, and setting it after the `restore()` is the
    // ligature again.
    for (const char* tag : {"cx", "ox"}) {
        CHECK1529(near(ink(tag, "AB",
                           "x.textRendering = 'optimizeSpeed'; x.save(); x.textRendering = 'auto';"
                           "x.restore();")
                           .advance,
                       44.0));
        CHECK1529(near(ink(tag, "AB",
                           "x.textRendering = 'optimizeSpeed'; x.save(); x.restore();"
                           "x.textRendering = 'auto';")
                           .advance,
                       32.0));
    }

    // --- 5. the shaper's own answer ---------------------------------------
    //
    // The flag the canvas now passes, graded where the glyph count is visible:
    // `kLigContextual` keeps `calt` and the required features and drops
    // `liga`/`clig`, so the fixture's `AB` ligature is not made and the two
    // letters keep their own advances.
    {
        const auto shape = [&](uint8_t flags) {
            return fonts.shape_text("AB", 20.0f, 400, "dunlinlig", false, true, true, false, 5,
                                    flags, 0u, /*script_context_danda=*/0u, kSyntheticObliqueSkew, TrueTypeFont::kCapsNone);
        };
        const auto ligated = shape(TrueTypeFont::kLigNormal);
        CHECK1529(ligated.size() == 1);
        CHECK1529(std::fabs(ligated[0].advance - 32.0f) < 0.001f);
        const auto contextual = shape(TrueTypeFont::kLigContextual);
        CHECK1529(contextual.size() == 2);
        CHECK1529(std::fabs(contextual[0].advance - 20.0f) < 0.001f);
        CHECK1529(std::fabs(contextual[1].advance - 24.0f) < 0.001f);
        // The two letters are the glyphs plain shaping chooses, so what the
        // canvas drops is the substitution and not the shaping.
        const auto plain = shape(TrueTypeFont::kLigNone);
        CHECK1529(plain.size() == 2);
        CHECK1529(plain[0].glyph == contextual[0].glyph);
        CHECK1529(plain[1].glyph == contextual[1].glyph);
    }

    // --- 6. joining survives, which is why it is not kLigNone -------------
    //
    // An Arabic word's advance is the same under both values — measured
    // against the host's own face, so this says "unchanged", not a width. The
    // joining forms are `kGsubFeatGlobal` and a canvas that dropped them to
    // win this row would be a worse bug than the one it closed.
    {
        for (const char* word : {"\\u0645\\u0627\\u0646", "e\\u0301"}) {
            const std::string plain =
                js.eval(std::string("speedBox(cx, '") + word + "', function (x) {})").to_string();
            const std::string speed =
                js.eval(std::string("speedBox(cx, '") + word +
                        "', function (x) { x.textRendering = 'optimizeSpeed'; })")
                    .to_string();
            CHECK1529(plain == speed);
        }
    }

    std::cout << "Canvas optimizeSpeed ligatures: " << checks << " checks\n";
}
