// Phase 1302, finding 1302: `border-color`'s initial value is
// `currentcolor` (CSS Backgrounds 3 §2.1), and `currentcolor` resolves
// against the cascade's final `color` — after every declaration has been
// read, in whatever order. The engine kept the initial black: an edge no
// declaration coloured painted black where Chromium 158 painted the used
// colour (the probe page went from 6,056 differing pixels to 72; those 72
// are the separate diagonal corner split of finding 1262). The cascade now
// keeps the keyword as a bit per edge and the final pass of `resolve_style`
// paints it, so every style the cascade has finished holds a colour.
TEST(currentcolor_resolves_to_the_final_color) {
    using namespace litebird;

    const Color red{204, 0, 0, 255};         // #cc0000
    const Color blue{0, 68, 204, 255};       // #0044cc
    const Color green{0, 136, 68, 255};      // #008844
    const Color purple{136, 0, 170, 255};    // #8800aa
    const Color orange{255, 136, 0, 255};    // #ff8800

    // --- The initial value: no declaration colours the edge --------------
    {
        auto doc = HtmlParser::parse(
            "<div id='x' style='color:#cc0000;border:8px solid'></div>");
        StyleResolver resolver;
        auto st = resolver.resolve_style(doc->get_element_by_id("x"), nullptr);
        assert(st.border_color.top == red);
        assert(st.border_color.right == red);
        assert(st.border_color.bottom == red);
        assert(st.border_color.left == red);
        // The final pass paints the keyword and clears it: a style the
        // cascade has finished carries no keyword for a later reader.
        assert(st.border_color_currentcolor == 0);
    }

    // --- The keyword resolves against the cascade's final colour ---------
    // `border-color: currentcolor` is read before the `color` that answers
    // it — a later rule with a higher specificity sets that colour — and
    // still resolves to it: the resolution runs once, after the cascade.
    {
        auto doc = HtmlParser::parse(
            "<style>.a{border-color:currentcolor;border-width:8px;"
            "border-style:solid}#a{color:#008844}</style>"
            "<div class='a' id='a'></div>");
        StyleResolver resolver;
        // The resolver reads the sheets it was given, not the document's:
        // the same rules, added the way the layout pipeline adds them.
        resolver.add_stylesheet(CssParser::parse(
            ".a{border-color:currentcolor;border-width:8px;"
            "border-style:solid}#a{color:#008844}"));
        auto st = resolver.resolve_style(doc->get_element_by_id("a"), nullptr);
        assert(st.border_color.top == green);
        assert(st.border_color.right == green);
        assert(st.border_color.bottom == green);
        assert(st.border_color.left == green);
        assert(st.border_color_currentcolor == 0);
    }

    // --- One edge coloured, the rest the used colour --------------------
    {
        auto doc = HtmlParser::parse(
            "<div id='x' style='color:#8800aa;border-top:8px solid;"
            "border-right:8px solid #ff8800;border-bottom:8px solid;"
            "border-left:8px solid'></div>");
        StyleResolver resolver;
        auto st = resolver.resolve_style(doc->get_element_by_id("x"), nullptr);
        assert(st.border_color.top == purple);
        assert(st.border_color.right == orange);
        assert(st.border_color.bottom == purple);
        assert(st.border_color.left == purple);
        assert(st.border_color_currentcolor == 0);
    }

    // --- `initial` is the same value: `currentcolor` ---------------------
    {
        auto doc = HtmlParser::parse(
            "<div id='x' style='color:#0044cc;border:8px solid;"
            "border-color:initial'></div>");
        StyleResolver resolver;
        auto st = resolver.resolve_style(doc->get_element_by_id("x"), nullptr);
        assert(st.border_color.top == blue);
        assert(st.border_color.right == blue);
        assert(st.border_color.bottom == blue);
        assert(st.border_color.left == blue);
    }

    // --- A colour declaration keeps its edge out of the keyword ----------
    {
        auto doc = HtmlParser::parse(
            "<div id='x' style='color:#0044cc;border:8px solid;"
            "border-left-color:#8800aa'></div>");
        StyleResolver resolver;
        auto st = resolver.resolve_style(doc->get_element_by_id("x"), nullptr);
        assert(st.border_color.top == blue);
        assert(st.border_color.right == blue);
        assert(st.border_color.bottom == blue);
        assert(st.border_color.left == purple);
        assert(st.border_color_currentcolor == 0);
    }

    // --- Paint: the display list carries the resolved colour -------------
    // A mixed ring: the two edges whose colour came from `currentcolor` are
    // resolved before the command is built, so `edge_colors` — which a
    // uniform ring leaves unset — carries the used colour beside the one
    // declaration named.
    {
        auto doc = HtmlParser::parse(
            "<body style='margin:0'><div style='color:#8800aa;"
            "width:40px;height:30px;border-top:6px solid;"
            "border-right:6px solid #ff8800;border-bottom:6px solid;"
            "border-left:6px solid'></div></body>");
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 200.0f, 100.0f);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        size_t found = 0;
        for (const auto& command : list.commands()) {
            const auto* border = std::get_if<DrawBorderCommand>(&command);
            if (!border) continue;
            assert(border->edge_colors);
            assert(border->edge_colors->top == purple);
            assert(border->edge_colors->right == orange);
            assert(border->edge_colors->bottom == purple);
            assert(border->edge_colors->left == purple);
            ++found;
        }
        assert(found == 1);
    }
}
