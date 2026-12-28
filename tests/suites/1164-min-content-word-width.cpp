// Intrinsic word measures and neighboring break opportunities. Expected
// rectangles were measured in Chromium 158; font advances may differ by a
// few hundredths of a pixel because the engines round at different points.
TEST(min_content_uses_shaped_word_widths) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><meta charset="utf-8"><style>html,body{margin:0}table{border-spacing:2px}</style>
      <div style="width:30px;font:16px/20px monospace"><div id="a" style="float:left">host</div></div>
      <div style="width:100px;font:16px/20px monospace"><div id="b" style="float:left">host</div></div>
      <div style="width:30px;font:16px/20px serif"><div id="c" style="float:left">MMMM</div></div>
      <div style="width:0;font:16px/20px serif"><div id="d" style="float:left">iiii</div></div>
      <div style="width:30px;font:16px/20px serif"><div id="e" style="float:left">éclair</div></div>
      <div style="width:30px;font:italic bold 18px/24px sans-serif"><div id="f" style="float:left">office</div></div>
      <div style="width:30px;font:16px/20px monospace"><table><tr><td id="g">host</td></tr></table></div>
      <div style="width:70px;font:16px/20px serif"><table><tr><td id="h" style="overflow-wrap:anywhere">MMMM iii</td></tr></table></div>
      <div style="width:70px;font:16px/20px serif;word-break:break-all"><table><tr><td id="i">MMMM iii</td></tr></table></div>
      <div style="width:70px;font:16px/20px monospace"><table><tr><td id="j">one-two</td></tr></table></div>
      <div style="width:70px;font:16px/20px serif;overflow-wrap:anywhere;overflow-wrap:normal"><table><tr><td id="k">MMMM iii</td></tr></table></div>
      <div style="width:70px;font:16px/20px serif;word-break:break-all;word-break:normal"><table><tr><td id="l">MMMM iii</td></tr></table></div>
    )HTML");
    auto& js = page.js;
    auto near = [&](const char* id, double expected) {
        const std::string expr = std::string("document.getElementById('") + id + "').getBoundingClientRect().width";
        const double got = js.eval(expr).to_number();
        if (std::fabs(got - expected) >= 0.04) std::fprintf(stderr, "%s: got %.4f, expected %.4f\n", id, got, expected);
        assert(std::fabs(got - expected) < 0.04);
    };
    // Font files differ between the browser-probe machine and CI. The word
    // must agree with this machine's own shaping, not a hard-coded advance.
    auto& font = FontRenderer::instance();
    const double host = font.measure_text("host", 16, 400, "monospace");
    const double wide = font.measure_text("MMMM", 16, 400, "serif");
    near("a", host); near("b", host); // min and max sides of shrink-to-fit
    near("c", wide);
    near("d", font.measure_text("iiii", 16, 400, "serif"));
    near("e", font.measure_text("éclair", 16, 400, "serif")); // UTF-8, not bytes
    near("f", font.measure_text("office", 18, 700, "sans-serif", true));
    near("g", host + 2); // includes 1px cell padding on each side
    const double full = font.measure_text("MMMM iii", 16, 400, "serif") + 2;
    const double anywhere = std::min(66.0, full);
    near("h", anywhere); near("i", anywhere); // direct and inherited breaks
    near("j", 66); // a hyphen permits a break after itself
    const double normal = std::min(std::max(66.0, wide + 2), full);
    near("k", normal); near("l", normal); // later normal declarations reset them

    // A warmed measurement must not outlive a change to the font registry.
    // These fixture faces give Q 20px and 40px at 20px respectively.
    auto read_font = [](const char* path) {
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        assert(in); const auto n = in.tellg(); assert(n > 0);
        std::vector<uint8_t> bytes(static_cast<std::size_t>(n));
        in.seekg(0); in.read(reinterpret_cast<char*>(bytes.data()), n); assert(in);
        return bytes;
    };
    struct Restore {
        FontRenderer& target; FontRenderer saved;
        explicit Restore(FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
        ~Restore() { target = std::move(saved); }
    } restore(font);
    font.clear_webfonts();
    const auto first = read_font("tests/font/927-base.ttf");
    const auto second = read_font("tests/font/927-whole.ttf");
    const float fallback = font.measure_text("QQ", 20, 400, "Arena1164");
    assert(font.measure_text("QQ", 20, 400, "Arena1164") == fallback);
    font.register_webfont("Arena1164", {[first] { return first; }});
    assert(std::fabs(font.measure_text("QQ", 20, 400, "Arena1164") - 40) < 0.01);
    assert(std::fabs(font.measure_text("QQ", 20, 400, "Arena1164") - 40) < 0.01);
    font.clear_webfonts();
    assert(std::fabs(font.measure_text("QQ", 20, 400, "Arena1164") - fallback) < 0.01);
    font.register_webfont("Arena1164", {[second] { return second; }});
    assert(std::fabs(font.measure_text("QQ", 20, 400, "Arena1164") - 80) < 0.01);

    // Every shaping option is part of the cache key. Compare both a cold and
    // warm result with the independently shaped glyph advances.
    for (const auto& family : {"serif", "monospace", "Arena1164"}) {
        for (float size : {16.0f, 20.0f}) for (int weight : {400, 700})
        for (bool italic : {false, true}) for (bool kerning : {false, true})
        for (bool rtl : {false, true}) for (uint8_t lig : {uint8_t(0), uint8_t(TrueTypeFont::kLigNormal)}) {
            const auto glyphs = font.shape_text("office AV", size, weight, family, italic, kerning, rtl, false, 5, lig);
            float sum = 0; for (const auto& glyph : glyphs) sum += glyph.advance;
            for (int repeat = 0; repeat < 2; ++repeat)
                assert(std::fabs(font.measure_text("office AV", size, weight, family, italic, kerning, 5, rtl, false, lig) - sum) < 0.001f);
        }
    }
    for (int width_class : {3, 5, 7}) for (bool reversed : {false, true})
    for (uint32_t script : {0u, FontRenderer::kDfltScriptTag, uint32_t(0x61726162)}) {
        const auto glyphs = font.shape_text("AVATAR", 20, 400, "serif", false, true, true, reversed, width_class, TrueTypeFont::kLigNormal, script);
        float sum = 0; for (const auto& glyph : glyphs) sum += glyph.advance;
        for (int repeat = 0; repeat < 2; ++repeat)
            assert(std::fabs(font.measure_text("AVATAR", 20, 400, "serif", false, true, width_class, true, reversed, TrueTypeFont::kLigNormal, script) - sum) < 0.001f);
    }
}
