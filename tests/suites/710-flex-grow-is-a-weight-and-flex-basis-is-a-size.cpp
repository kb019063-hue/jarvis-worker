// Phase 710, finding 710: `flex-grow` is a weight and `flex-basis` is a size.
//
// The reference-engine oracle (tests/reference/, finding 704's table) grades
// `flex-grow-weighted` and `flex-grow-shrink` against Chromium 158 box for
// box, and the ledger says they agree now; this suite holds the same verdicts
// in process, plus the parts of CSS Flexbox §9.7 the corpus does not ask:
// the shrink distribution weighted by the base size, the min-width floor a
// shrink cannot cross, a min-width raising the hypothetical main size, and a
// wrapping line collected by the hypothetical size rather than by the share
// the equal split happened to give. Every number here is one Chromium lays
// out (the four grow rows are finding 704's table; the shrink rows are the
// algorithm's own arithmetic over the same page shape).
//
// The tree is the caller's: `layout_page` hands back the root and each block
// holds it for as long as the pointers it walked out are read. The first cut
// of this file walked inside the helper and returned `LayoutBox*` into a tree
// the helper had already dropped; the plain build never noticed, and the lot's
// sanitizer run did (AddressSanitizer: heap-use-after-free, run 47186324247).
TEST(flex_grow_is_a_weight_and_flex_basis_is_a_size) {
    using namespace litebird;

    // One page per question, laid out at the same 800x600 the oracle uses.
    // The nodes live on through the tree's own shared_ptrs, so the document
    // may go when the build returns; the root may not go before the last read.
    auto layout_page = [](const std::string& body_html) {
        auto doc = HtmlParser::parse("<!doctype html><body style=\"margin:0\">" +
                                     body_html + "</body>");
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        return root;
    };

    // The page's one flex container, and its items in order. The pointers
    // belong to the root the caller holds.
    auto flex_of = [](LayoutBox* root, std::vector<LayoutBox*>& items_out) {
        std::vector<LayoutBox*> stack;
        std::vector<LayoutBox*> flexes;
        stack.push_back(root);
        while (!stack.empty()) {
            LayoutBox* box = stack.back();
            stack.pop_back();
            if (box->box_type == BoxType::FlexNode) flexes.push_back(box);
            for (auto& child : box->children) stack.push_back(child.get());
        }
        assert(flexes.size() == 1);
        items_out.clear();
        for (auto& child : flexes[0]->children) items_out.push_back(child.get());
        return flexes[0];
    };

    auto near = [](float got, float want) { return std::abs(got - want) < 0.01f; };

    {   // `flex-grow: 2` beside `flex-grow: 1` over 800px is 533.333 and
        // 266.667 — weights, not an equal share (finding 704's first row).
        auto root = layout_page("<div style=\"display:flex;height:10px;width:800px\">"
                                "<div style=\"flex-grow:2;flex-basis:0;height:10px\"></div>"
                                "<div style=\"flex-grow:1;flex-basis:0;height:10px\"></div>"
                                "</div>");
        std::vector<LayoutBox*> items;
        LayoutBox* box = flex_of(root.get(), items);
        assert(near(box->dimensions.content.width, 800.0f));
        assert(items.size() == 2);
        const float x0 = box->dimensions.content.x;
        assert(near(items[0]->dimensions.content.width, 800.0f / 3.0f * 2.0f));
        assert(near(items[1]->dimensions.content.width, 800.0f / 3.0f));
        assert(near(items[0]->dimensions.content.x - x0, 0.0f));
        assert(near(items[1]->dimensions.content.x - x0, 800.0f / 3.0f * 2.0f));
    }

    {   // `flex-grow: 0` takes no part: a definite basis of 120px stays 120px
        // and the growing sibling takes the rest (finding 704's second row).
        auto root = layout_page("<div style=\"display:flex;height:10px;width:800px\">"
                                "<div style=\"flex-grow:0;flex-basis:120px;height:10px\"></div>"
                                "<div style=\"flex-grow:1;flex-basis:0;height:10px\"></div>"
                                "</div>");
        std::vector<LayoutBox*> items;
        LayoutBox* box = flex_of(root.get(), items);
        const float x0 = box->dimensions.content.x;
        assert(items.size() == 2);
        assert(near(items[0]->dimensions.content.width, 120.0f));
        assert(near(items[1]->dimensions.content.width, 680.0f));
        assert(near(items[0]->dimensions.content.x - x0, 0.0f));
        assert(near(items[1]->dimensions.content.x - x0, 120.0f));
    }

    {   // The gap comes out before any share: `flex: 1 1 auto` and
        // `flex: 2 1 auto` with `column-gap: 10px` over 800px share 790,
        // and the line does not overflow it (finding 704's third row).
        auto root = layout_page("<div style=\"display:flex;height:20px;width:800px;gap:10px\">"
                                "<div style=\"flex:1 1 auto;height:20px\"></div>"
                                "<div style=\"flex:2 1 auto;height:20px\"></div>"
                                "</div>");
        std::vector<LayoutBox*> items;
        LayoutBox* box = flex_of(root.get(), items);
        const float x0 = box->dimensions.content.x;
        assert(items.size() == 2);
        assert(near(items[0]->dimensions.content.width, 790.0f / 3.0f));
        assert(near(items[1]->dimensions.content.width, 790.0f / 3.0f * 2.0f));
        assert(near(items[0]->dimensions.content.x - x0, 0.0f));
        assert(near(items[1]->dimensions.content.x - x0, 790.0f / 3.0f + 10.0f));
        // The old equal split gave 400 + 10 + 400 in an 800px line.
        assert(near(items[1]->dimensions.content.x - x0 + items[1]->dimensions.content.width,
                    800.0f));
    }

    {   // A definite basis beside an auto one: 300px and 0px share the 490px
        // the 10px gap leaves, one for one (finding 704's fourth row).
        auto root = layout_page("<div style=\"display:flex;height:20px;width:800px;gap:10px\">"
                                "<div style=\"flex:1 1 300px;height:20px\"></div>"
                                "<div style=\"flex:1 1 auto;height:20px\"></div>"
                                "</div>");
        std::vector<LayoutBox*> items;
        LayoutBox* box = flex_of(root.get(), items);
        const float x0 = box->dimensions.content.x;
        assert(items.size() == 2);
        assert(near(items[0]->dimensions.content.width, 545.0f));
        assert(near(items[1]->dimensions.content.width, 245.0f));
        assert(near(items[0]->dimensions.content.x - x0, 0.0f));
        assert(near(items[1]->dimensions.content.x - x0, 555.0f));
    }

    {   // Negative free space is given up by the shrink factors weighted by
        // the base size (§9.7.2): two 150px items in 200px with shrink 1 and
        // 2 give up 100px as 33.333 and 66.667.
        auto root = layout_page("<div style=\"display:flex;width:200px\">"
                                "<div style=\"width:150px;height:10px;flex-shrink:1\"></div>"
                                "<div style=\"width:150px;height:10px;flex-shrink:2\"></div>"
                                "</div>");
        std::vector<LayoutBox*> items;
        LayoutBox* box = flex_of(root.get(), items);
        const float x0 = box->dimensions.content.x;
        assert(items.size() == 2);
        assert(near(items[0]->dimensions.content.width, 150.0f - 100.0f / 3.0f));
        assert(near(items[1]->dimensions.content.width, 150.0f - 200.0f / 3.0f));
        assert(near(items[0]->dimensions.content.x - x0, 0.0f));
        assert(near(items[1]->dimensions.content.x - x0, 150.0f - 100.0f / 3.0f));
        assert(near(items[0]->dimensions.content.width + items[1]->dimensions.content.width,
                    200.0f));
    }

    {   // A shrink stops at the item's min-width, and what the frozen item
        // cannot give up falls to the rest: 150 + 150 in 200 with the first
        // floored at 120 lands on 120 and 80.
        auto root = layout_page("<div style=\"display:flex;width:200px\">"
                                "<div style=\"width:150px;height:10px;min-width:120px\"></div>"
                                "<div style=\"width:150px;height:10px\"></div>"
                                "</div>");
        std::vector<LayoutBox*> items;
        LayoutBox* box = flex_of(root.get(), items);
        assert(items.size() == 2);
        assert(near(items[0]->dimensions.content.width, 120.0f));
        assert(near(items[1]->dimensions.content.width, 80.0f));
        assert(near(items[0]->dimensions.content.width + items[1]->dimensions.content.width,
                    200.0f));
    }

    {   // A min-width raises the hypothetical main size before any share is
        // computed (§9.2.3): `flex-basis: 0` with `min-width: 300px` and no
        // grow is 300px, not 0.
        auto root = layout_page("<div style=\"display:flex;height:10px;width:800px\">"
                                "<div style=\"flex-grow:0;flex-basis:0;min-width:300px;height:10px\"></div>"
                                "</div>");
        std::vector<LayoutBox*> items;
        LayoutBox* box = flex_of(root.get(), items);
        assert(items.size() == 1);
        assert(near(items[0]->dimensions.content.width, 300.0f));
    }

    {   // A wrapping line is collected by the hypothetical main size (§8.1),
        // not by the share the equal split gave: three `flex: 1 1 100px`
        // items with an 8px gap in 220px put two on the first line (208) and
        // one on the second, each line resolving its own free space.
        auto root = layout_page("<div style=\"display:flex;flex-wrap:wrap;width:220px;gap:8px\">"
                                "<div style=\"flex:1 1 100px;height:20px\"></div>"
                                "<div style=\"flex:1 1 100px;height:20px\"></div>"
                                "<div style=\"flex:1 1 100px;height:20px\"></div>"
                                "</div>");
        std::vector<LayoutBox*> items;
        LayoutBox* box = flex_of(root.get(), items);
        const float x0 = box->dimensions.content.x;
        const float y0 = box->dimensions.content.y;
        assert(items.size() == 3);
        assert(near(items[0]->dimensions.content.width, 106.0f));
        assert(near(items[1]->dimensions.content.width, 106.0f));
        assert(near(items[0]->dimensions.content.x - x0, 0.0f));
        assert(near(items[1]->dimensions.content.x - x0, 114.0f));
        // The third asks for a line of its own: 100 + 8 + 100 + 8 + 100 is
        // 316, past 220 — and there it grows over the whole 220px.
        assert(near(items[2]->dimensions.content.width, 220.0f));
        assert(near(items[2]->dimensions.content.x - x0, 0.0f));
        assert(near(items[2]->dimensions.content.y - y0, 28.0f));
    }
}