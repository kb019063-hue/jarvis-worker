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
    <div style="font:20px/30px serif"><button id="serif" style="font:inherit">host</button>
      <button id="relative" style="font:inherit;font-size:150%">host</button>
      <button id="relative-em" style="font:inherit;font-size:1.5em">host</button>
    </div>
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
    for (const char* id : {"relative", "relative-em"}) {
        near(dimension(id, "width"), FontRenderer::instance().measure_text("host", 30, 400, "serif"));
    }
    near(dimension("number", "height"), 30); // inherited unitless multiplier, not 18px
    assert(std::fabs(dimension("ua", "height") - 20) > 1); // UA default is still applied

    // Read the layout cascade itself: the script-facing computed-style reader
    // is separate and already answered these inherited values on main.
    auto doc = HtmlParser::parse(R"HTML(<!doctype html><style>
      #parent { font:italic bold 18px/1.5 monospace; font-kerning:none;
                font-variant-ligatures:none; font-feature-settings:'liga' 0 }
      button { font-style:normal; font-weight:400; font-kerning:normal;
               font-variant-ligatures:normal; font-feature-settings:normal }
    </style><div id="parent">
      <button id="all" style="font:inherit">host</button>
      <button id="parts" style="font-style:inherit;font-weight:inherit;font-kerning:inherit;
          font-variant-ligatures:inherit;font-feature-settings:inherit">host</button>
      <button id="reset" style="font:inherit;font-style:normal;font-weight:400">host</button>
    </div>)HTML");
    StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
    auto root = LayoutTree::build(doc, resolver, 800, 600);
    std::function<std::shared_ptr<LayoutBox>(const std::shared_ptr<LayoutBox>&, const std::string&)> find =
        [&](const std::shared_ptr<LayoutBox>& box, const std::string& id) -> std::shared_ptr<LayoutBox> {
            if (!box) return nullptr;
            if (box->node && box->node->is_element() && box->node->as_element()->get_attribute("id") == id) return box;
            for (const auto& child : box->children) if (auto found = find(child, id)) return found;
            return nullptr;
        };
    auto parent = find(root, "parent");
    auto all = find(root, "all");
    auto parts = find(root, "parts");
    auto reset = find(root, "reset");
    assert(parent && all && parts && reset);
    for (const auto& child : {all, parts}) {
        assert(child->style->font_weight == parent->style->font_weight);
        assert(child->style->font_style == parent->style->font_style);
        assert(child->style->font_kerning == parent->style->font_kerning);
        assert(child->style->font_variant_ligatures == parent->style->font_variant_ligatures);
        assert(child->style->font_feature_lig_disable == parent->style->font_feature_lig_disable);
    }
    assert(all->style->line_height_number == parent->style->line_height_number);
    assert(reset->style->font_style == FontStyle::Normal && reset->style->font_weight == 400);
}
