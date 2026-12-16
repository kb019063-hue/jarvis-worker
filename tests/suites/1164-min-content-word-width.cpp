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
}
