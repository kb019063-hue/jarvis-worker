// Phase 1438, finding 1438: layout's sheet left out the standard inline
// defaults that getComputedStyle already answered. Check the used styles and
// their actual paint together: the four semantic lines, mark's yellow band,
// the blue link, no presentation on a non-link anchor, and no code backdrop.
TEST(inline_elements_use_the_standard_user_agent_styles) {
    using namespace litebird;

    auto doc = HtmlParser::parse(R"HTML(<!doctype html>
<body style="margin:0;color:red;font-size:32px;font-family:monospace">
  <div><u id="u">U</u></div>
  <div><ins id="ins">I</ins></div>
  <div><s id="s">S</s></div>
  <div><del id="del">D</del></div>
  <div><mark id="mark">M</mark></div>
  <div><a id="link" href="#">A</a></div>
  <div><a id="plain">B</a></div>
  <div><code id="code">C</code></div>
</body>)HTML");
    StyleResolver resolver;
    auto root = LayoutTree::build(doc, resolver, 240.0f, 400.0f);
    assert(root);

    std::unordered_map<std::string, const ComputedStyle*> styles;
    std::function<void(const std::shared_ptr<LayoutBox>&)> collect_styles =
        [&](const std::shared_ptr<LayoutBox>& box) {
            if (!box) return;
            if (box->node && box->node->is_element()) {
                const auto id = box->node->as_element()->get_attribute("id");
                if (!id.empty()) styles[id] = box->style.get();
            }
            for (const auto& child : box->children) collect_styles(child);
        };
    collect_styles(root);
    auto style_for = [&](const char* id) -> const ComputedStyle& {
        const auto found = styles.find(id);
        assert(found != styles.end() && found->second);
        return *found->second;
    };

    assert(style_for("u").has_underline());
    assert(style_for("ins").has_underline());
    assert(style_for("s").has_line_through());
    assert(style_for("del").has_line_through());

    const Color yellow(255, 255, 0);
    const Color link_blue(0, 0, 238);
    assert(style_for("mark").background_color == yellow);
    assert(style_for("mark").color == Color::black());
    assert(style_for("link").color == link_blue);
    assert(style_for("link").has_underline());
    assert(style_for("plain").color == Color::red());
    assert(!style_for("plain").has_text_decoration());
    assert(style_for("code").background_color.is_transparent());

    // A solid decoration is a DrawRectCommand. Separate rows keep each
    // semantic element's painted line independent of its neighbours.
    const DisplayList list = DisplayList::build(root);
    int red_lines = 0;
    int blue_link_lines = 0;
    int yellow_mark_bands = 0;
    std::vector<DrawTextCommand> text;
    for (const auto& command : list.commands()) {
        std::visit([&](auto&& item) {
            using T = std::decay_t<decltype(item)>;
            if constexpr (std::is_same_v<T, DrawRectCommand>) {
                if (item.color == Color::red()) ++red_lines;
                if (item.color == link_blue) ++blue_link_lines;
                if (item.color == yellow) ++yellow_mark_bands;
            } else if constexpr (std::is_same_v<T, DrawTextCommand>) {
                text.push_back(item);
            }
        }, command);
    }
    assert(red_lines == 4);
    assert(blue_link_lines == 1);
    assert(yellow_mark_bands == 1);

    auto text_color = [&](const char* value) -> const Color* {
        for (const auto& run : text) {
            if (run.text == value) return &run.color;
        }
        return nullptr;
    };
    assert(text_color("M") && *text_color("M") == Color::black());
    assert(text_color("A") && *text_color("A") == link_blue);
    assert(text_color("B") && *text_color("B") == Color::red());
    assert(text_color("C") && *text_color("C") == Color::red());
}
