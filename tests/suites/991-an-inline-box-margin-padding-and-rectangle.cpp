// Phase 991, finding 991: an inline box takes a negative margin, a percentage
// margin and padding are shares of the containing block, and the rectangle a
// script reads is the border box -- padding and border included -- and not the
// glyphs' rectangle.
//
// The task file measures eight rows in a 400px block with `font: 16px/20px
// monospace`. Every case here is the same block and the same font, so the
// expectations are the standard's arithmetic written out by hand: 5% of 400px
// is 20, and a `padding-left: 20px` stands outside the glyphs of the border box
// that CSSOM View §6 makes `getBoundingClientRect` return.
//
// The controls are the two rows the task file already passed (a positive
// margin, and the painted padding), so that a fix which merely made every
// number positive, or which counted a painted padding spacer twice, fails one
// of them.
TEST(an_inline_box_takes_a_negative_and_a_percentage_margin_and_its_rectangle_is_a_border_box) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        // A fresh 400px line per case, so no case can be measured inside a
        // neighbour's box: ids are unique in a document only by convention,
        // and `getElementById` returns the first of two with one name. Each
        // function here holds the element it makes and returns plain numbers.
        function line() {
            var div = document.createElement('div');
            div.setAttribute('style', 'width:400px;font:16px/20px monospace');
            document.body.appendChild(div);
            return div;
        }
        function spanOf(div, declaration, text) {
            var s = document.createElement('span');
            s.setAttribute('style', declaration);
            s.textContent = text === undefined ? 'x' : text;
            div.appendChild(s);
            return s;
        }
        function boxOf(el) { return el.getBoundingClientRect(); }
        function leftIn(div, el) { return boxOf(el).left - boxOf(div).left; }
        function widthOf(el) { return boxOf(el).width; }

        // The letter's own advance, measured rather than written down.
        var letter = (function () {
            var l = line();
            return widthOf(spanOf(l, ''));
        })();

        // `before` letters of the same face, then the span: what a margin or a
        // padding does to where the span starts.
        function leftAfter(declaration, before) {
            var l = line();
            if (before) spanOf(l, '', new Array(before + 1).join('a'));
            var s = spanOf(l, declaration);
            return leftIn(l, s);
        }
        // The border box of the span, wherever it stands on its line.
        function borderWidthOf(declaration) {
            var l = line();
            return widthOf(spanOf(l, declaration));
        }
    )JS");

    struct Case {
        const char* what;
        const char* expression;   // JS answering the number to grade
        const char* expected;     // JS answering the standard's number
    };
    // `leftAfter('', 0)` is 0 and `letter` is the advance, so every expectation
    // is arithmetic on those two, not a number typed from the task file.
    const Case cases[] = {
        // A positive margin was already right; it is the control.
        {"a positive margin, first on its line", "leftAfter('margin-left:20px', 0)", "20"},
        // A negative margin is a margin: it pulls the pen back.
        {"a negative margin, first on its line", "leftAfter('margin-left:-20px', 0)", "-20"},
        // A share of the containing block's width: 5% of 400px is 20.
        {"a percentage margin, first on its line", "leftAfter('margin-left:5%', 0)", "20"},
        // The same two after two letters, where the pen has moved on.
        {"a negative margin after two letters", "leftAfter('margin-left:-8px', 2)", "2 * letter - 8"},
        {"a percentage margin after two letters", "leftAfter('margin-left:5%', 2)", "2 * letter + 20"},
        // A padded inline box: the border box a script reads includes the
        // padding, in place and after two letters.
        {"a padded box's width is the letter and its padding",
         "borderWidthOf('padding-left:20px')", "letter + 20"},
        {"a padded box starts at the line's edge",
         "leftAfter('padding-left:20px', 0)", "0"},
        {"a padded box after two letters starts where they end",
         "leftAfter('padding-left:20px', 2)", "2 * letter"},
        // A share of the containing block in a padding too.
        {"a percentage padding is a share of the containing block",
         "borderWidthOf('padding-left:5%')", "letter + 20"},
        // Both edges stand outside the glyphs.
        {"a padded and bordered box is the letter, its padding and border",
         "borderWidthOf('padding-left:10px;border-left:5px solid #000')", "letter + 15"},
        // A painted padding pushes a spacer into the line, and that spacer is
        // the padding: it must not be counted a second time in the rectangle.
        {"a painted padded box is the letter and its padding, once",
         "borderWidthOf('padding-left:20px;background:#ff0000')", "letter + 20"},
        {"a painted padded box starts at the line's edge",
         "leftAfter('padding-left:20px;background:#ff0000', 0)", "0"},
        // The painted control, unchanged from before this phase: a background
        // and no padding is the letter alone.
        {"a painted box with no padding is the letter",
         "borderWidthOf('background:#ff0000')", "letter"},
    };

    std::string failures;
    for (const Case& c : cases) {
        const double got = js.eval(c.expression).to_number();
        const double want = js.eval(c.expected).to_number();
        if (got < want - 0.02 || got > want + 0.02) {
            failures += std::string(c.what) + ": " + std::to_string(got) +
                        " != " + std::to_string(want) + "\n";
        }
    }
    if (!failures.empty()) {
        std::cerr << "Phase 991 failures:\n" << failures;
    }
    assert(failures.empty());
}
