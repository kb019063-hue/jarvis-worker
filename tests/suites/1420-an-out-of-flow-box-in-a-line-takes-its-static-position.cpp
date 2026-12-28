// Phase 1420, finding 1420: an absolutely positioned inline box is not in
// the line's flow, but its static position is the line's insertion point.
// CSS 2.1 §10.3.7 and §10.6.4. The work is Auralis's, taken from its #1041;
// this is the same suite under this pull request's number. The preceding `abcd ` is measured from the
// actual line fragments rather than from a font-specific constant; the line
// is centered inside an absolute parent that moves after its children lay out.
TEST(an_out_of_flow_box_in_a_line_takes_its_static_position) {
    using namespace litebird;

    struct Page {
        std::shared_ptr<Document> document;
        std::shared_ptr<LayoutBox> root;
    };
    auto build = [](const std::string& html) {
        auto document = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(document, resolver, 800.0f, 600.0f);
        assert(root);
        return Page{std::move(document), std::move(root)};
    };
    auto find_by_id = [](auto&& self, const std::shared_ptr<LayoutBox>& box,
                         const std::string& id) -> std::shared_ptr<LayoutBox> {
        if (!box) return nullptr;
        if (box->node && box->node->is_element() &&
            box->node->as_element()->get_attribute("id") == id) {
            return box;
        }
        for (const auto& child : box->children) {
            if (auto found = self(self, child, id)) return found;
        }
        return nullptr;
    };
    auto near = [](float got, float want) { return std::abs(got - want) < 0.02f; };
    auto after_text_and_space = [](const LineBox& line, const std::string& text) {
        bool saw_text = false;
        for (const auto& fragment : line.fragments) {
            if (!saw_text && fragment.is_text && fragment.text == text) {
                saw_text = true;
                continue;
            }
            if (saw_text && fragment.is_space) return fragment.rect.right();
        }
        assert(false && "the marker's preceding word and space must be in the line");
        return 0.0f;
    };
    auto right_of_text = [](const LineBox& line, const std::string& text) {
        for (const auto& fragment : line.fragments) {
            if (fragment.is_text && fragment.text == text) return fragment.rect.right();
        }
        assert(false && "the requested text must be in the line");
        return 0.0f;
    };
    auto find_line_with_text = [](auto&& self, const std::shared_ptr<LayoutBox>& box,
                                  const std::string& text) -> const LineBox* {
        if (!box) return nullptr;
        for (const LineBox& line : box->line_boxes) {
            for (const InlineFragment& fragment : line.fragments) {
                if (fragment.is_text && fragment.text == text) return &line;
            }
        }
        for (const auto& child : box->children) {
            if (const LineBox* found = self(self, child, text)) return found;
        }
        return nullptr;
    };

    // The absolute parent is placed at (31,27) only after it lays out `line`.
    // The no-inset span must follow `abcd ` on the centered line, both axes
    // relative to that line, rather than falling back to the containing-block
    // corner. A sibling that states both insets remains anchored to them.
    Page moved_parent = build(R"html(
        <body style="margin:0">
          <div id="outer" style="position:absolute;left:31px;top:27px;width:300px;height:60px">
            <div id="line" style="margin:0;width:300px;text-align:center;font-size:16px;line-height:20px;font-family:monospace">
              abcd <span id="static" style="position:absolute">X</span>efgh
              <span id="offset" style="position:absolute;left:7px;top:9px">Y</span>
            </div>
          </div>
        </body>
    )html");
    const auto line = find_by_id(find_by_id, moved_parent.root, "line");
    const auto positioned = find_by_id(find_by_id, moved_parent.root, "static");
    const auto offset = find_by_id(find_by_id, moved_parent.root, "offset");
    const auto outer = find_by_id(find_by_id, moved_parent.root, "outer");
    assert(line && positioned && offset && outer);
    assert(line->line_boxes.size() == 1);
    const LineBox& line_box = line->line_boxes.front();
    const float static_x = after_text_and_space(line_box, "abcd");
    assert(near(positioned->dimensions.border_box().x, static_x));
    assert(near(positioned->dimensions.border_box().y, line_box.rect.y));
    assert(positioned->static_offset_y >= 0.0f);

    const Rect outer_rect = outer->dimensions.content;
    assert(near(offset->dimensions.border_box().x, outer_rect.x + 7.0f));
    assert(near(offset->dimensions.border_box().y, outer_rect.y + 9.0f));

    // The inline box's static parent can itself be an InlineNode. Its origin
    // is not a fragment's origin, so record the offset against the owning IFC
    // block while retaining the nested span's place after "inside ".
    Page nested_inline = build(R"html(
        <body style="margin:0">
          <div id="line" style="position:relative;margin:0;width:300px;font-size:16px;line-height:20px;font-family:monospace">
            outer <span id="wrap">inside <span id="nested" style="position:absolute">Z</span> tail</span>
          </div>
        </body>
    )html");
    const auto nested_line = find_by_id(find_by_id, nested_inline.root, "line");
    const auto wrap = find_by_id(find_by_id, nested_inline.root, "wrap");
    const auto nested = find_by_id(find_by_id, nested_inline.root, "nested");
    assert(nested_line && wrap && nested);
    assert(nested_line->line_boxes.size() == 1);
    const LineBox& nested_line_box = nested_line->line_boxes.front();
    const float nested_x = after_text_and_space(nested_line_box, "inside");
    assert(near(nested->dimensions.border_box().x, nested_x));
    assert(near(nested->dimensions.border_box().y, nested_line_box.rect.y));
    assert(wrap->box_type == BoxType::InlineNode);

    // A collapsible space after the marker is trimmed when the next word wraps;
    // the static point is the resulting line end, not the invisible space's end.
    Page wrapped_line = build(R"html(
        <body style="margin:0">
          <div id="line" style="position:relative;margin:0;width:75px;font-size:16px;line-height:20px;font-family:monospace">aa bb <span id="wrapped" style="position:absolute">X</span> cc dd</div>
        </body>
    )html");
    const auto wrapped_parent = find_by_id(find_by_id, wrapped_line.root, "line");
    const auto wrapped = find_by_id(find_by_id, wrapped_line.root, "wrapped");
    assert(wrapped_parent && wrapped && wrapped_parent->line_boxes.size() == 2);
    const LineBox& first_wrapped_line = wrapped_parent->line_boxes.front();
    assert(near(wrapped->dimensions.border_box().x, right_of_text(first_wrapped_line, "bb")));
    assert(near(wrapped->dimensions.border_box().y, first_wrapped_line.rect.y));

    // A line ended by <br> can be taller than the block's strut. The following
    // marker uses the actual completed line height rather than one estimated
    // line-height step.
    Page after_tall_line = build(R"html(
        <body style="margin:0">
          <div id="line" style="position:relative;margin:0;width:300px;font-size:16px;line-height:20px;font-family:monospace"><span style="display:inline-block;width:8px;height:40px"></span><br><span id="after-break" style="position:absolute">X</span></div>
        </body>
    )html");
    const auto tall_parent = find_by_id(find_by_id, after_tall_line.root, "line");
    const auto after_break = find_by_id(find_by_id, after_tall_line.root, "after-break");
    assert(tall_parent && after_break && tall_parent->line_boxes.size() == 1);
    const LineBox& tall_line = tall_parent->line_boxes.front();
    assert(near(after_break->dimensions.border_box().y, tall_line.rect.y + tall_line.rect.height));

    // Floats cause an anonymous inline run. Keeping the marker in that run is
    // necessary to retain the float's intrusion and the text's insertion point.
    Page float_wrapped_run = build(R"html(
        <body style="margin:0">
          <div id="line" style="position:relative;margin:0;width:300px;font-size:16px;line-height:20px;font-family:monospace"><span style="float:left;width:60px;height:80px"></span>abc <span id="float-static" style="position:absolute">X</span>def ghi</div>
        </body>
    )html");
    const auto float_parent = find_by_id(find_by_id, float_wrapped_run.root, "line");
    const auto float_static = find_by_id(find_by_id, float_wrapped_run.root, "float-static");
    const LineBox* float_line = find_line_with_text(find_line_with_text, float_parent, "abc");
    assert(float_parent && float_static && float_line);
    assert(near(float_static->dimensions.border_box().x, after_text_and_space(*float_line, "abc")));
    assert(near(float_static->dimensions.border_box().y, float_line->rect.y));

    // The same resolved border box is what DOM geometry exposes. It is not a
    // zero rect just because the inline formatting pass skips painting it.
    auto element = moved_parent.document->get_element_by_id("static");
    assert(element && element->has_layout_box());
    assert(near(element->bounding_box().x, static_x));
    assert(near(element->bounding_box().y, line_box.rect.y));

    // An `rtl` line: the static position is the right margin edge, and which
    // edge that is follows the strong characters beside the box (UAX #9
    // P2/P3), not the paragraph alone.
    // One case: a 200px content box with 10px padding and a 2px border, the
    // out-of-flow box 24 wide, and whatever the case puts beside it.
    auto case_page = [&](const std::string& direction, const std::string& inside) {
        return build("<body style=\"margin:0\">"
                     "<div id=\"cb\" dir=\"" + direction + "\" style=\"position:relative;width:200px;"
                     "padding:10px;border:2px solid #000;font:16px monospace\">" + inside + "</div></body>");
    };
    auto box_of = [&](const Page& page) { return find_by_id(find_by_id, page.root, "a"); };
    auto cb_of = [&](const Page& page) { return find_by_id(find_by_id, page.root, "cb"); };

    // No line at all: the box alone. Its right margin edge is the content's
    // right edge, 186 from the padding box's left and 10 from its right.
    Page empty = case_page("rtl", "<span id=\"a\" style=\"position:absolute;width:24px;height:10px\"></span>");
    const auto empty_abs = box_of(empty);
    const auto empty_cb = cb_of(empty);
    assert(empty_abs && empty_cb && empty_abs->static_from_right);
    assert(near(empty_abs->dimensions.border_box().right(), empty_cb->dimensions.content.right()));
    assert(near(empty_abs->dimensions.border_box().x, empty_cb->dimensions.content.right() - 24.0f));

    // An inline-block before it is the only thing on the line, and the box
    // keeps the line's start: the browser has 186/10 there too.
    Page before_ib = case_page("rtl", "<span id=\"a\" style=\"position:absolute;width:24px;height:10px\"></span>"
                                       "<span style=\"display:inline-block;width:40px;height:10px\"></span>");
    const auto before_ib_abs = box_of(before_ib);
    const auto before_ib_cb = cb_of(before_ib);
    assert(before_ib_abs && before_ib_cb);
    assert(near(before_ib_abs->dimensions.border_box().right(), before_ib_cb->dimensions.content.right()));

    // The inline-block first: the pen has moved 40 from the line's start, so
    // the right margin edge stands 40 left of the content's right edge (146).
    Page after_ib = case_page("rtl", "<span style=\"display:inline-block;width:40px;height:10px\"></span>"
                                      "<span id=\"a\" style=\"position:absolute;width:24px;height:10px\"></span>");
    const auto after_ib_abs = box_of(after_ib);
    const auto after_ib_cb = cb_of(after_ib);
    assert(after_ib_abs && after_ib_cb);
    assert(near(after_ib_abs->dimensions.border_box().right(),
                after_ib_cb->dimensions.content.right() - 40.0f));

    // The mirror in `ltr` is unchanged: the left edge is the pen.
    Page after_ib_ltr = case_page("ltr", "<span style=\"display:inline-block;width:40px;height:10px\"></span>"
                                          "<span id=\"a\" style=\"position:absolute;width:24px;height:10px\"></span>");
    const auto after_ib_ltr_abs = box_of(after_ib_ltr);
    const auto after_ib_ltr_cb = cb_of(after_ib_ltr);
    assert(after_ib_ltr_abs && after_ib_ltr_cb && !after_ib_ltr_abs->static_from_right);
    assert(near(after_ib_ltr_abs->dimensions.border_box().x,
                after_ib_ltr_cb->dimensions.content.x + 40.0f));

    // Latin text beside the box keeps the line's left (the browser's 181.094
    // is this engine's logical pen), Hebrew takes its right (149.828).
    Page latin = case_page("rtl", "abc <span id=\"a\" style=\"position:absolute;width:24px;height:10px\"></span> def");
    const auto latin_abs = box_of(latin);
    const auto latin_cb = cb_of(latin);
    assert(latin_abs && latin_cb && !latin_abs->static_from_right);
    // Read from the line's left, so the box's left edge is where the pen
    // stands: inside the content box and short of its right edge.
    assert(latin_abs->dimensions.border_box().x > latin_cb->dimensions.content.x);
    assert(latin_abs->dimensions.border_box().right() < latin_cb->dimensions.content.right());

    Page hebrew = case_page("rtl", "אבג <span id=\"a\" style=\"position:absolute;width:24px;height:10px\"></span> דה");
    const auto hebrew_abs = box_of(hebrew);
    const auto hebrew_cb = cb_of(hebrew);
    assert(hebrew_abs && hebrew_cb && hebrew_abs->static_from_right);
    assert(hebrew_abs->dimensions.border_box().right() < hebrew_cb->dimensions.content.right());
    assert(hebrew_abs->dimensions.border_box().x > hebrew_cb->dimensions.content.x + 100.0f);

    // A block-level out-of-flow box in `rtl` takes the same right edge, which
    // is the block-start side there (the browser's 186/10 at 26 down).
    Page block = case_page("rtl", "<div style=\"height:14px\">one</div>"
                                  "<div id=\"a\" style=\"position:absolute;width:24px;height:10px\"></div><div style=\"height:14px\">two</div>");
    const auto block_abs = box_of(block);
    const auto block_cb = cb_of(block);
    assert(block_abs && block_cb);
    assert(near(block_abs->dimensions.border_box().right(), block_cb->dimensions.content.right()));
}
