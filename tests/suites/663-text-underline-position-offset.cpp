// Phase 663, finding 663: `text-underline-position` and `text-underline-offset`
// are read, inherited and painted. Before this both were unparsed: the underline
// always sat half a descent below the baseline, whatever the author wrote.
//
// Geometry is checked by comparing painted underlines with each other, so the
// test does not depend on the face's exact metrics; the one absolute fact it
// checks is the descent, through the same FontRenderer call the painter makes.
TEST(text_underline_position_and_offset_are_read_inherited_and_painted) {
    using namespace litebird;

    // The top edge of the one underline a 40px serif box paints, or NaN if none.
    auto underline_y = [](const std::string& body) {
        const std::string html = "<div id=d style=\"font-size:40px;font-family:serif\">" + body + "</div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 400.0f, 400.0f);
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
        if (rects.size() != 1) return std::nan("");
        return static_cast<double>(rects[0].rect.y);
    };
    auto span = [](const std::string& style) {
        return "<span style=\"text-decoration:underline;" + style + "\">MM</span>";
    };

    const double plain = underline_y(span(""));
    assert(!std::isnan(plain));

    // --- the zero position: `under` is the bottom of the descent -----------
    const float descent = [] {
        const auto [ascent, d] = FontRenderer::instance().em_ascent_descent(40.0f, 400, "serif", false);
        (void)ascent;
        return d;
    }();
    assert(descent > 0.0f);
    {
        // `auto` and `from-font` are half a descent below the baseline, as before.
        assert(std::fabs(underline_y(span("text-underline-position:auto")) - plain) < 0.01);
        assert(std::fabs(underline_y(span("text-underline-position:from-font")) - plain) < 0.01);
        // `under` is the full descent below the baseline, so it is half a
        // descent lower than `auto`.
        const double under = underline_y(span("text-underline-position:under"));
        assert(std::fabs((under - plain) - 0.5 * descent) < 0.01);
        // Keywords in either order, and `left`/`right` alone (horizontal text).
        assert(std::fabs(underline_y(span("text-underline-position:under left")) - under) < 0.01);
        assert(std::fabs(underline_y(span("text-underline-position:right under")) - under) < 0.01);
        assert(std::fabs(underline_y(span("text-underline-position:left")) - plain) < 0.01);
        // Refused: two of one pair, an unknown word, or a repeated keyword.
        assert(std::fabs(underline_y(span("text-underline-position:under over")) - plain) < 0.01);
        assert(std::fabs(underline_y(span("text-underline-position:from-font under")) - plain) < 0.01);
        assert(std::fabs(underline_y(span("text-underline-position:left right")) - plain) < 0.01);
        assert(std::fabs(underline_y(span("text-underline-position:under under")) - plain) < 0.01);
    }

    // --- the offset moves the underline, down for positive ----------------
    {
        // A 40px face: 10px, 0.25em and 25% are all the same offset.
        const double px10 = underline_y(span("text-underline-offset:10px"));
        assert(std::fabs((px10 - plain) - 10.0) < 0.01);
        assert(std::fabs(underline_y(span("text-underline-offset:0.25em")) - px10) < 0.01);
        assert(std::fabs(underline_y(span("text-underline-offset:25%")) - px10) < 0.01);
        // Negative moves it up, into the text.
        assert(std::fabs((underline_y(span("text-underline-offset:-4px")) - plain) + 4.0) < 0.01);
        // Unitless zero is a length and changes nothing; a bare number is refused.
        assert(std::fabs(underline_y(span("text-underline-offset:0")) - plain) < 0.01);
        assert(std::fabs(underline_y(span("text-underline-offset:10")) - plain) < 0.01);
        // `auto` and `initial` are the UA's, which is zero here.
        assert(std::fabs(underline_y(span("text-underline-offset:auto")) - plain) < 0.01);
        assert(std::fabs(underline_y(span("text-underline-offset:initial")) - plain) < 0.01);
        // The offset is added to the position: `under` plus 10px.
        const double under = underline_y(span("text-underline-position:under"));
        assert(std::fabs(underline_y(span("text-underline-position:under;text-underline-offset:10px")) -
                         (under + 10.0)) < 0.01);
    }

    // --- the shorthand does not reset them, and they are inherited -------
    {
        const double under = underline_y(span("text-underline-position:under"));
        // `text-decoration` in the same rule leaves the position alone.
        assert(std::fabs(underline_y("<span style=\"text-underline-position:under;text-decoration:underline\">MM</span>") -
                         under) < 0.01);
        // A span with its own underline inherits the position from its parent.
        const std::string parent =
            "<div style=\"text-underline-position:under;text-underline-offset:3px\">"
            "<span style=\"text-decoration:underline\">MM</span></div>";
        const double inherited = underline_y(parent);
        assert(std::fabs(inherited - (under + 3.0)) < 0.01);
        // Explicit `inherit` takes the same value, and `unset` does too (inherited).
        const std::string explicit_inherit =
            "<div style=\"text-underline-position:under;text-underline-offset:3px\">"
            "<span style=\"text-decoration:underline;text-underline-position:inherit;"
            "text-underline-offset:inherit\">MM</span></div>";
        assert(std::fabs(underline_y(explicit_inherit) - inherited) < 0.01);
        const std::string unset =
            "<div style=\"text-underline-position:under;text-underline-offset:3px\">"
            "<span style=\"text-decoration:underline;text-underline-position:unset;"
            "text-underline-offset:unset\">MM</span></div>";
        assert(std::fabs(underline_y(unset) - inherited) < 0.01);
    }

    // --- an offset does not move the other lines ------------------------
    {
        const std::string over = "<span style=\"text-decoration:overline;text-underline-offset:10px\">MM</span>";
        const std::string over_plain = "<span style=\"text-decoration:overline\">MM</span>";
        assert(std::fabs(underline_y(over) - underline_y(over_plain)) < 0.01);
    }
}
