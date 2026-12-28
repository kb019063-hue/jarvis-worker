// Phase 633, finding 633: `inherit` on the text-decoration longhands and the
// shorthand takes the parent's value. Before this the cascade had no parent to
// read, so a span that said `text-decoration-line: inherit` kept the initial
// value and painted nothing, under an underlined parent.
//
// Each `inherit` case is checked against the same value written out directly:
// the rectangles painted must be identical, and not empty. The controls say
// what does not change: `initial`, `unset`, and an absent longhand still take
// the initial value, because the decoration longhands do not inherit by default.
TEST(text_decoration_inherit_takes_the_parents_value) {
    using namespace litebird;

    // Every rectangle one page paints, in order. A 40px serif face.
    auto rects_of = [](const std::string& body) {
        const std::string html = "<div id=d style=\"font-size:40px;font-family:serif\">" + body + "</div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 400.0f, 400.0f);
        assert(root);
        // Named, not iterated from a temporary (AddressSanitizer's
        // stack-use-after-scope in the sanitizer job, as in Phase 217).
        const DisplayList list = DisplayList::build(root);
        std::vector<DrawRectCommand> out;
        for (const auto& cmd : list.commands()) {
            std::visit([&](auto&& a) {
                using T = std::decay_t<decltype(a)>;
                if constexpr (std::is_same_v<T, DrawRectCommand>) out.push_back(a);
            }, cmd);
        }
        return out;
    };
    auto same = [](const std::vector<DrawRectCommand>& a, const std::vector<DrawRectCommand>& b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (std::fabs(a[i].rect.x - b[i].rect.x) > 0.01f || std::fabs(a[i].rect.y - b[i].rect.y) > 0.01f ||
                std::fabs(a[i].rect.width - b[i].rect.width) > 0.01f ||
                std::fabs(a[i].rect.height - b[i].rect.height) > 0.01f)
                return false;
            if (a[i].color.r != b[i].color.r || a[i].color.g != b[i].color.g || a[i].color.b != b[i].color.b ||
                a[i].color.a != b[i].color.a)
                return false;
        }
        return true;
    };

    // --- the longhands, each taken from the parent ------------------------
    {
        // The parent has the line, the span inherits it.
        const auto line = rects_of(
            "<span style=\"text-decoration-line:underline\">MM</span>");
        const auto inherited_line = rects_of(
            "<div style=\"text-decoration:underline\"><span style=\"text-decoration-line:inherit\">MM</span></div>");
        assert(inherited_line.size() == 1);
        assert(same(inherited_line, line));
    }
    {
        // Style, colour and thickness each come from the parent.
        const std::string parent = "text-decoration:underline dotted blue;text-decoration-thickness:4px";
        const auto direct = rects_of("<span style=\"" + parent + "\">MM</span>");
        const auto each = rects_of(
            "<div style=\"" + parent + "\"><span style=\"text-decoration-line:underline;"
            "text-decoration-style:inherit;text-decoration-color:inherit;"
            "text-decoration-thickness:inherit\">MM</span></div>");
        assert(!direct.empty());
        assert(same(each, direct));
        // Every rectangle is blue, and the thickness is the parent's 4px.
        for (const auto& r : each) {
            assert(r.color.b > 200 && r.color.r < 40 && r.color.g < 40);
            assert(std::fabs(r.rect.height - 4.0f) < 0.01f);
        }
    }
    {
        // The shorthand takes all its longhands from the parent at once.
        const std::string parent = "text-decoration:underline double red;text-decoration-thickness:5px";
        const auto direct = rects_of("<span style=\"" + parent + "\">MM</span>");
        const auto shorthand = rects_of(
            "<div style=\"" + parent + "\"><span style=\"text-decoration:inherit\">MM</span></div>");
        assert(direct.size() == 2);   // double: two lines
        assert(same(shorthand, direct));
    }
    {
        // The value is the parent's own, not an ancestor's: the grandparent is
        // underlined, the parent is overlined, and the span takes the overline.
        const auto direct = rects_of(
            "<div style=\"text-decoration:underline\"><div style=\"text-decoration:overline\">"
            "<span style=\"text-decoration:overline\">MM</span></div></div>");
        const auto inherited = rects_of(
            "<div style=\"text-decoration:underline\"><div style=\"text-decoration:overline\">"
            "<span style=\"text-decoration-line:inherit\">MM</span></div></div>");
        // The inner overline is the explicitly inherited value; the outer
        // block's underline is independently propagated through the span.
        assert(direct.size() == 2);
        assert(same(inherited, direct));
    }
    {
        // A parent with no decoration passes none on, however far the chain.
        const auto none = rects_of(
            "<div><span style=\"text-decoration:inherit\">MM</span></div>");
        assert(none.empty());
    }

    // --- controls: propagation is separate from inheritance ---------------
    {
        // The child's computed value is still `none` by default, but the
        // ancestor's block decoration propagates to its in-flow text.
        const auto undeclared = rects_of(
            "<div style=\"text-decoration:underline\"><span>MM</span></div>");
        assert(undeclared.size() == 1);
        // `initial` and `unset` reset the child's value; neither cancels the
        // decoration propagated from the ancestor block.
        const auto initial = rects_of(
            "<div style=\"text-decoration:underline\"><span style=\"text-decoration-line:initial\">MM</span></div>");
        assert(initial.size() == 1);
        const auto unset = rects_of(
            "<div style=\"text-decoration:underline\"><span style=\"text-decoration:unset\">MM</span></div>");
        assert(unset.size() == 1);
    }
}
