// Phase 1213: CSS-wide font shorthand values reset or restore the layout
// cascade's implemented longhands, rather than only the shaping features.
TEST(font_initial_and_revert_restore_the_correct_layout_font) {
    using namespace litebird;
    auto doc = HtmlParser::parse(R"HTML(<!doctype html><style>
      #parent {font:italic bold 18px/27px monospace; font-kerning:none;
               font-variant-ligatures:none; font-feature-settings:'liga' 0}
      button {padding:0;border:0;margin:0}
      .sheet {font:initial}
    </style><div id="parent">
      <button id="initial" style="font:initial">office</button>
      <button id="sheet" class="sheet">office</button>
      <button id="revert" style="font:16px/20px serif;font:revert">office</button>
      <button id="control">office</button>
      <span id="span" style="font:12px/14px serif;font:revert">office</span>
      <h1 id="heading" style="font:12px/14px serif;font:revert">office</h1>
      <button id="after" style="font:initial;font-size:22px;font-weight:700;line-height:2">office</button>
      <button id="before" style="font-size:22px;font-weight:700;line-height:2;font:initial">office</button>
      <button id="important" style="font:initial!important;font-size:22px">office</button>
      <button id="var-initial" style="font:var(--missing,initial)">office</button>
      <button id="var-revert" style="font:var(--missing,revert)">office</button>
      <button id="invalid-var" style="--f:initial;font:var(--f)">office</button>
      <button id="invalid-var-revert" style="--f:revert;font:var(--f)">office</button>
      <button id="revert-after" style="font:revert;font-size:150%">office</button>
      <button id="initial-after-revert" style="font:revert;font:initial">office</button>
      <button id="revert-after-initial" style="font:initial;font:revert">office</button>
    </div>)HTML");
    StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
    auto root = LayoutTree::build(doc, resolver, 800, 600);
    std::function<std::shared_ptr<LayoutBox>(const std::shared_ptr<LayoutBox>&, const std::string&)> find =
        [&](const std::shared_ptr<LayoutBox>& b, const std::string& id) -> std::shared_ptr<LayoutBox> {
            if (!b) return nullptr;
            if (b->node && b->node->is_element() && b->node->as_element()->get_attribute("id") == id) return b;
            for (const auto& c : b->children) if (auto found = find(c, id)) return found;
            return nullptr;
        };
    auto style = [&](const char* id) -> const ComputedStyle& { auto b = find(root, id); assert(b); return *b->style; };
    const auto& parent = style("parent");
    const auto& control = style("control");
    for (const char* id : {"initial", "sheet", "before", "important", "var-initial", "initial-after-revert"}) {
        const auto& s = style(id);
        assert(std::fabs(s.font_size - 16) < 0.01f);
        assert(s.font_family.empty());
        assert(s.font_weight == 400 && s.font_style == FontStyle::Normal);
        assert(s.line_height == -1 && s.line_height_number == -1);
        assert(s.font_kerning == FontKerning::Auto);
        assert(s.font_variant_ligatures == FontVariantLigatures::Normal);
        assert(s.font_feature_lig_enable == 0 && s.font_feature_lig_disable == 0);
    }
    for (const char* id : {"revert", "var-revert", "revert-after-initial"}) {
        const auto& s = style(id);
        assert(std::fabs(s.font_size - control.font_size) < 0.01f);
        assert(s.font_family == control.font_family && s.font_weight == control.font_weight);
        assert(s.font_style == control.font_style && s.line_height == control.line_height);
        assert(s.font_kerning == control.font_kerning);
        assert(s.font_variant_ligatures == control.font_variant_ligatures);
        assert(s.font_feature_lig_disable == control.font_feature_lig_disable);
    }
    for (const char* id : {"invalid-var", "invalid-var-revert"}) {
        const auto& s = style(id);
        assert(s.font_size == parent.font_size && s.font_family == parent.font_family);
        assert(s.font_weight == parent.font_weight && s.font_style == parent.font_style);
        assert(s.line_height == parent.line_height);
    }
    const auto& span = style("span");
    assert(span.font_size == parent.font_size && span.font_family == parent.font_family);
    assert(span.font_weight == parent.font_weight && span.font_style == parent.font_style);
    assert(span.line_height == parent.line_height && span.font_kerning == parent.font_kerning);
    const auto& heading = style("heading");
    // The UA heading font is the standard's `2em` (Phase 1299): 2em of this
    // h1's inherited 18px is 36, where the sheet used to answer a fixed 28.
    assert(heading.font_size == 36 && heading.font_weight == 700);
    assert(heading.font_family == parent.font_family && heading.font_style == parent.font_style);
    const auto& after = style("after");
    assert(after.font_size == 22 && after.font_weight == 700 && after.line_height_number == 2);
    assert(std::fabs(style("revert-after").font_size - 27) < 0.01f);

    // CSSOM serialises a shorthand followed by a longhand as individual
    // longhands; the resulting `line-height:revert` must still inherit when
    // there is no UA value, just as the original shorthand does.
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><div style="font:20px/30px monospace">
      <div id="dynamic">office</div><div id="static" style="font:revert;font-size:12px">office</div>
    </div>)HTML");
    page.js.eval("var e=document.getElementById('dynamic'); e.style.setProperty('font','revert'); e.style.setProperty('font-size','12px');");
    assert(std::fabs(page.js.eval("document.getElementById('dynamic').getBoundingClientRect().height").to_number() - 30) < 0.05);
    assert(std::fabs(page.js.eval("document.getElementById('static').getBoundingClientRect().height").to_number() - 30) < 0.05);
}
