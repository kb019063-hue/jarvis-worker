// Phase 1216, finding 1216: `word-break: break-all` and
// `overflow-wrap: anywhere` give every typographic character unit a soft wrap
// opportunity, so a word longer than its line breaks between its characters
// instead of overflowing the box. An item was a word and the breaker broke
// only between items, so neither value covered anything, and the two were
// dead ends in the cascade.
//
// The ten numbers below are Chromium 158's answers for this page, read through
// `tools/watch/chrome.sh` line for line (the engine's line height for a 16px
// monospace face is 19px, a line, as the browser's is, so a height says how
// many lines were made).
//
// Left open deliberately, and measured in the phase: `overflow-wrap:
// break-word` does not break here, because the computed style keeps neither
// `normal` nor `break-word` (both are `overflow_wrap_anywhere == false`), and
// a normal line break at a hyphen or between CJK ideographs is a different
// gap of the breaker's, found on the same page.
TEST(break_all_and_anywhere_break_a_word_inside_itself) {
    using namespace litebird;

    auto boxes_of = [](const std::string& html) {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        std::map<std::string, std::pair<float, float>> found;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& b) {
                if (!b) return;
                if (b->node && b->node->is_element()) {
                    const std::string id = b->node->as_element()->get_attribute("id");
                    if (!id.empty()) {
                        found[id] = {b->dimensions.content.width, b->dimensions.content.height};
                    }
                }
                for (const auto& ch : b->children) walk(ch);
            };
        walk(root);
        return found;
    };

    const auto boxes = boxes_of(
        "<!doctype html><style>html,body{margin:0;font:16px monospace}div{width:50px}</style>"
        "<div id=breakall style=\"word-break:break-all\">abcdefghij</div>"
        "<div id=anywhere style=\"overflow-wrap:anywhere\">abcdefghij</div>"
        "<div id=normal>abcdefghij</div>"
        "<div id=spaces style=\"word-break:break-all\">ab cd ef gh</div>"
        "<div id=narrow style=\"width:120px;word-break:break-all\">abcdefghij</div>"
        "<div id=glue style=\"width:20px;word-break:break-all\">a&nbsp;b&nbsp;c</div>"
        "<div id=glueany style=\"width:20px;overflow-wrap:anywhere\">a&nbsp;b&nbsp;c</div>"
        "<div id=accent style=\"word-break:break-all\">&eacute;&eacute;&eacute;&eacute;&eacute;"
        "&eacute;&eacute;&eacute;&eacute;&eacute;</div>"
        "<div id=nowrap style=\"white-space:nowrap;word-break:break-all\">abcdefghij</div>"
        "<div id=words style=\"word-break:break-all\">abcdefghij klm</div>");

    auto height_of = [&](const char* id) { return boxes.at(id).second; };
    auto width_of = [&](const char* id) { return boxes.at(id).first; };

    // A ten-character word in a 50px block is two lines under either value, and
    // one line under `normal`: the word overflows its box, as it always did,
    // because nothing gave it a break opportunity.
    assert(height_of("breakall") == 38.0f);
    assert(height_of("anywhere") == 38.0f);
    assert(height_of("normal") == 19.0f);
    assert(width_of("breakall") == 50.0f);
    assert(width_of("normal") == 50.0f);
    // The opportunities a line already had are still the better ones: four
    // groups of two characters and three spaces fill two lines, and the space
    // after `ef` is where the second ends.
    assert(height_of("spaces") == 38.0f);
    // A break inside a word is only taken when the word does not fit the line:
    // the same word at 120px is one line.
    assert(height_of("narrow") == 19.0f);
    assert(width_of("narrow") == 120.0f);
    // A no-break character glues its neighbours to itself, so `break-all` finds
    // no opportunity at all in `a&nbsp;b&nbsp;c` at 20px, and one line is what
    // the browser paints; `anywhere` allows a break at every character unit,
    // and the same text is three lines.
    assert(height_of("glue") == 19.0f);
    assert(height_of("glueany") == 57.0f);
    // A code point is the unit, not a byte: ten two-byte `é` are two lines and
    // never a broken UTF-8 sequence.
    assert(height_of("accent") == 38.0f);
    // `nowrap` has no soft wrap opportunity at all, and the value creates none.
    assert(height_of("nowrap") == 19.0f);
    // Two words and a space in 50px: five characters, five more, then `klm` on
    // a third line -- the opportunity after the space decides the second end.
    assert(height_of("words") == 57.0f);
}
