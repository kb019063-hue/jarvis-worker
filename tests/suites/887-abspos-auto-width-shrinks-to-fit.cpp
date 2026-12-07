// Phase 887, finding 887: an absolutely positioned box with `width: auto` was
// laid out at the full containing-block width instead of CSS 2.1 §10.3.7's
// shrink-to-fit width (or, with `left` and `right` both stated, had its children
// laid out at `cb.width` before its width was overwritten). Every pixel figure
// below is the Chromium 158 content or border box of the same markup, also
// graded in tests/reference/corpus/abspos-auto-width.html.

std::shared_ptr<LayoutBox> find_box_887(const std::shared_ptr<LayoutBox>& tree, const std::string& id) {
    if (!tree) return nullptr;
    if (tree->node && tree->node->is_element() && tree->node->as_element()->id() == id) return tree;
    for (const auto& child : tree->children) {
        if (auto hit = find_box_887(child, id)) return hit;
    }
    return nullptr;
}

TEST(absolutely_positioned_auto_width_shrinks_to_fit) {
    using namespace litebird;

    const std::string css =
        "html,body{margin:0;padding:0}"
        ".rel{position:relative;width:300px;height:40px;margin-bottom:4px}"
        ".a{position:absolute;padding:5px;border:3px solid #000}"
        ".blk{width:80px;height:10px}";

    auto build = [&](const std::string& rows) {
        auto doc = HtmlParser::parse("<!doctype html><style>" + css + "</style>" + rows);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        return root;
    };
    auto content = [&](const std::shared_ptr<LayoutBox>& root, const std::string& id) {
        auto box = find_box_887(root, id);
        assert(box);
        return box->dimensions.content;
    };
    auto border_box = [&](const std::shared_ptr<LayoutBox>& root, const std::string& id) {
        auto box = find_box_887(root, id);
        assert(box && box->node && box->node->is_element());
        return box->node->as_element()->bounding_box();
    };
    auto at_xywh = [](const Rect& r, float x, float y, float w, float h) {
        if (!(std::abs(r.x - x) < 0.01f && std::abs(r.y - y) < 0.01f &&
              std::abs(r.width - w) < 0.01f && std::abs(r.height - h) < 0.01f)) {
            std::fprintf(stderr, "      rect mismatch: got (%g, %g, %g, %g), want (%g, %g, %g, %g)\n",
                         r.x, r.y, r.width, r.height, x, y, w, h);
        }
        assert(std::abs(r.x - x) < 0.01f && std::abs(r.y - y) < 0.01f &&
               std::abs(r.width - w) < 0.01f && std::abs(r.height - h) < 0.01f);
    };
    // Checks x, width, height and the content-y offset inside the `.rel` parent,
    // so adding a row above a case never shifts its expected y.
    auto in_rel = [&](const std::shared_ptr<LayoutBox>& tree, const std::string& id,
                      float x, float dy, float w, float h) {
        auto box = find_box_887(tree, id);
        assert(box);
        auto parent = box->parent.lock();
        assert(parent);
        const Rect& r = box->dimensions.content;
        at_xywh(r, x, parent->dimensions.content.y + dy, w, h);
    };

    const std::string rows = R"html(
      <div class="rel"><div id="st" class="a"><div class="blk"></div></div></div>
      <div class="rel"><div id="lf" class="a" style="left:20px"><div class="blk"></div></div></div>
      <div class="rel"><div id="rt" class="a" style="right:20px"><div class="blk"></div></div></div>
      <div class="rel"><div id="both" class="a" style="left:20px;right:30px"><div id="half" style="width:50%;height:10px"></div></div></div>
      <div class="rel"><div id="wide" class="a" style="left:100px"><div class="blk" style="width:400px"></div></div></div>
      <div class="rel"><div id="wrap" class="a" style="left:100px"><div style="display:inline-block;width:120px;height:10px"></div><div style="display:inline-block;width:120px;height:10px"></div></div></div>
      <div class="rel"><div id="maxw" class="a" style="max-width:60px"><div class="blk"></div></div></div>
      <div class="rel"><div id="minw" class="a" style="min-width:150px"><div class="blk"></div></div></div>
      <div class="rel"><div id="bbmin" class="a" style="box-sizing:border-box;min-width:100px"><div class="blk" style="width:40px"></div></div></div>
      <div class="rel"><div id="pctmin" class="a" style="min-width:50%"><div class="blk"></div></div></div>
      <div class="rel"><div id="empty" class="a"></div></div>
      <div class="rel"><div id="outer" class="a"><div id="inner" style="position:absolute;padding:2px"><div class="blk" style="width:55px"></div></div></div></div>
      <div class="rel"><div id="mauto0" class="a" style="left:10px;width:80px;margin-left:auto"><div class="blk" style="width:20px"></div></div></div>
      <div class="rel"><div id="mauto1" class="a" style="left:10px;right:20px;width:80px;margin-left:auto"><div class="blk" style="width:20px"></div></div></div>
      <div class="rel"><div id="mauto2" class="a" style="left:10px;margin:auto"><div class="blk"></div></div></div>
      <div class="rel"><div id="pctp" style="position:absolute;padding:5%;border:3px solid #000"><div class="blk"></div></div></div>
      <div class="rel"><div id="pctw" class="a" style="width:50%"><div class="blk"></div></div></div>
      <div class="rel"><div id="fnow" class="a" style="display:flex;left:260px"><div style="width:50px;height:10px;flex:none"></div><div style="width:50px;height:10px;flex:none"></div></div></div>
      <div class="rel"><div id="fwrap" class="a" style="display:flex;flex-wrap:wrap;left:100px"><div style="width:120px;height:10px;flex:none"></div><div style="width:120px;height:10px;flex:none"></div></div></div>
    )html";

    auto root = build(rows);

    // 1. Static position, left only, right only: the border box hugs the 80px
    //    child plus 16px of padding and border (96, not 300).
    {
        const Rect st = border_box(root, "st");
        assert(std::abs(st.x - 0.0f) < 0.01f && std::abs(st.width - 96.0f) < 0.01f);
        const Rect lf = border_box(root, "lf");
        assert(std::abs(lf.x - 20.0f) < 0.01f && std::abs(lf.width - 96.0f) < 0.01f);
        const Rect rt = border_box(root, "rt");
        assert(std::abs(rt.x - 184.0f) < 0.01f && std::abs(rt.width - 96.0f) < 0.01f);
    }

    // 2. `left:20px; right:30px; width:auto`: content width 300-20-30-16 = 234,
    //    and a `width:50%` child is laid out inside *that* width: 117 (was 142,
    //    half of 284, before the width was solved ahead of layout).
    in_rel(root, "both", 28.0f, 8.0f, 234.0f, 10.0f);
    at_xywh(content(root, "half"), 28.0f, content(root, "both").y, 117.0f, 10.0f);

    // 3. Unbreakable content wider than the room beside `left:100px` floors at
    //    min-content (400), overflowing the 300px container rather than
    //    squeezing to 184 or stretching to 284.
    in_rel(root, "wide", 108.0f, 8.0f, 400.0f, 10.0f);

    // 4. Two 120px inline-blocks beside `left:100px`: max-content 240, available
    //    300-100-16 = 184, min-content 120 -> 184, and they wrap onto two lines.
    {
        auto wrap = find_box_887(root, "wrap");
        assert(wrap);
        assert(std::abs(wrap->dimensions.content.width - 184.0f) < 0.01f);
        assert(wrap->line_boxes.size() == 2u);
    }

    // 5. min/max-width clamps, border-box, and percentage min-width.
    assert(std::abs(content(root, "maxw").width - 60.0f) < 0.01f);
    assert(std::abs(content(root, "minw").width - 150.0f) < 0.01f);
    assert(std::abs(content(root, "bbmin").width - 84.0f) < 0.01f);
    assert(std::abs(content(root, "pctmin").width - 150.0f) < 0.01f);

    // 6. An empty box is 0 wide; an out-of-flow child gives its parent no
    //    intrinsic width (0), while sizing against its parent's padding box.
    assert(std::abs(content(root, "empty").width - 0.0f) < 0.01f);
    in_rel(root, "outer", 8.0f, 8.0f, 0.0f, 0.0f);
    at_xywh(content(root, "inner"), 10.0f, content(root, "outer").y + 2.0f, 55.0f, 10.0f);

    // 7. §10.3.7 auto margins: 0 when an inset or width is auto; absorbing the
    //    leftover (174) when left, right and width all have values.
    assert(std::abs(border_box(root, "mauto0").x - 10.0f) < 0.01f);
    assert(std::abs(border_box(root, "mauto1").x - 184.0f) < 0.01f);
    assert(std::abs(border_box(root, "mauto2").x - 10.0f) < 0.01f);
    assert(std::abs(content(root, "mauto2").width - 80.0f) < 0.01f);

    // 8. The box's own `padding: 5%` is 5% of the 300px containing block (15px
    //    a side), not of its 80px shrink-to-fit content width; `width: 50%` is
    //    150 and never enters shrink-to-fit.
    in_rel(root, "pctp", 18.0f, 18.0f, 80.0f, 10.0f);
    assert(std::abs(border_box(root, "pctp").width - 116.0f) < 0.01f);
    assert(std::abs(content(root, "pctw").width - 150.0f) < 0.01f);

    // 9. Horizontal flex rows: nowrap floors at the sum of its items (100) even
    //    when only 24px remains; wrap takes the 184px available and makes two
    //    10px rows (20px tall).
    in_rel(root, "fnow", 268.0f, 8.0f, 100.0f, 10.0f);
    in_rel(root, "fwrap", 108.0f, 8.0f, 184.0f, 20.0f);

    // 10. Text hugs its own single line whatever face the host has, instead of
    //     spanning the 800px initial containing block (Phase 774's repro).
    {
        auto text_root = build(
            "<div id=\"t\" style=\"position:absolute;height:20px;left:0\">wide content here indeed</div>");
        auto t = find_box_887(text_root, "t");
        assert(t && t->line_boxes.size() == 1u);
        const float line_w = t->line_boxes.front().rect.width;
        assert(line_w > 50.0f && line_w < 400.0f);
        assert(std::abs(t->dimensions.content.width - line_w) < 0.01f);
        std::printf("      [abspos-auto-width] text content %.3fpx == line %.3fpx\n",
                    t->dimensions.content.width, line_w);
    }

    // 11. Re-running the out-of-flow pass over the *same* tree after dirtying
    //     every box measures boxes whose used margins are already populated:
    //     every content rect must come back unchanged (no double-counted
    //     margins on fixed-width inline-blocks or flex items).
    {
        std::vector<std::pair<std::string, Rect>> before;
        for (const char* id : {"st", "lf", "rt", "both", "half", "wide", "wrap", "maxw", "minw",
                               "bbmin", "pctmin", "empty", "outer", "inner", "mauto0", "mauto1",
                               "mauto2", "pctp", "pctw", "fnow", "fwrap"}) {
            before.emplace_back(id, content(root, id));
        }
        std::vector<LayoutBox*> stack{root.get()};
        while (!stack.empty()) {
            LayoutBox* b = stack.back();
            stack.pop_back();
            b->mark_needs_layout();
            for (auto& ch : b->children) stack.push_back(ch.get());
        }
        LayoutBox::resolve_out_of_flow_positions(root, 800.0f, 600.0f);
        for (const auto& [id, r] : before) {
            at_xywh(content(root, id), r.x, r.y, r.width, r.height);
        }
    }
}
