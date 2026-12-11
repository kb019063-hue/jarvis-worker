// Phase 1041, finding 1041: an absolutely positioned inline box is not in
// the line's flow, but its static position is the line's insertion point.
// CSS 2.1 §10.3.7 and §10.6.4. The preceding `abcd ` is measured from the
// actual line fragments rather than from a font-specific constant; the line
// is centered inside an absolute parent that moves after its children lay out.
TEST(an_out_of_flow_inline_box_takes_its_static_position_in_the_line) {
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

    // An inline out-of-flow box can be the only inline child of its block.
    // That still needs an IFC: its hypothetical empty line starts after a
    // local float, even though no in-flow fragment creates a LineBox.
    Page empty_inline_on_float = build(R"html(
        <body style="margin:0">
          <div id="empty-parent" style="position:relative;margin:0;width:300px;height:60px"><span style="float:left;width:60px;height:80px"></span><span id="empty-static" style="position:absolute">X</span></div>
        </body>
    )html");
    const auto empty_parent = find_by_id(find_by_id, empty_inline_on_float.root, "empty-parent");
    const auto empty_static = find_by_id(find_by_id, empty_inline_on_float.root, "empty-static");
    assert(empty_parent && empty_static && empty_parent->line_boxes.empty());
    assert(near(empty_static->static_offset_x, 60.0f));
    assert(near(empty_static->static_offset_y, 0.0f));
    assert(near(empty_static->dimensions.border_box().x,
                empty_parent->dimensions.content.x + 60.0f));

    // The same resolved border box is what DOM geometry exposes. It is not a
    // zero rect just because the inline formatting pass skips painting it.
    auto element = moved_parent.document->get_element_by_id("static");
    assert(element && element->has_layout_box());
    assert(near(element->bounding_box().x, static_x));
    assert(near(element->bounding_box().y, line_box.rect.y));

    // A block-level out-of-flow box does not use the aligned inline pen for
    // its x coordinate. At the start of a line its static point is the
    // containing block's block-start; after preceding inline content, its
    // hypothetical block position is below that line, without breaking the
    // actual line around it.
    Page block_level_controls = build(R"html(
        <body style="margin:0">
          <div id="centered-block-parent" style="position:relative;margin:0;width:200px;height:60px;text-align:center;font-size:0;line-height:20px">
            <div id="centered-block" style="position:absolute;display:block;width:10px;height:10px"></div>
            <span style="display:inline-block;width:40px;height:10px"></span>
          </div>
          <div id="indented-block-parent" style="position:relative;margin:0;width:200px;height:60px;text-align:center;text-indent:15px;font-size:0;line-height:20px">
            <div id="indented-block" style="position:absolute;display:block;width:10px;height:10px"></div>
            <span style="display:inline-block;width:40px;height:10px"></span>
          </div>
          <div id="word-block-parent" style="position:relative;margin:0;width:200px;height:60px;text-align:right;font-size:0;line-height:20px">
            <span style="display:inline-block;width:40px;height:10px"></span>
            <div id="word-block" style="position:absolute;display:block;width:10px;height:10px"></div>
            <span style="display:inline-block;width:40px;height:10px"></span>
          </div>
          <div id="float-block-parent" style="position:relative;margin:0;width:200px;height:60px;font-size:0;line-height:20px">
            <span style="float:left;width:50px;height:30px"></span>
            <div id="float-block" style="position:absolute;display:block;width:10px;height:10px"></div>
            <span style="display:inline-block;width:40px;height:10px"></span>
          </div>
          <div id="float-word-block-parent" style="position:relative;margin:0;width:200px;height:60px;font-size:0;line-height:20px">
            <span style="float:left;width:50px;height:30px"></span>
            <span style="display:inline-block;width:40px;height:10px"></span>
            <div id="float-word-block" style="position:absolute;display:block;width:10px;height:10px"></div>
            <span style="display:inline-block;width:40px;height:10px"></span>
          </div>
          <div id="inline-flex-parent" style="position:relative;margin:0;width:200px;height:60px;text-align:center;font-size:0;line-height:20px">
            <span id="inline-flex-static" style="position:absolute;display:inline-flex;width:10px;height:10px"></span>
            <span style="display:inline-block;width:40px;height:10px"></span>
          </div>
          <div id="explicit-block-parent" style="position:relative;margin:0;width:200px;height:60px;text-align:center;font-size:0;line-height:20px">
            <div id="explicit-block" style="position:absolute;display:block;left:7px;top:9px;width:10px;height:10px"></div>
            <span style="display:inline-block;width:40px;height:10px"></span>
          </div>
        </body>
    )html");
    auto check_block_static_position = [&](const std::string& box_id,
                                           const std::string& parent_id,
                                           float y_offset) {
        const auto parent = find_by_id(find_by_id, block_level_controls.root, parent_id);
        const auto box = find_by_id(find_by_id, block_level_controls.root, box_id);
        assert(parent && box);
        const Rect parent_content = parent->dimensions.content;
        const Rect box_rect = box->dimensions.border_box();
        assert(near(box_rect.x, parent_content.x));
        assert(near(box_rect.y, parent_content.y + y_offset));
    };
    check_block_static_position("centered-block", "centered-block-parent", 0.0f);
    check_block_static_position("indented-block", "indented-block-parent", 0.0f);
    check_block_static_position("word-block", "word-block-parent", 20.0f);
    check_block_static_position("float-block", "float-block-parent", 0.0f);
    // The block-level marker is kept beside the anonymous inline run, not in
    // it. Both adjacent inline-blocks still share one line; its preceding
    // in-flow fragment puts the hypothetical block just below that line, with
    // x at the parent's block-start rather than the float or line pen.
    check_block_static_position("float-word-block", "float-word-block-parent", 20.0f);

    // `inline-flex` shares Display::Flex with its block-level form, but its
    // original inline outside level must still use the line's aligned origin.
    const auto inline_flex_parent = find_by_id(find_by_id, block_level_controls.root,
                                               "inline-flex-parent");
    const auto inline_flex_static = find_by_id(find_by_id, block_level_controls.root,
                                               "inline-flex-static");
    assert(inline_flex_parent && inline_flex_static && inline_flex_parent->line_boxes.size() == 1);
    assert(near(inline_flex_static->dimensions.border_box().x,
                inline_flex_parent->line_boxes.front().rect.x));

    const auto explicit_parent = find_by_id(find_by_id, block_level_controls.root,
                                            "explicit-block-parent");
    const auto explicit_block = find_by_id(find_by_id, block_level_controls.root,
                                           "explicit-block");
    assert(explicit_parent && explicit_block);
    assert(near(explicit_block->dimensions.border_box().x,
                explicit_parent->dimensions.content.x + 7.0f));
    assert(near(explicit_block->dimensions.border_box().y,
                explicit_parent->dimensions.content.y + 9.0f));
}
