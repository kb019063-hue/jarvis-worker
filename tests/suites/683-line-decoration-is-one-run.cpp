// Phase 683, finding 683: a line's text decoration is one run across the
// fragments that carry it, spaces between them included. Before this every
// fragment was decorated alone, so `<span>AB</span> <span>CD</span>` painted two
// underlines with a gap at the space, and a dashed or wavy pattern restarted in
// each fragment. A run is cut where the decoration changes, where a fragment
// carries none, and where an atomic inline or an invisible fragment sits.
//
// The checks compare painted rectangles with each other, so they do not depend
// on the face's metrics.
TEST(line_decoration_is_one_run_across_fragments_and_spaces) {
    using namespace litebird;

    // Every decoration rectangle of one 40px serif line, in paint order.
    auto rects_of = [](const std::string& body) {
        const std::string html = "<div id=d style=\"font-size:40px;font-family:serif\">" + body + "</div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 800.0f, 400.0f);
        assert(root);
        // Named, not iterated from a temporary (AddressSanitizer's
        // stack-use-after-scope in the sanitizer job, as in Phase 217).
        const DisplayList list = DisplayList::build(root);
        std::vector<DrawRectCommand> rects;
        for (const auto& cmd : list.commands()) {
            std::visit([&](auto&& a) {
                using T = std::decay_t<decltype(a)>;
                if constexpr (std::is_same_v<T, DrawRectCommand>) rects.push_back(a);
            }, cmd);
        }
        return rects;
    };
    auto span = [](const std::string& style, const std::string& text) {
        return "<span style=\"text-decoration:" + style + "\">" + text + "</span>";
    };

    // --- contiguous fragments of one decoration are one rectangle --------
    {
        const auto one = rects_of(span("underline", "AB CD"));
        const auto two = rects_of(span("underline", "AB ") + span("underline", "CD"));
        assert(one.size() == 1);
        // The space is inside the first span, so it is under the line: one
        // rectangle, the same extent as the single span, not two with a gap.
        assert(two.size() == 1);
        assert(std::fabs(two[0].rect.x - one[0].rect.x) < 0.01f);
        assert(std::fabs(two[0].rect.width - one[0].rect.width) < 0.01f);
        assert(std::fabs(two[0].rect.y - one[0].rect.y) < 0.01f);
    }

    // --- a dashed pattern continues across the fragments ------------------
    {
        const auto one = rects_of(span("underline dashed", "MMNN"));
        const auto two = rects_of(span("underline dashed", "MM") + span("underline dashed", "NN"));
        // Restarting the dashes in each fragment would make more, shorter
        // rectangles; one run makes the same dashes as the single span.
        assert(one.size() > 2);
        assert(two.size() == one.size());
        for (size_t i = 0; i < one.size(); ++i) {
            assert(std::fabs(two[i].rect.x - one[i].rect.x) < 0.01f);
            assert(std::fabs(two[i].rect.width - one[i].rect.width) < 0.01f);
        }
    }

    // --- the decoration changes: the run is cut ----------------------------
    {
        // Another line decoration: two lines, one underline and one overline.
        const auto lines = rects_of(span("underline", "AB") + span("overline", "CD"));
        assert(lines.size() == 2);
        assert(lines[0].rect.y > lines[1].rect.y);   // underline below, overline above
        // Another colour: the run is cut at the change of colour.
        const auto colours = rects_of(span("underline", "AB") + "<span style=\"text-decoration:underline;color:red\">CD</span>");
        assert(colours.size() == 2);
        // Two decorations that differ only in colour, set on the decoration itself.
        const auto colour_only = rects_of(
            "<span style=\"text-decoration:underline;text-decoration-color:green\">AB</span>" +
            span("underline", "CD"));
        assert(colour_only.size() == 2);
    }

    // --- a fragment with no decoration, or an atomic inline, ends the run ----
    {
        assert(rects_of(span("underline", "AB") + "<span>XX</span>" + span("underline", "CD")).size() == 2);
        assert(rects_of(span("underline", "AB") +
                        "<span style=\"display:inline-block;width:20px;height:10px\"></span>" +
                        span("underline", "CD")).size() == 2);
        // An invisible fragment is not decorated, so it cuts the run too.
        assert(rects_of(span("underline", "AB") + "<span style=\"visibility:hidden;text-decoration:underline\">XX</span>" +
                        span("underline", "CD")).size() == 2);
    }

    // --- trailing spacing is not part of the line's decoration -------------
    {
        const auto plain = rects_of("<div style=\"text-decoration:underline\">AB</div>");
        const auto trailing = rects_of("<div style=\"text-decoration:underline\">AB </div>");
        assert(plain.size() == 1 && trailing.size() == 1);
        assert(std::fabs(trailing[0].rect.width - plain[0].rect.width) < 0.01f);
    }
}
