// Phase 900, finding 900: `text-indent` moves the first line of a block, and
// only the first. The property was read by `getComputedStyle` and by nothing
// that laid a line out (docs/tasks/873-text-indent-moves-no-line.md): every
// first line of every block started at x 0 no matter what the page declared.
// CSS Text 3 §2.1 — a length indents, a percentage is of the containing
// block's width, a `calc()` of the two adds up, a value below zero hangs the
// line out, and the property is inherited.
TEST(the_first_line_of_a_block_starts_at_its_text_indent) {
    using namespace litebird;

    const std::string page = R"html(
        <!doctype html><html><head><style>
          body { margin: 0; width: 400px; font: 16px/20px sans-serif; }
          .block { display: block; }
        </style></head><body>
          <div id=length class=block style="text-indent:44px">aaa bbb ccc ddd eee fff ggg hhh iii jjj kkk lll mmm nnn ooo ppp qqq rrr sss ttt</div>
          <div id=percent class=block style="text-indent:10%">hello</div>
          <div id=calcshare class=block style="text-indent:calc(10% + 4px)">hello</div>
          <div id=calclength class=block style="text-indent:calc(40px + 4px)">hello</div>
          <div id=negative class=block style="text-indent:-20px">hello</div>
          <div id=negativepercent class=block style="text-indent:-5%">hello</div>
          <div id=parent class=block style="text-indent:30px">
            <div id=child class=block>hello</div>
          </div>
          <div id=mixed class=block style="text-indent:25px">first run<p class=block>block child</p>tail run</div>
        </body></html>
    )html";

    auto doc = HtmlParser::parse(page);
    StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 400.0f);
    auto root = LayoutTree::build(doc, resolver, 400.0f, 400.0f);
    assert(root);

    std::function<std::shared_ptr<LayoutBox>(const std::shared_ptr<LayoutBox>&, const std::string&)>
        find_by_id = [&](const std::shared_ptr<LayoutBox>& b,
                         const std::string& id) -> std::shared_ptr<LayoutBox> {
        if (!b) return nullptr;
        if (b->node && b->node->is_element() &&
            b->node->as_element()->get_attribute("id") == id) {
            return b;
        }
        for (const auto& ch : b->children) {
            if (auto found = find_by_id(ch, id)) return found;
        }
        return nullptr;
    };

    // The first fragment of a line, as an offset from the box's content edge:
    // the indent the cascade and layout put there (text-align is `start`, so
    // the line sits at the edge plus this).
    auto line_offset = [](const LayoutBox& box, std::size_t line) {
        assert(line < box.line_boxes.size());
        const LineBox& lb = box.line_boxes[line];
        assert(!lb.fragments.empty());
        return lb.fragments.front().rect.x - box.dimensions.content.x;
    };
    auto near = [](float got, float want) { return std::abs(got - want) < 0.01f; };

    // A length indents the first line and no other (the control: the second
    // line of the wrapping block starts at the edge again).
    const auto length = find_by_id(root, "length");
    assert(length);
    assert(length->line_boxes.size() >= 2u);
    assert(near(line_offset(*length, 0), 44.0f));
    assert(near(line_offset(*length, 1), 0.0f));

    // A percentage is of the containing block's width: body's content is the
    // viewport, 400px, so 10% is 40.
    const auto percent = find_by_id(root, "percent");
    assert(percent);
    assert(percent->line_boxes.size() == 1u);
    assert(near(line_offset(*percent, 0), 40.0f));

    // `calc(10% + 4px)` is both at once (CSS Values 4 §10.1): 40 + 4.
    const auto calcshare = find_by_id(root, "calcshare");
    assert(calcshare);
    assert(near(line_offset(*calcshare, 0), 44.0f));

    // A `calc()` of lengths alone is a length: 40 + 4, answered before the
    // cascade defers anything.
    const auto calclength = find_by_id(root, "calclength");
    assert(calclength);
    assert(near(line_offset(*calclength, 0), 44.0f));

    // A value below zero hangs the line out of the content edge — a length
    // and a share alike; the share keeps its own flag precisely so `-5%` is
    // not read as "no percentage" (the `-1` sentinel of the box lengths).
    const auto negative = find_by_id(root, "negative");
    assert(negative);
    assert(near(line_offset(*negative, 0), -20.0f));
    const auto negativepercent = find_by_id(root, "negativepercent");
    assert(negativepercent);
    assert(near(line_offset(*negativepercent, 0), -20.0f));

    // Inherited: the child block carries its parent's indent to its own first
    // line, without declaring it.
    const auto child = find_by_id(root, "child");
    assert(child);
    assert(child->line_boxes.size() == 1u);
    assert(near(line_offset(*child, 0), 30.0f));

    // The first line of a block whose inline runs were wrapped in anonymous
    // blocks (mixed content) is still the first line: the anonymous block
    // inherits the indent the way every child does.
    const auto mixed = find_by_id(root, "mixed");
    assert(mixed);
    const std::shared_ptr<LayoutBox>* first_run = nullptr;
    for (const auto& ch : mixed->children) {
        if (!ch->line_boxes.empty()) {
            first_run = &ch;
            break;
        }
    }
    assert(first_run && !(*first_run)->line_boxes.empty());
    assert(near(line_offset(**first_run, 0), 25.0f));
}
