// Phase 1191, finding 1191: the rectangle of a padded inline box broken
// over two lines began left of its line and came out too wide. Since Phase
// 991 the sync pass in `src/layout/LayoutTree.cpp` grew EVERY fragment of an
// inline box by the box's full left and right border+padding: a `span` with
// `padding: 3px` around a box, a `<br>` and a box measured `-3 69` where
// Chromium 158 and the tree before 991 (`3cdd910`) say `0 63` -- one
// padding's width left of its line (3) and both pairs of paddings too wide
// (6). The percentage/negative-margin case (`padding-left: 10%;
// margin-left: -20px`) measured `-20 80` where the browser says `0 60`.
//
// What the standard's arithmetic says (CSS 2.1 §8.3.1 and §9.2.1.1: the
// padding, border and margin at an inline box's start belong to its FIRST
// line fragment and the ones at its end to its LAST -- the box's second
// part begins at its line, wearing the right edge alone): the left edge is
// added once, to the first fragment; the right edge once, to the last; and
// `getBoundingClientRect` (CSSOM View §6) is the union of those border
// boxes. The first case's fragments are [30..63] and [0..33], a union 63
// wide starting at the line; the second's are [10..60] and [0..30], a union
// 60. An UNBROKEN box is the control and wears both edges itself (`30 66`).
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured through `tools/watch/chrome.sh` at 800x600
// on 7 December 2026; every reading below is its `getBoundingClientRect`
// answer for this exact markup, and `main` (`e310ba6`) answered `-3 69` and
// `-20 80` for the two broken cases and keeps its answers for the others.
//
// What did not change: a painted box's path (its `collect_items` spacers
// already put the left edge before the first fragment and the right edge
// after the last -- the background and left-border rows keep their
// answers), and the vertical edges: an inline's top and bottom padding and
// border paint on every fragment it breaks over (CSS 2.1 §8.3.1), so each
// fragment still grows by them and the union's height is unchanged.

TEST(a_padded_inline_box_broken_over_two_lines_its_rectangle_starts_at_its_line) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        // The task file's page: a 200px wrapper of 30x10 inline-blocks with
        // the `span` between two of them, the span holding a box, a `<br>`
        // and a box. `broken(decl)` is the span's rectangle measured from
        // the wrapper: how far left of its line it begins, and its width.
        function ib() {
            var i = document.createElement('i');
            i.setAttribute('style', 'display:inline-block;width:30px;height:10px');
            return i;
        }
        function measure(decl, withBreak) {
            var w = document.createElement('div');
            w.setAttribute('style', 'position:absolute;left:100px;top:100px;' +
                                    'width:200px;font:16px/20px monospace');
            document.body.appendChild(w);
            w.appendChild(ib());
            var s = document.createElement('span');
            s.setAttribute('style', decl);
            w.appendChild(s);
            s.appendChild(ib());
            if (withBreak) s.appendChild(document.createElement('br'));
            s.appendChild(ib());
            w.appendChild(ib());
            var b = s.getBoundingClientRect(), w0 = w.getBoundingClientRect();
            document.body.removeChild(w);
            return [(b.left - w0.left), b.width]
                .map(function (n) { return n.toFixed(2); }).join(' ');
        }
        function broken(decl) { return measure(decl, true); }
        function unbroken(decl) { return measure(decl, false); }
    )JS");

    struct Case {
        const char* what;
        const char* expression;  // JS answering "left width" to grade
        const char* expected;    // JS answering the browser's rectangle
    };

    const Case cases[] = {
        // The row's two measurements, the acceptance itself: the box's
        // second part begins at its line (0), and the union is 63 and 60
        // wide. Chromium 158 answers `0 63` and `0 60`; before this mend the
        // engine answered `-3 69` and `-20 80`.
        {"a broken span with padding: 3px",
         "broken('padding:3px')",
         "['0.00', '63.00'].join(' ')"},
        {"a broken span with a percentage padding-left and a negative margin-left",
         "broken('padding-left:10%;margin-left:-20px')",
         "['0.00', '60.00'].join(' ')"},
        // Asymmetric edges: 5px of left padding on the first fragment, 7px
        // of right padding on the last, the line in between bare. Chromium
        // 158: `0 65`.
        {"a broken span with different left and right padding",
         "broken('padding-left:5px;padding-right:7px')",
         "['0.00', '65.00'].join(' ')"},
        // The control, unbroken: one fragment wears both edges and begins
        // after the box before it (30), 3 + 60 + 3 wide. Chromium 158: `30
        // 66`; the engine has always answered this.
        {"an unbroken span with padding: 3px",
         "unbroken('padding:3px')",
         "['30.00', '66.00'].join(' ')"},
        // Painted boxes go through `collect_items`' spacers, which already
        // attribute the edges to the first and last fragments; their
        // answers hold unchanged (Chromium 158: `0 63` and `0 65`).
        {"a broken span painting a background",
         "broken('padding:3px;background:#f00')",
         "['0.00', '63.00'].join(' ')"},
        {"a broken span painting a left border",
         "broken('padding:3px;border-left:2px solid #00f')",
         "['0.00', '65.00'].join(' ')"},
    };

    for (const Case& c : cases) {
        const std::string got = js.eval(c.expression).to_string();
        const std::string expected = js.eval(c.expected).to_string();
        if (got != expected) {
            std::fprintf(stderr, "%s: got %s, expected %s\n", c.what, got.c_str(), expected.c_str());
        }
        assert(got == expected);
    }
}
