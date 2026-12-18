// Phase 1193: explicit inherited font values override the UA form-control
// font, and a shorthand takes its place among later and earlier longhands.
TEST(inherited_fonts_replace_the_form_control_ua_font) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><style>
      html,body{margin:0} button {padding:0;border:0;margin:0}
      .rule {font:inherit} .important {font:inherit!important;font-size:12px}
    </style>
    <div style="font:16px/20px monospace">
      <button id="a" style="font:inherit">host</button>
      <button id="b" style="font:unset">host</button>
      <button id="c" class="rule">host</button>
      <button id="d" style="font-family:inherit;font-size:inherit;line-height:inherit">host</button>
      <button id="e" style="font:16px/20px monospace">host</button>
      <button id="f" style="font:inherit;font-size:12px">host</button>
      <button id="g" style="font-size:12px;font:inherit">host</button>
      <button id="h" class="important">host</button>
      <button id="ua">host</button>
    </div>
    <div style="font:20px/30px serif"><button id="serif" style="font:inherit">host</button></div>
    <div style="font:12px/1.5 monospace"><button id="number" style="font:inherit;font-size:20px">host</button></div>
    )HTML");
    auto dimension = [&](const char* id, const char* side) {
        return page.js.eval(std::string("document.getElementById('") + id + "').getBoundingClientRect()." + side).to_number();
    };
    auto near = [&](double a, double b) { assert(std::fabs(a - b) < 0.05); };
    const double host16 = FontRenderer::instance().measure_text("host", 16, 400, "monospace");
    for (const char* id : {"a", "b", "c", "d", "e", "g", "h"}) {
        near(dimension(id, "width"), host16);
        near(dimension(id, "height"), 20);
    }
    near(dimension("f", "width"), FontRenderer::instance().measure_text("host", 12, 400, "monospace"));
    near(dimension("f", "height"), 20);
    near(dimension("serif", "width"), FontRenderer::instance().measure_text("host", 20, 400, "serif"));
    near(dimension("serif", "height"), 30);
    near(dimension("number", "height"), 30); // inherited unitless multiplier, not 18px
    assert(std::fabs(dimension("ua", "height") - 20) > 1); // UA default is still applied
}
