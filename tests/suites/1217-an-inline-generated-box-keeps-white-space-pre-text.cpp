// Phase 1217, finding 1217: an inline generated box collapsed the text that
// its `white-space` keeps. `generated_box`'s inline branch in
// `src/layout/LayoutTree.cpp` sent every `::before`/`::after` run through
// `collapse_whitespace` whatever the box's `white-space` said, so
// `content: "a\A b"; white-space: pre` laid out as one line (12px in a
// 10px/12px monospace block) where Chromium 158.0.8127.0 breaks it in two
// (24px); `pre-wrap` and `pre-line` collapsed the same. A text node of an
// element is not treated so, and since Phase 990 neither is a block-level
// generated box: it lays its text out by the three cases a text node goes
// by. This run now goes by the same three (CSS Text 3 §4.1): `pre` and
// `pre-wrap` keep spaces and newlines, `pre-line` keeps the newlines and
// collapses the spaces, anything else collapses both.
//
// The oracle is Chromium 158.0.8127.0's readings of this exact markup at
// 800x600, measured through `tools/watch/chrome.sh` on 17 December 2026:
// the six heights below are its integers, and the width cases are its
// letter counts against the engine's own measured advance (the engine
// rounds the monospace advance a hundredth under Chromium's — 24.08 where
// the browser says 24.09 — as it does for every other width of this font;
// `main` answers the same).
//
// What did not change: a text node's own path, the block-level generated
// box's path (Phase 990's rows), the collapsed cases (`normal`, `nowrap`),
// and the way a kept newline becomes a line break.

TEST(an_inline_generated_box_keeps_the_text_its_white_space_keeps) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        // The task's host: a 300px block of `font: 10px/12px monospace`
        // holding a div whose `::before` carries `content` and `white-space`
        // from the declaration each case passes. The height cases keep the
        // task's trailing text `one`; the width cases are empty hosts of
        // `display: inline-block`, as wide as their generated run alone.
        function measure(pseudo, decl, cls) {
            var s = document.createElement('style');
            s.textContent = '#gen::' + pseudo + '{' + decl + '}' +
                            (cls ? '.ib{display:inline-block}' : '');
            var wrap = document.createElement('div');
            wrap.setAttribute('style', 'width:300px;font:10px/12px monospace');
            var d = document.createElement('div');
            d.id = 'gen';
            if (cls) d.className = cls;
            if (!cls) d.textContent = 'one';
            document.head.appendChild(s);
            document.body.appendChild(wrap);
            wrap.appendChild(d);
            var r = d.getBoundingClientRect();
            document.body.removeChild(wrap);
            document.head.removeChild(s);
            return r;
        }
        function h(decl) {
            return measure('before', decl).height.toFixed(2);
        }
        function hAfter(decl) {
            return measure('after', decl).height.toFixed(2);
        }
        function w(decl) {
            return measure('before', decl, 'ib').width.toFixed(2);
        }
        // The same, with `white-space` on the HOST and the generated box
        // inheriting it (CSS Pseudo-Elements 4 §2).
        function measureInherit(hostDecl, pseudo, decl, cls) {
            var s = document.createElement('style');
            s.textContent = '#gen{' + hostDecl + '}' +
                            '#gen::' + pseudo + '{' + decl + '}' +
                            (cls ? '.ib{display:inline-block}' : '');
            var wrap = document.createElement('div');
            wrap.setAttribute('style', 'width:300px;font:10px/12px monospace');
            var d = document.createElement('div');
            d.id = 'gen';
            if (cls) d.className = cls;
            if (!cls) d.textContent = 'one';
            document.head.appendChild(s);
            document.body.appendChild(wrap);
            wrap.appendChild(d);
            var r = d.getBoundingClientRect();
            document.body.removeChild(wrap);
            document.head.removeChild(s);
            return r;
        }
        function hi(hostDecl, decl) {
            return measureInherit(hostDecl, 'before', decl).height.toFixed(2);
        }
        function wi(hostDecl, decl) {
            return measureInherit(hostDecl, 'before', decl, 'ib').width.toFixed(2);
        }
        // The letter advance, measured rather than written down: one letter
        // in the same font, a shrink-to-fit box of its own.
        var adv = (function () {
            var wrap = document.createElement('div');
            wrap.setAttribute('style', 'width:300px;font:10px/12px monospace');
            var d = document.createElement('div');
            d.setAttribute('style', 'display:inline-block');
            d.textContent = 'x';
            document.body.appendChild(wrap);
            wrap.appendChild(d);
            var r = d.getBoundingClientRect();
            document.body.removeChild(wrap);
            return r.width;
        })();
    )JS");

    struct Case {
        const char* what;
        const char* expression;  // JS answering the number to grade
        const char* expected;    // JS answering the browser's number
    };

    const Case cases[] = {
        // The row's three: the content's newline is kept and breaks a line.
        // Chromium 158: 24, 24, 24; `main` collapsed all three to 12.
        {"a generated box with white-space: pre keeps its newline",
         "h('content:\"a\\\\A b\";white-space:pre')",
         "'24.00'"},
        {"a generated box with white-space: pre-wrap keeps its newline",
         "h('content:\"a\\\\A b\";white-space:pre-wrap')",
         "'24.00'"},
        {"a generated box with white-space: pre-line keeps its newline",
         "h('content:\"a\\\\A b\";white-space:pre-line')",
         "'24.00'"},
        // Three newlines' worth of content is three lines, and `pre-line`
        // collapses the doubled spaces while it keeps the newlines.
        // Chromium 158: 36, 24.
        {"a generated box with white-space: pre keeps every newline",
         "h('content:\"a\\\\A b\\\\A c\";white-space:pre')",
         "'36.00'"},
        {"a generated box with white-space: pre-line collapses its spaces",
         "h('content:\"a  \\\\A  b\";white-space:pre-line')",
         "'24.00'"},
        // `::after` is the same box. Chromium 158: 24.
        {"a generated box after the element keeps its newline too",
         "hAfter('content:\"a\\\\A b\";white-space:pre')",
         "'24.00'"},
        // The controls, which the engine has always answered: `normal`
        // collapses the newline away, and a `pre` content with no newline
        // in it is one line however many spaces it keeps. Chromium 158:
        // 12, 12.
        {"a generated box with white-space: normal collapses its newline",
         "h('content:\"a\\\\A b\";white-space:normal')",
         "'12.00'"},
        {"a generated box with white-space: pre and no newline is one line",
         "h('content:\"a  b\";white-space:pre')",
         "'12.00'"},
        // The spaces kept sideways: a shrink-to-fit host is as wide as its
        // generated run, so `pre` answers 4 and 5 letters where `normal`
        // collapses to 3. Chromium 158: 24.09, 18.06, 30.11 — 4, 3 and 5
        // times its advance; the expectation is the engine's own advance,
        // measured above, times the letter count.
        {"a generated box with white-space: pre keeps its doubled space",
         "w('content:\"a  b\";white-space:pre')",
         "(4 * adv).toFixed(2)"},
        {"a generated box with white-space: normal collapses its doubled space",
         "w('content:\"a  b\";white-space:normal')",
         "(3 * adv).toFixed(2)"},
        {"a generated box with white-space: pre keeps its edge spaces",
         "w('content:\" a b \";white-space:pre')",
         "(5 * adv).toFixed(2)"},
        // The same three cases are the INHERITED value's (CSS
        // Pseudo-Elements 4 §2): `white-space` on the host, the generated
        // box inheriting it. Chromium 158: 24, 24.09 (4 letters).
        {"an inherited white-space: pre keeps the generated box's newline",
         "hi('white-space:pre', 'content:\"a\\\\A b\"')",
         "'24.00'"},
        {"an inherited white-space: pre keeps the generated box's spaces",
         "wi('white-space:pre', 'content:\"a  b\"')",
         "(4 * adv).toFixed(2)"},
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
