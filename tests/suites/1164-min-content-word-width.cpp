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
    near("a", 38.53); near("b", 38.53); // min and max sides of shrink-to-fit
    near("c", 65.53); near("d", 20.47); // different advances in one font
    near("e", 45.86); // UTF-8 bytes are not glyphs
    near("f", 55.33); // italic, bold and ligature shaping
    near("g", 40.53); // includes 1px cell padding on each side
    near("h", 66); near("i", 66); // direct and inherited break opportunities
    near("j", 66); // a hyphen permits a break after itself
    near("k", 67.53); near("l", 67.53); // later normal declarations reset them
}
