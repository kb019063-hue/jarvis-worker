// Phase 1238, finding 1238: a list item has a marker -- `display: list-item`
// makes the marker box, `list-style-type` says what is in it (`disc`,
// `circle`, `square`, `decimal`, the nesting rules of the sheet), and the
// marker stands outside the principal box. Row 27 (task 873), step 3.
//
// Before the phase the layout sheet made `li` a plain block: the item drew its
// text at the indent Phase 1130 gave it and no bullet or number anywhere,
// while `getComputedStyle` answered `list-item`, `disc` and `decimal` from the
// standard's sheet.
//
// Chromium 158, measured 19 December 2026 with
// `body { margin: 0; font: 16px/20px monospace }` (a line is 20px in both
// engines, and the sheet's indent puts every item's border box at x = 40): the
// bullet's ink sits at x 23..27 and the item's text at x 41, so the marker's
// advance box ends at the item's border edge, x = 40; an `ol` draws `1. ` (two
// glyphs and the space of the suffix, ending at 40 again); a `li` with its own
// `padding-left: 20px` moves its text to x = 60 and leaves the bullet exactly
// where it was -- the marker is anchored to the border box, not the content
// box; `list-style-type: none` draws nothing; a nested list's items draw
// `circle` from the sheet's nesting rules. The engine's own glyph advance is
// its own (10px at 16px monospace, where Chromium's is 9.6), so the suite
// asserts the anchor, the content and the colour, and the width only as the
// distance the marker hangs outside its item.
//
// The marker is not script-visible -- no DOM API answers for a pseudo box --
// so the suite reads the layout tree and the display list the way the engine
// itself does (the model of Phase 1006): `LayoutTree::build`, the boxes'
// `is_marker` children, and `DisplayList::build` for what is painted.
TEST(a_list_item_has_a_marker) {
    using namespace litebird;

    auto build = [](const std::string& html) -> std::shared_ptr<LayoutBox> {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver =
            DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        return root;
    };

    auto box_of = [](const std::shared_ptr<LayoutBox>& root,
                     const std::string& id) -> std::shared_ptr<LayoutBox> {
        std::shared_ptr<LayoutBox> found;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& b) {
                if (!b || found) return;
                if (b->node && b->node->is_element() &&
                    b->node->as_element()->get_attribute("id") == id) {
                    found = b;
                    return;
                }
                for (const auto& ch : b->children) walk(ch);
            };
        walk(root);
        return found;
    };

    auto marker_of = [](const std::shared_ptr<LayoutBox>& li) -> LayoutBox* {
        for (const auto& ch : li->children) {
            if (ch->is_marker) return ch.get();
        }
        return nullptr;
    };

    auto assert_near = [](float got, float want, const char* what) {
        if (got < want - 0.01f || got > want + 0.01f) {
            std::cerr << "list-marker " << what << ": got " << got << ", want " << want << "\n";
            assert(false);
        }
    };

    const std::string page_html = R"HTML(<!doctype html>
<style>
  body { margin: 0; font: 16px/20px monospace; }
  ul.noned  { list-style-type: none; }
  ul.squared { list-style: square; } /* the shorthand, not the longhand */
  li.noned-item { list-style-type: none; }
  li.padded { padding-left: 20px; }
  li.crimson { color: rgb(180, 30, 30); }
</style>
<ul id="u1"><li id="l1">one</li><li id="l2" class="padded">two</li></ul>
<ol id="o1"><li id="l3">one</li><li id="l4">two</li></ol>
<ul id="u2"><li id="l5">a<ul id="u3"><li id="l6">b</li><li id="l7">c</li></ul></li><li id="l8">d</li></ul>
<ul id="u4" class="noned"><li id="l9">none</li></ul>
<ul id="u5" class="squared"><li id="l10">square</li></ul>
<ul id="u6"><li id="l11" class="noned-item">override</li><li id="l12" class="crimson">red</li></ul>
<ol id="o2"><li id="l13">x<ol id="o3"><li id="l14">y</li></ol></li><li id="l15">z</li></ol>
</body></html>)HTML";
    auto root = build(page_html);

    // The principal boxes: the items are where Phase 1130 and Chromium put
    // them -- the marker must not have moved one.
    const struct { const char* id; float x, y, w, h; } items[] = {
        {"l1", 40, 16, 760, 20},  {"l2", 40, 36, 760, 20},
        {"l3", 40, 72, 760, 20},  {"l4", 40, 92, 760, 20},
        {"l5", 40, 128, 760, 60}, {"l6", 80, 148, 720, 20},
        {"l7", 80, 168, 720, 20}, {"l8", 40, 188, 760, 20},
        {"l9", 40, 224, 760, 20}, {"l10", 40, 260, 760, 20},
        {"l11", 40, 296, 760, 20}, {"l12", 40, 316, 760, 20},
        {"l13", 40, 352, 760, 40}, {"l14", 80, 372, 720, 20},
        {"l15", 40, 392, 760, 20},
    };
    for (const auto& it : items) {
        const auto box = box_of(root, it.id);
        if (!box) {
            std::cerr << "list-marker no box for " << it.id << "\n";
            assert(false);
        }
        const Rect r = box->dimensions.border_box();
        assert_near(r.x, it.x, it.id);
        assert_near(r.y, it.y, it.id);
        assert_near(r.width, it.w, it.id);
        assert_near(r.height, it.h, it.id);
    }

    // The marker stands outside the principal box: its inline-end edge is the
    // item's border-box left edge, on the item's first line. Its content is
    // the sheet's `list-style-type`; what it inherits is the item's font and
    // colour.
    auto assert_marker = [&](const char* li_id, const char* glyph, float border_x,
                             float top, const char* what) {
        const auto li = box_of(root, li_id);
        LayoutBox* m = marker_of(li);
        if (!m) {
            std::cerr << "list-marker no marker for " << what << " (" << li_id << ")\n";
            assert(false);
        }
        if (m->text != glyph) {
            std::cerr << "list-marker " << what << ": marker text is \"" << m->text
                      << "\", want \"" << glyph << "\"\n";
            assert(false);
        }
        const Rect r = m->dimensions.content;
        if (!(r.width > 0.0f)) {
            std::cerr << "list-marker " << what << ": marker has no width\n";
            assert(false);
        }
        assert_near(r.x + r.width, border_x, what);
        assert_near(r.y, top, what);
        assert_near(r.height, 20.0f, what);
        // Outside the principal box: the whole marker is left of the item's
        // border edge.
        if (r.x + r.width > li->dimensions.border_box().x + 0.01f) {
            std::cerr << "list-marker " << what << ": marker ends inside the item\n";
            assert(false);
        }
    };

    // The discs of the first list, and the item whose own padding does not
    // move its marker (Chromium's answer above).
    assert_marker("l1", "\u2022 ", 40.0f, 16.0f, "the first disc");
    assert_marker("l2", "\u2022 ", 40.0f, 36.0f, "the padded item's disc");
    // The `ol`'s decimal markers, numbered.
    assert_marker("l3", "1. ", 40.0f, 72.0f, "the first decimal");
    assert_marker("l4", "2. ", 40.0f, 92.0f, "the second decimal");
    // The nesting rules of the sheet: the items of a list inside a list are
    // `circle`, the outer list's own items are `disc`.
    assert_marker("l5", "\u2022 ", 40.0f, 128.0f, "the outer item's disc");
    assert_marker("l6", "\u25E6 ", 80.0f, 148.0f, "the nested item's circle");
    assert_marker("l7", "\u25E6 ", 80.0f, 168.0f, "the nested item's circle");
    assert_marker("l8", "\u2022 ", 40.0f, 188.0f, "the item after the nested list");
    // The author's `list-style-type` over the sheet's.
    assert_marker("l10", "\u25AA ", 40.0f, 260.0f, "the author's square");
    // The item's colour is the marker's colour (it inherits what inherits).
    {
        const auto li = box_of(root, "l12");
        LayoutBox* m = marker_of(li);
        if (!m) {
            std::cerr << "list-marker no marker for the crimson item\n";
            assert(false);
        }
        const Color want(180, 30, 30, 255);
        if (m->style->color.r != want.r || m->style->color.g != want.g ||
            m->style->color.b != want.b) {
            std::cerr << "list-marker the crimson item: marker colour is not the item's\n";
            assert(false);
        }
    }

    // `list-style-type: none` makes no marker -- on the list and on the item.
    for (const char* id : {"l9", "l11"}) {
        if (marker_of(box_of(root, id))) {
            std::cerr << "list-marker " << id << ": `none` made a marker\n";
            assert(false);
        }
    }

    // The numbering is the list-item counter: reset by an `ol`, incremented
    // by an `li`. The nested list's item is 1 of its own `ol`; the item after
    // the nested list continues the outer count.
    assert_marker("l13", "1. ", 40.0f, 352.0f, "the outer list's first");
    assert_marker("l14", "1. ", 80.0f, 372.0f, "the nested list's own first");
    assert_marker("l15", "2. ", 40.0f, 392.0f, "the item the nested list left off");

    // What is painted: the marker's text is a DrawText command at the place
    // `resolve_list_markers` gave it, from the marker's own style -- and no
    // command paints a marker where `none` was asked.
    const DisplayList list = DisplayList::build(root);
    int bullets = 0, circles = 0, squares = 0, decimals = 0;
    bool none_page_text = false;
    bool bullet_at_first_place = false;
    bool first_text_at_content_edge = false;
    for (const auto& cmd : list.commands()) {
        if (!std::holds_alternative<DrawTextCommand>(cmd)) continue;
        const DrawTextCommand& t = std::get<DrawTextCommand>(cmd);
        // The item's own text paints where the item's content box begins --
        // a marker that leaked into the line would carry the text to the
        // right of the marker's width (59.27 for the first item here).
        if (t.text == "one" && t.position.y == 16.0f) {
            first_text_at_content_edge = t.position.x == 40.0f;
        }
        if (t.text == "\u2022 ") ++bullets;
        if (t.text == "\u25E6 ") ++circles;
        if (t.text == "\u25AA ") ++squares;
        if (t.text == "1. " || t.text == "2. ") ++decimals;
        if (t.text == "none") none_page_text = true;
        if (t.text == "\u2022 " && t.position.y == 16.0f && t.position.x < 40.0f) {
            bullet_at_first_place = true;
        }
    }
    if (bullets != 5) {
        std::cerr << "list-marker painted " << bullets << " bullets, want 5\n";
        assert(false);
    }
    if (circles != 2 || squares != 1 || decimals != 5) {
        std::cerr << "list-marker painted " << circles << " circles, " << squares
                  << " squares, " << decimals << " decimals\n";
        assert(false);
    }
    if (!bullet_at_first_place) {
        std::cerr << "list-marker the first bullet is not at the first item's line\n";
        assert(false);
    }
    if (!first_text_at_content_edge) {
        std::cerr << "list-marker the first item's text does not paint at its content edge\n";
        assert(false);
    }
    if (!none_page_text) {
        std::cerr << "list-marker the `none` list's own text did not paint\n";
        assert(false);
    }

    // The mend the review of the first trial asked for, held where the
    // mutations must find it: a `list-item` that is a flex or grid item
    // blockifies (Display 3 §2.7, Chromium 158 paints no bullet there), and
    // no marker is a part of any intrinsic width -- the space for it is the
    // list's padding, so a floated list, a table cell and a flex row read
    // the item's content and not the item's content plus the bullet.
    const std::string mend_html = R"HTML(<!doctype html>
<style>
  body { margin: 0; font: 16px/20px monospace; }
</style>
<ul id="fl" style="display:flex"><li id="f1">one</li><li id="f2">two</li></ul>
<ul id="gr" style="display:grid; grid-template-columns: 1fr 1fr"><li id="g1">aa</li></ul>
<ul id="fu" style="float:left"><li id="w1">fit</li></ul>
<li id="fw" style="float:left; padding: 0">float li</li>
<ul id="nu"><li id="w2">normal</li></ul>
</body></html>)HTML";
    auto mend_root = build(mend_html);
    const auto flex_item = box_of(mend_root, "f1");
    const auto grid_item = box_of(mend_root, "g1");
    if (!flex_item || !grid_item) {
        std::cerr << "list-marker no flex or grid item box\n";
        assert(false);
    }
    if (marker_of(flex_item) || marker_of(grid_item)) {
        std::cerr << "list-marker a flex/grid item grew a marker\n";
        assert(false);
    }
    // The item's own width is its content's. A floated list is laid out at
    // its own max-content width, so its item's width is the answer the
    // intrinsic walk gave: `fit` is one word of three monospace glyphs,
    // 28.8984px, with neither `min-content`'s nor `max-content`'s marker
    // width (19.2656) added, and the floated item itself is 77.0625px, its
    // eight glyphs, not the bullet's width beside them.
    const auto floated_item = box_of(mend_root, "w1");
    const auto floated_li = box_of(mend_root, "fw");
    if (!floated_item || !floated_li) {
        std::cerr << "list-marker no floated item box\n";
        assert(false);
    }
    assert_near(floated_item->dimensions.border_box().width, 28.8984f,
                "the floated list item's width");
    assert_near(floated_li->dimensions.border_box().width, 77.0625f,
                "the floated item's own width");
    // The flex row lays its items side by side at their own widths: the
    // second item starts where the first item's text ends, not where a
    // bullet would have pushed it (68.8984, not 88.1641).
    const DisplayList mend_list = DisplayList::build(mend_root);
    int mend_bullets = 0;
    bool flex_second_at_own_place = false;
    bool grid_item_at_own_place = false;
    for (const auto& cmd : mend_list.commands()) {
        if (!std::holds_alternative<DrawTextCommand>(cmd)) continue;
        const DrawTextCommand& t = std::get<DrawTextCommand>(cmd);
        if (t.text == "\u2022 ") ++mend_bullets;
        if (t.text == "two" && t.position.y == 16.0f) {
            flex_second_at_own_place = t.position.x > 68.88f && t.position.x < 68.92f;
        }
        if (t.text == "aa" && t.position.y == 52.0f) {
            grid_item_at_own_place = t.position.x == 40.0f;
        }
    }
    // Only the flow items paint a bullet: the floated list's, the floated
    // item's own, and the normal list's; the flex and grid items paint none.
    if (mend_bullets != 3) {
        std::cerr << "list-marker the mend page painted " << mend_bullets << " bullets, want 3\n";
        assert(false);
    }
    if (!flex_second_at_own_place) {
        std::cerr << "list-marker the second flex item is not where its item's width puts it\n";
        assert(false);
    }
    if (!grid_item_at_own_place) {
        std::cerr << "list-marker the grid item is not where its cell puts it\n";
        assert(false);
    }
}
