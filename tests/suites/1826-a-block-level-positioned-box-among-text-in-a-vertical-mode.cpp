// Phase 1826, finding 1826. A block-level absolutely positioned box with no insets,
// standing in a block that holds text, takes its static position from the line
// (CSS 2.1 §10.6.4). In a vertical writing mode the block axis runs across the
// line, so the box's block-start edge is the line's far side in x and its inline
// start is the line's top. `main` kept the horizontal answer: it sat under the
// line (`y` of the line's end) at the line's x. Measured against Chromium 158.0.8127.0
// on 3 December 2026, with `font: 16px/20px serif`, zero margins, by
// `getBoundingClientRect` of a 30 x 20 block after `<span>ab</span>`:
//   - `writing-mode:vertical-rl`, 300 x 300: the box at x 250, y 0 (`main`: 270, 19.78);
//   - `writing-mode:vertical-lr`, 300 x 300: the box at x 20, y 0 (`main`: 0, 19.78);
//   - horizontal, 300 wide: the box at y 20 below the line, the control: it agrees.
TEST(a_block_level_positioned_box_among_text_in_a_vertical_mode) {
    using namespace litebird;

    // The (x, y) of the box with id `target` in the laid-out tree.
    const auto box_at = [](const std::string& html, const std::string& target) {
        auto doc = HtmlParser::parse(html);
        assert(doc);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        auto box = find_box_by_id(root, target);
        assert(box);
        return std::make_pair(static_cast<double>(box->dimensions.content.x),
                              static_cast<double>(box->dimensions.content.y));
    };

    const std::string head = "<!doctype html><html><head><style>body{margin:0;font:16px/20px serif} p{margin:0}</style></head><body>";

    const auto rl = box_at(head +
        "<div style=\"writing-mode:vertical-rl;width:300px;height:300px;position:relative\">"
        "<span>ab</span><div id=b style=\"position:absolute;width:30px;height:20px\"></div></div>"
        "</body></html>", "b");
    if (rl.first < 249.5 || rl.first > 250.5 || rl.second < -0.5 || rl.second > 0.5) {
        std::cerr << "vertical-rl: the block-level box is at (" << rl.first << ", " << rl.second << "), want (250, 0)\n";
        assert(false);
    }

    const auto lr = box_at(head +
        "<div style=\"writing-mode:vertical-lr;width:300px;height:300px;position:relative\">"
        "<span>ab</span><div id=b style=\"position:absolute;width:30px;height:20px\"></div></div>"
        "</body></html>", "b");
    if (lr.first < 19.5 || lr.first > 20.5 || lr.second < -0.5 || lr.second > 0.5) {
        std::cerr << "vertical-lr: the block-level box is at (" << lr.first << ", " << lr.second << "), want (20, 0)\n";
        assert(false);
    }

    const auto hz = box_at(head +
        "<div style=\"width:300px;position:relative\"><span>ab</span>"
        "<div id=b style=\"position:absolute;width:30px;height:20px\"></div></div>"
        "</body></html>", "b");
    if (hz.first < -0.5 || hz.first > 0.5 || hz.second < 19.5 || hz.second > 20.5) {
        std::cerr << "horizontal: the block-level box is at (" << hz.first << ", " << hz.second << "), want (0, 20)\n";
        assert(false);
    }
}
