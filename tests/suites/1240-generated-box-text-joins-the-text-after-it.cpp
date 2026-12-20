// Phase 1240, finding 1240: a generated box's text was not joined to the
// text after it when a line breaks. `<div class="a">xy</div>` with
// `.a { font: 16px/20px monospace; width: 60px }` and
// `.a::before { content: "ab cd ef gh" }` broke as `ab cd` / `ef gh` / `xy`
// where Chromium 158.0.0 breaks `ab cd` / `ef` / `ghxy`: the generated
// run's last word and the element's text are one word — an inline box's end
// is not a soft wrap opportunity (CSS Text 3 §5.1) — and the engine broke
// between them, at every item boundary that held two words. A real
// `<span>`'s end broke the same way (`<span>ab cd ef gh</span>xy`).
//
// `collect_items` now glues a word that continues the previous one (nothing
// breakable between them: whitespace and atomic inlines delimit), and
// `break_lines` measures a run's start for the break by its whole unbroken
// width — the same measure the float bands already asked — so the run
// wraps as one unit: `ef` goes to its own line and `ghxy` to the next,
// rather than `ef gh` and `xy`. What did not change: a break at a space
// (`content: "ab cd ef gh "` + `xy` breaks to `xy` alone), a word longer
// than its line overflows in one piece, and the float-side glue of
// `collect_items`.
//
// The oracle is Chromium 158.0.0's readings of this exact markup at 800x600
// through `tools/watch/chrome.sh` on 18 December 2026: the two marks are
// its `2 × advance, 40` (the advance measured in-suite, the engine's within
// a hundredth of the browser's), and the heights are its line counts times
// the 20px line. The marker span around the measured word is invisible to
// the question: Chromium joins across it, and the engine joins across it
// now.

TEST(a_generated_boxs_text_joins_the_text_after_it_at_a_line_break) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        // The task's host: `font: 16px/20px monospace` at a chosen width.
        // `mark(width, hostHtml, genDecl)` measures the marker span's place
        // in the host and the host's line count; `height(width, hostHtml,
        // genDecl)` is the host's height alone.
        function make(width, hostHtml, genDecl, which) {
            var s = document.createElement('style');
            s.textContent = '#h{font:16px/20px monospace;width:' + width + 'px}' +
                            '#h::' + (which || 'before') + '{' + genDecl + '}';
            var wrap = document.createElement('div');
            wrap.id = 'h';
            wrap.innerHTML = hostHtml;
            document.head.appendChild(s);
            document.body.appendChild(wrap);
            return { s: s, wrap: wrap };
        }
        function mark(width, hostHtml, genDecl, which) {
            var p = make(width, hostHtml, genDecl, which);
            var m = document.getElementById('m').getBoundingClientRect();
            var w = p.wrap.getBoundingClientRect();
            var out = [(m.left - w.left), (m.top - w.top)].map(function (n) {
                return n.toFixed(2);
            }).join(' ');
            document.body.removeChild(p.wrap);
            document.head.removeChild(p.s);
            return out;
        }
        function height(width, hostHtml, genDecl, which) {
            var p = make(width, hostHtml, genDecl, which);
            var out = p.wrap.getBoundingClientRect().height.toFixed(2);
            document.body.removeChild(p.wrap);
            document.head.removeChild(p.s);
            return out;
        }
        // The letter advance, measured rather than written down.
        var adv = (function () {
            var d = document.createElement('div');
            d.setAttribute('style', 'font:16px/20px monospace;display:inline-block');
            d.textContent = 'x';
            document.body.appendChild(d);
            var r = d.getBoundingClientRect();
            document.body.removeChild(d);
            return r.width;
        })();
    )JS");

    struct Case {
        const char* what;
        const char* expression;  // JS answering the reading to grade
        const char* expected;    // JS answering the browser's reading
    };

    const Case cases[] = {
        // The row's case: the marker's `xy` follows the generated run's
        // `gh` in one word, so it begins where `gh` ends — 2 letters in —
        // on the third line. Chromium 158: `19.27 40`; the engine read
        // `0 40` before this mend.
        {"the text after a generated run joins its last word",
         "mark(60, '<span id=m>xy</span>', 'content:\"ab cd ef gh\"')",
         "[(2 * adv), 40].map(function (n) { return n.toFixed(2); }).join(' ')"},
        // A real inline element's end is the same door: `<span>` + text.
        // Chromium 158: `19.27 40`; the engine read `0 40` too.
        {"the text after an inline element joins its last word",
         "mark(60, '<span>ab cd ef gh</span><span id=m>xy</span>', 'content:\"\"')",
         "[(2 * adv), 40].map(function (n) { return n.toFixed(2); }).join(' ')"},
        // The controls the engine has always answered: a space is a break
        // (`xy` alone on its line), and a plain wrap breaks at its spaces.
        // Chromium 158: `0 40`, and a 40px height.
        {"a space between the run and the text breaks them",
         "mark(60, '<span id=m>xy</span>', 'content:\"ab cd ef gh \"')",
         "['0.00', '40.00'].join(' ')"},
        {"a word that overflows its line overflows in one piece",
         "height(60, '', 'content:\"abcdefghij\"')",
         "'20.00'"},
        // The joined word wraps as a unit: `ab` (2 letters), then `cdefgh`
        // — the run's `cde` and the host's `fgh` are one word, 6 letters —
        // overflowing its line in one piece: 2 lines, 40px. Broken apart
        // it is 3 (`ab` / `cde` / `fgh`), 60px: the height discriminates.
        // Chromium 158: 40.
        {"a generated run's last word wraps away with the text after it",
         "height(40, 'fgh', 'content:\"ab cde\"')",
         "'40.00'"},
        {"an inline element's last word wraps away with the text after it",
         "height(40, '<span>ab cde</span>fgh', 'content:\"\"')",
         "'40.00'"},
        {"a generated run's first word joins the text before it",
         "height(40, 'ab cde', 'content:\"fgh\"', 'after')",
         "'40.00'"},
        // The whole join in one line when the host is wide enough: the
        // marker begins 11 letters in (`ab cd ef gh`). Chromium 158:
        // `105.97 0`.
        {"a join needs no break where the line is wide",
         "mark(200, '<span id=m>xy</span>', 'content:\"ab cd ef gh\"')",
         "[(11 * adv), 0].map(function (n) { return n.toFixed(2); }).join(' ')"},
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
