// Phase 1216, finding 1216: `word-break: break-all` gives every typographic
// character unit a soft wrap opportunity, and `overflow-wrap: anywhere` gives
// the same opportunities as an emergency -- used only where the line has none
// that will do, so a break at a space always comes first. An item was a word
// and the breaker broke only between items, so neither value covered anything,
// and the two were dead ends in the cascade.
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

    // The emergency is an emergency. `overflow-wrap: anywhere` breaks inside a
    // word only when the line has no other opportunity that will do, so the
    // same page with words and spaces wraps at the spaces (and not one
    // character further), and a word that would fit on a line of its own is
    // moved to one whole. Chromium 158 on this block: 60, 40, 60, 40, 40.
    const auto emergency = boxes_of(
        "<!doctype html><style>html,body{margin:0}div{font:16px/20px monospace}</style>"
        "<div id=p1 style=\"width:75px; overflow-wrap:anywhere\">aaaa bbbb cccc</div>"
        "<div id=p2 style=\"width:80px; overflow-wrap:anywhere\">hello <span id=w2>world</span></div>"
        "<div id=p4 style=\"width:80px; overflow-wrap:anywhere\">hi <span id=w4>abcdefghijkl</span></div>"
        "<div id=p7 style=\"width:60px; overflow-wrap:anywhere\">abcdefghijkl</div>"
        "<div id=p8 style=\"width:80px; overflow-wrap:anywhere\">hello world</div>");
    auto emergency_height = [&](const char* id) { return emergency.at(id).second; };
    assert(emergency_height("p1") == 60.0f);   // three words, no break inside one
    assert(emergency_height("p2") == 40.0f);   // `world` moves whole
    assert(emergency_height("p4") == 60.0f);   // the word starts its own line
    assert(emergency_height("p7") == 40.0f);   // six characters and six
    assert(emergency_height("p8") == 40.0f);   // the space is the opportunity
}
