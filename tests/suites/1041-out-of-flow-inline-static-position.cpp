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
    // local float that fits the block's definite height, even though no
    // in-flow fragment creates a LineBox.
    Page empty_inline_on_float = build(R"html(
        <body style="margin:0">
          <div id="empty-parent" style="position:relative;margin:0;width:300px;height:60px"><span style="float:left;width:60px;height:40px"></span><span id="empty-static" style="position:absolute">X</span></div>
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

    // An inline out-of-flow marker must not make the IFC return before its
    // min-height is applied. The same constraint also repairs the existing
    // empty-inline case; the border-box case keeps the padding adjustment.
    Page min_heights = build(R"html(
        <body style="margin:0">
          <div style="height:100px;padding-top:10px">
            <div id="positioned-only" style="position:relative;width:200px;min-height:15px;max-height:10px;font-size:0;line-height:20px">
              <span id="only-box" style="position:absolute;width:10px;height:10px"></span>
            </div>
            <div id="after-positioned-only" style="height:5px"></div>
            <div id="block-min-max" style="width:200px;min-height:15px;max-height:10px"></div>
            <div id="after-block-min-max" style="height:5px"></div>
          </div>
          <div id="empty-inline" style="width:200px;min-height:15px;font-size:0;line-height:20px"><span></span></div>
          <div id="border-box" style="width:200px;min-height:15px;box-sizing:border-box;padding-top:4px;font-size:0;line-height:20px">
            <span style="position:absolute;width:10px;height:10px"></span>
          </div>
        </body>
    )html");
    const auto positioned_only = find_by_id(find_by_id, min_heights.root, "positioned-only");
    const auto only_box = find_by_id(find_by_id, min_heights.root, "only-box");
    const auto after_positioned_only = find_by_id(find_by_id, min_heights.root,
                                                  "after-positioned-only");
    const auto block_min_max = find_by_id(find_by_id, min_heights.root, "block-min-max");
    const auto after_block_min_max = find_by_id(find_by_id, min_heights.root,
                                                "after-block-min-max");
    const auto empty_inline = find_by_id(find_by_id, min_heights.root, "empty-inline");
    const auto border_box = find_by_id(find_by_id, min_heights.root, "border-box");
    assert(positioned_only && only_box && after_positioned_only && block_min_max &&
           after_block_min_max && empty_inline && border_box);
    assert(positioned_only->line_boxes.empty());
    assert(near(positioned_only->dimensions.content.height, 15.0f));
    assert(near(after_positioned_only->dimensions.border_box().y, 25.0f));
    assert(near(after_positioned_only->dimensions.border_box().y,
                positioned_only->dimensions.border_box().bottom()));
    assert(near(block_min_max->dimensions.content.height, 15.0f));
    assert(near(after_block_min_max->dimensions.border_box().y,
                block_min_max->dimensions.border_box().bottom()));
    assert(near(empty_inline->dimensions.content.height, 15.0f));
    assert(near(border_box->dimensions.border_box().height, 15.0f));

    // A declared float on an absolute inline-level box computes to none. It
    // leaves a zero-width marker after the preceding block: neither the box
    // nor its float may move to the container top or take width from the line.
    Page floated_target = build(R"html(
        <body style="margin:0">
          <div id="container" style="position:relative;width:200px;font-size:0;line-height:20px">
            <span style="display:inline-block;width:40px;height:10px"></span>
            <div style="height:7px"></div>
            <div id="target" style="position:absolute;display:inline-block;width:10px;height:10px;float:left"></div>
            <span id="word-after" style="display:inline-block;width:40px;height:10px"></span>
            <span id="word-next" style="display:inline-block;width:40px;height:10px"></span>
          </div>
        </body>
    )html");
    const auto container = find_by_id(find_by_id, floated_target.root, "container");
    const auto target = find_by_id(find_by_id, floated_target.root, "target");
    const auto word_after = find_by_id(find_by_id, floated_target.root, "word-after");
    const auto word_next = find_by_id(find_by_id, floated_target.root, "word-next");
    assert(container && target && word_after && word_next);
    assert(target->style->is_out_of_flow());
    assert(target->style->out_of_flow_was_inline_level);
    assert(target->style->display == Display::Block);
    assert(target->style->float_type == FloatType::None);
    assert(!target->style->is_floated());
    const Rect container_content = container->dimensions.content;
    assert(near(target->dimensions.border_box().x, container_content.x));
    assert(near(target->dimensions.border_box().y, container_content.y + 27.0f));
    assert(near(word_after->dimensions.border_box().x, container_content.x));
    assert(near(word_next->dimensions.border_box().x, container_content.x + 40.0f));
    assert(near(word_next->dimensions.border_box().y, word_after->dimensions.border_box().y));

    // CSSOM's scrollHeight is the scrollable content extent, not the final
    // height after max-height clips the box. A script that opens a panel to its
    // scrollHeight must get the full line-box height, including with a fixed
    // height, multiple lines, padding, or block descendants. Width uses the
    // same overflow area, while a clipped descendant does not leak overflow
    // through its own clip to an outer element.
    TestPage scroll_metrics(TestPage::WithUrl{});
    JsInterpreter& scroll_js = scroll_metrics.js;
    scroll_js.load_page(R"html(
        <!doctype html>
        <html><head><style>
          html, body { margin: 0; padding: 0 }
          body { font: 16px/20px monospace }
        </style></head><body>
          <div id="panel" style="width:200px;max-height:0;overflow:hidden;font:16px/20px monospace">some text</div>
          <div id="fixed" style="width:200px;height:10px;overflow:hidden;font:16px/20px monospace">some text</div>
          <div id="two-lines" style="width:200px;height:0;overflow:hidden;font:16px/20px monospace">some<br>more</div>
          <div id="padded" style="width:200px;max-height:0;padding:4px;border:2px solid;overflow:hidden;font:16px/20px monospace">some text</div>
          <div id="blocks" style="width:200px;max-height:0;overflow:hidden"><div style="height:20px"></div><div style="height:20px"></div></div>
          <div id="wide" style="width:10px;height:20px;overflow:hidden"><div style="width:30px;height:10px"></div></div>
          <div id="visible-padding-overflow" style="width:100px;height:50px;padding:10px;overflow:visible"><div style="width:200px;height:150px"></div></div>
          <div id="scroll-padding-overflow" style="width:100px;height:50px;padding:10px;overflow:auto"><div style="width:200px;height:150px"></div></div>
          <div id="box-scale" style="position:absolute;left:0;top:300px;width:200px;height:200px;overflow:auto"><div style="width:20px;height:20px;transform:scale(2)"></div></div>
          <div id="doc-vis" style="position:absolute;left:240px;top:300px;width:200px;height:200px;overflow:visible"><div style="width:20px;height:20px;transform:scale(2)"></div></div>
          <div id="origin-zero-percent" style="position:absolute;left:500px;top:300px;width:200px;height:200px;overflow:auto"><div style="margin:180px 0 0 180px;width:20px;height:20px;transform:scale(2);transform-origin:0% 0%"></div></div>
          <div id="outer" style="width:200px;height:10px;overflow:visible"><div id="clip" style="height:10px;overflow:hidden"><div style="height:50px"></div></div></div>
          <div id="left-off" style="width:80px;height:40px;overflow:hidden"><div style="position:relative;left:-50px;width:10px;height:10px"></div></div>
          <div id="top-off" style="width:80px;height:40px;overflow:hidden"><div style="position:relative;top:-50px;width:10px;height:10px"></div></div>
          <div id="both-off" style="width:80px;height:40px;overflow:hidden"><div style="position:relative;left:-50px;top:-50px;width:10px;height:10px"></div></div>
          <div id="off-top-and-right" style="width:80px;height:40px;overflow:hidden"><div style="position:relative;left:100px;top:-50px;width:10px;height:10px"></div></div>
          <div id="right-on" style="width:80px;height:40px;overflow:hidden"><div style="position:relative;left:100px;width:10px;height:10px"></div></div>
          <div id="bottom-on" style="width:80px;height:40px;overflow:hidden"><div style="position:relative;top:60px;width:10px;height:10px"></div></div>
          <div id="rtl-left-on" style="direction:rtl;width:100px;height:50px;overflow:hidden"><div style="position:relative;left:-70px;width:60px;height:10px"></div></div>
          <div id="rtl-right-off" style="direction:rtl;width:100px;height:50px;overflow:hidden"><div style="position:relative;left:70px;width:60px;height:10px"></div></div>
          <div id="negative-transform-visible" style="width:80px;height:40px;overflow:visible"><div style="display:block;width:120px;height:10px;transform:translate(-50px,-50px)"></div></div>
          <div id="negative-transform-hidden" style="width:80px;height:40px;overflow:hidden"><div style="display:block;width:120px;height:10px;transform:translate(-50px,-50px)"></div></div>
          <div id="negative-transform-rtl-visible" style="direction:rtl;width:80px;height:40px;overflow:visible"><div style="display:block;width:120px;height:10px;transform:translate(-50px,-50px)"></div></div>
          <div id="empty-breaks-visible" style="width:100px;height:50px;font:16px/20px monospace"><br><br><br><br><br></div>
          <div id="empty-breaks-hidden" style="width:100px;height:50px;overflow:hidden;font:16px/20px monospace"><br><br><br><br><br></div>
          <div id="leading-breaks-visible" style="width:100px;height:50px;font:16px/20px monospace"><br><br><br><br>x</div>
          <div id="trailing-breaks-visible" style="width:100px;height:50px;font:16px/20px monospace">x<br><br><br><br></div>
        </body></html>
    )html");
    scroll_js.notify_document_loaded();
    auto scroll_number = [&](const char* expression) {
        return scroll_js.eval(expression).to_number();
    };
    assert(near(static_cast<float>(scroll_number(
                    "document.getElementById('panel').getBoundingClientRect().height")), 0.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('panel').clientHeight")), 0.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('panel').scrollHeight")), 20.0f));
    assert(near(static_cast<float>(scroll_number(
                    "(function(){var p=document.getElementById('panel');p.style.maxHeight=p.scrollHeight+'px';return p.getBoundingClientRect().height;})()")), 20.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('fixed').scrollHeight")), 20.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('two-lines').scrollHeight")), 40.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('padded').clientHeight")), 8.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('padded').offsetHeight")), 12.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('padded').scrollHeight")), 28.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('blocks').scrollHeight")), 40.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('wide').scrollWidth")), 30.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('visible-padding-overflow').scrollWidth")), 210.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('visible-padding-overflow').scrollHeight")), 160.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('scroll-padding-overflow').scrollWidth")), 220.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('scroll-padding-overflow').scrollHeight")), 170.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('box-scale').scrollWidth")), 200.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('box-scale').scrollHeight")), 200.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('doc-vis').scrollHeight")), 200.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('origin-zero-percent').scrollWidth")), 220.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('origin-zero-percent').scrollHeight")), 220.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('outer').scrollHeight")), 10.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('clip').scrollHeight")), 50.0f));

    // Overflow on the unreachable side must not enlarge the scroll area. The
    // start edge is left in LTR and right in RTL; an ordinary box wholly above
    // the vertical origin cannot create horizontal overflow either. Positive
    // overflow remains measurable, including transformed descendants.
    assert(near(static_cast<float>(scroll_number("document.getElementById('left-off').scrollWidth")), 80.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('top-off').scrollHeight")), 40.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('both-off').scrollWidth")), 80.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('both-off').scrollHeight")), 40.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('off-top-and-right').scrollWidth")), 80.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('off-top-and-right').scrollHeight")), 40.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('right-on').scrollWidth")), 110.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('bottom-on').scrollHeight")), 70.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('rtl-left-on').scrollWidth")), 130.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('rtl-right-off').scrollWidth")), 100.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('negative-transform-visible').scrollWidth")), 80.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('negative-transform-hidden').scrollWidth")), 120.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('negative-transform-rtl-visible').scrollWidth")), 170.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('empty-breaks-visible').scrollHeight")), 50.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('empty-breaks-hidden').scrollHeight")), 100.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('leading-breaks-visible').scrollHeight")), 100.0f));
    assert(near(static_cast<float>(scroll_number("document.getElementById('trailing-breaks-visible').scrollHeight")), 50.0f));

    // Virel's p1041_xform readings: the scaled child is in document space
    // below a 300px spacer, but its default 50% transform-origin stays attached
    // to its own border box. The middle flow block preserves the following
    // visible box's page position; its own painting is unrelated to overflow.
    TestPage xform_page(TestPage::WithUrl{});
    JsInterpreter& xform_js = xform_page.load(R"html(
        <!doctype html>
        <html><head><style>html, body { margin: 0; padding: 0; }</style></head><body>
          <div style="height:300px"></div>
          <div id="box_scale" style="width:200px;height:200px;overflow:auto">
            <div style="margin:20px;width:20px;height:20px;transform:scale(2)"></div>
          </div>
          <div style="height:200px"></div>
          <div id="doc_vis" style="width:200px;height:200px;overflow:visible">
            <div style="margin:40px;width:20px;height:20px;transform:scale(1.5)"></div>
          </div>
        </body></html>
    )html");
    auto xform_scroll_height = [&](const char* expression) {
        return xform_js.eval(expression).to_number();
    };
    assert(near(static_cast<float>(xform_scroll_height(
                    "document.getElementById('box_scale').scrollHeight")), 200.0f));
    assert(near(static_cast<float>(xform_scroll_height(
                    "document.getElementById('doc_vis').scrollHeight")), 200.0f));
    assert(near(static_cast<float>(xform_scroll_height(
                    "document.documentElement.scrollHeight")), 940.0f));
}
