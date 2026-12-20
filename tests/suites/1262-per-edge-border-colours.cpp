// Phase 1262, finding 1262: `border-top-color` and `border-left-color` are
// different declarations and Chromium keeps their values apart. The engine
// stored one colour field, so whichever declaration the cascade applied last
// painted all four edges (measured against Chromium 158.0.0: a box with four
// border colours painted entirely in the fourth, and a collapsed table's
// sides took the top edge's colour). Each edge now carries its own colour
// through parsing, the collapsed-border resolver and DrawBorderCommand.
// `currentcolor` for an edge no declaration coloured, and the diagonal split
// of a corner where two colours meet, are separate and still open.
TEST(per_edge_border_colours_are_kept_apart) {
    using namespace litebird;

    // --- Parsing: a longhand colours its own edge -------------------------
    {
        auto doc = HtmlParser::parse(
            "<div id='x' style='border-top-color: red; border-left-color: blue'></div>");
        StyleResolver resolver;
        auto st = resolver.resolve_style(doc->get_element_by_id("x"), nullptr);
        assert(st.border_color.top == Color(255, 0, 0, 255));
        assert(st.border_color.left == Color(0, 0, 255, 255));
        // The two declarations touched their own edges only.
        assert(st.border_color.right != st.border_color.top);
        assert(st.border_color.bottom != st.border_color.left);
    }

    // --- A later longhand overwrites one edge of a shorthand --------------
    {
        auto doc = HtmlParser::parse(
            "<div id='x' style='border: 2px solid #00ff00; border-left-color: #ff0000'></div>");
        StyleResolver resolver;
        auto st = resolver.resolve_style(doc->get_element_by_id("x"), nullptr);
        const Color green{0, 255, 0, 255};
        const Color red{255, 0, 0, 255};
        assert(st.border_color.top == green);
        assert(st.border_color.right == green);
        assert(st.border_color.bottom == green);
        assert(st.border_color.left == red);
    }

    // --- `border-color` takes one to four values, top right bottom left ---
    {
        auto doc = HtmlParser::parse(
            "<div id='x' style='border-color: #ff0000 #0000ff'></div>");
        StyleResolver resolver;
        auto st = resolver.resolve_style(doc->get_element_by_id("x"), nullptr);
        const Color red{255, 0, 0, 255};
        const Color blue{0, 0, 255, 255};
        assert(st.border_color.top == red);
        assert(st.border_color.bottom == red);
        assert(st.border_color.left == blue);
        assert(st.border_color.right == blue);
    }

    // --- Paint: DrawBorderCommand carries the four colours ----------------
    {
        auto doc = HtmlParser::parse(
            "<body style='margin:0'><div style='width:40px;height:30px;"
            "border-top:3px solid #cc2222;border-left:3px solid #2244aa;"
            "border-right:3px solid #ffcc00;border-bottom:3px solid #00aa00'>"
            "</div></body>");
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 200.0f, 100.0f);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        const Color top{0xcc, 0x22, 0x22, 255};
        const Color left{0x22, 0x44, 0xaa, 255};
        const Color right{0xff, 0xcc, 0x00, 255};
        const Color bottom{0x00, 0xaa, 0x00, 255};
        size_t found = 0;
        for (const auto& command : list.commands()) {
            const auto* border = std::get_if<DrawBorderCommand>(&command);
            if (!border) continue;
            assert(border->edge_colors);
            assert(border->edge_colors->top == top);
            assert(border->edge_colors->left == left);
            assert(border->edge_colors->right == right);
            assert(border->edge_colors->bottom == bottom);
            assert(border->color == top);
            ++found;
        }
        assert(found == 1);
    }

    // --- The collapsed-border resolver carries each side's own colour -----
    // The page of the reftest's table twin: cells with blue sides and red
    // top/bottom. Every vertical band is the cells' blue and every
    // horizontal band their red; before, the last colour written painted the
    // whole ring.
    {
        auto doc = HtmlParser::parse(R"(
            <body style='margin:0'>
            <table id='t' style='border-collapse:collapse'>
              <tr><td style='width:40px;height:24px;padding:0;border-left:2px solid #2244aa;border-right:2px solid #2244aa;border-top:6px solid #cc2222;border-bottom:6px solid #cc2222'></td>
                  <td style='width:40px;height:24px;padding:0;border-left:2px solid #2244aa;border-right:2px solid #2244aa;border-top:6px solid #cc2222;border-bottom:6px solid #cc2222'></td></tr>
              <tr><td style='width:40px;height:24px;padding:0;border-left:2px solid #2244aa;border-right:2px solid #2244aa;border-top:6px solid #cc2222;border-bottom:6px solid #cc2222'></td>
                  <td style='width:40px;height:24px;padding:0;border-left:2px solid #2244aa;border-right:2px solid #2244aa;border-top:6px solid #cc2222;border-bottom:6px solid #cc2222'></td></tr>
            </table></body>
        )");
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 300.0f, 200.0f);
        assert(root);
        auto table = find_box_by_id(root, "t");
        assert(table);
        auto bands = LayoutBox::collapsed_bands_of(table.get());
        assert(bands && !bands->empty());
        const Color blue{0x22, 0x44, 0xaa, 255};
        const Color red{0xcc, 0x22, 0x22, 255};
        size_t vertical = 0;
        size_t horizontal = 0;
        for (const auto& band : *bands) {
            if (band.vertical) {
                assert(band.color == blue);
                ++vertical;
            } else {
                assert(band.color == red);
                ++horizontal;
            }
        }
        assert(vertical > 0 && horizontal > 0);
    }
}
