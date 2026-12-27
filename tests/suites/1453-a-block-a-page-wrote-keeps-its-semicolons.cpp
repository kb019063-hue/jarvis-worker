// Phase 1453, finding 1453: a declaration list a page wrote is read at the
// same nest level the sheet's own list is — CSS Syntax 3 §5.4.2 counts `(`,
// `[` and `{` as one open nest, so a semicolon inside `--x: { a: b; c: d }`
// is a token of the value and not the end of the declaration.
//
// Row 8 of the table. Before this phase the engine held the block whole only
// where it had chosen to: its sheet scanner passed the flag on, because a
// sheet is where a block may legitimately stand — `nested_rule_open_brace`
// refuses to mistake a `--` prelude for a rule — while the three doors a page
// writes through left it off. So `style="--x: { a: b; c: d }"` read back
// `--x: { a: b;` in cssText, answered `{ a: b` for the property, and lost
// `c: d }` to the declaration after it; the cascade did the same, so a
// `color: var(--x)` built on such a property resolved a fragment.
//
// One answer is not the same at every door, and the references do not hold it
// to be: inside a rule `--x: a} b; color: red`, the `}` is the rule's own
// closer, so the declaration ends holding `--x: a`; in a list a page wrote
// there is no rule to close, the `}` is the parse error, and both references
// drop the declaration whole. Every value below was measured on jsdom 31 and
// Chromium 158; the two agree on all of them, and so does the engine now.
TEST(a_block_a_page_wrote_keeps_its_semicolons) {
    using namespace litebird;

    // The written list: cssText, the length, and the property read back.
    {
        TestPage page;
        page.load("<!doctype html><p>t</p>");
        auto wrote = [&](const char* text, const char* css, const char* value, int length) {
            page.js.eval(("var s = document.createElement('div').style; s.cssText = '" +
                          std::string(text) + "';")
                             .c_str());
            assert(page.js.eval("s.cssText").to_string() == std::string(css));
            assert(page.js.eval("s.length").to_string() == std::to_string(length));
            assert(page.js.eval("s.getPropertyValue('--x')").to_string() == std::string(value));
        };
        // The row's list, and its two shorter kin: a bracket block, and a block
        // nested in a block, which is one nest level deeper still.
        wrote("--x: { a: b; c: d }", "--x: { a: b; c: d };", "{ a: b; c: d }", 1);
        wrote("--x: [a; b]", "--x: [a; b];", "[a; b]", 1);
        wrote("--x: {{a; b}}", "--x: {{a; b}};", "{{a; b}}", 1);
        // A block that holds a declaration of its own is no exception: `top`
        // was never set, because it never left the block.
        wrote("--x: {a; top: 7px}", "--x: {a; top: 7px};", "{a; top: 7px}", 1);
        assert(page.js.eval("s.getPropertyValue('top')").to_string().empty());
        // An empty block, and the two doors that already held: a paren and a
        // function both count as the same nest.
        wrote("--x: {}", "--x: {};", "{}", 1);
        wrote("--x: (a; b)", "--x: (a; b);", "(a; b)", 1);
        wrote("--x: func(a;b)", "--x: func(a;b);", "func(a;b)", 1);
        // Neighbours are not eaten by the block, and the block is not eaten by
        // them: three declarations, in the order they were written.
        wrote("color: red; --x: {a;b}; --y: [c;d]", "color: red; --x: {a;b}; --y: [c;d];", "{a;b}", 3);
        assert(page.js.eval("s.getPropertyValue('--y')").to_string() == "[c;d]");
        assert(page.js.eval("s.getPropertyValue('color')").to_string() == "red");
        wrote("--x: {a;b}; --y: [c;d]; top: 3px", "--x: {a;b}; --y: [c;d]; top: 3px;", "{a;b}", 3);
        // `!important` belongs to the declaration, not to the last token of the
        // block inside it.
        wrote("color: red; --x: { a: b !important; c: d }; --y: 2",
              "color: red; --x: { a: b !important; c: d }; --y: 2;", "{ a: b !important; c: d }", 3);
        // What the shield does not shield: an empty value is still an empty
        // value, and a declaration of nothing keeps its place in the list.
        wrote("--x: ;", "--x: ;", "", 1);
    }

    // A non-custom property cannot take a block as its value, so the whole
    // declaration is dropped — and the declaration written after it survives.
    {
        TestPage page;
        page.load("<!doctype html><p>t</p>");
        page.js.eval("var s = document.createElement('div').style;"
                     "s.cssText = 'top: {a; b}; color: red';");
        assert(page.js.eval("s.cssText").to_string() == "color: red;");
        assert(page.js.eval("s.length").to_string() == "1");
        assert(page.js.eval("s.getPropertyValue('top')").to_string().empty());
    }

    // The `style` attribute and the cascade's own read of it. The attribute
    // keeps the text as it was written; the list behind it is what was cut.
    {
        TestPage page;
        page.load("<!doctype html><html><body>"
                  "<p id='a' style=\"--x: { a: b; c: d }\">t</p>"
                  "<p id='b' style=\"--x: {a; b}; color: red\">t</p>"
                  "</body></html>");
        assert(page.js.eval("document.getElementById('a').style.cssText")
                   .to_string() == "--x: { a: b; c: d };");
        assert(page.js.eval("getComputedStyle(document.getElementById('a')).getPropertyValue('--x')")
                   .to_string() == "{ a: b; c: d }");
        // The declaration after the block is still one declaration of its own:
        // the block did not swallow it, and it did not swallow the block.
        assert(page.js.eval("document.getElementById('b').style.length").to_string() == "2");
        assert(page.js.eval("getComputedStyle(document.getElementById('b')).getPropertyValue('--x')")
                   .to_string() == "{a; b}");
        assert(page.js.eval("getComputedStyle(document.getElementById('b')).color")
                   .to_string() == "rgb(255, 0, 0)");
    }

    // The one answer that is not the same at both doors: a `}` with nothing
    // open. Inside a rule it is the rule's closer, and the declaration ends
    // holding what came before it; in a list a page wrote, both references
    // drop the declaration, and the rest of the list is read.
    {
        TestPage page;
        page.load("<!doctype html><html><head>"
                  "<style>#r { --x: a} b; color: red }</style>"
                  "</head><body><p id='r'>t</p></body></html>");
        assert(page.js.eval("document.styleSheets[0].cssRules[0].style.cssText")
                   .to_string() == "--x: a;");
        assert(page.js.eval("document.styleSheets[0].cssRules[0].style.getPropertyValue('--x')")
                   .to_string() == "a");
        page.js.eval("var s = document.createElement('div').style;"
                     "s.cssText = '--x: a} b; color: red'");
        assert(page.js.eval("s.cssText").to_string() == "color: red;");
        assert(page.js.eval("s.length").to_string() == "1");
        assert(page.js.eval("s.getPropertyValue('--x')").to_string().empty());
        assert(page.js.eval("s.getPropertyValue('color')").to_string() == "red");
    }

    // A list of one, kept whole, whatever the door it came in by: the
    // attribute, a `cssText` write, and `setProperty`.
    {
        TestPage page;
        page.load("<!doctype html><html><body><p id='e' style=\"--x: { a: b; c: d }\">t</p>"
                  "</body></html>");
        const std::string want = "{ a: b; c: d }";
        assert(page.js.eval("document.getElementById('e').style.getPropertyValue('--x')")
                   .to_string() == want);
        page.js.eval("var s = document.createElement('div').style");
        page.js.eval("s.cssText = '--x: { a: b; c: d }'");
        assert(page.js.eval("s.getPropertyValue('--x')").to_string() == want);
        page.js.eval("s.cssText = ''; s.setProperty('--x', '{ a: b; c: d }')");
        assert(page.js.eval("s.getPropertyValue('--x')").to_string() == want);
        assert(page.js.eval("s.cssText").to_string() == "--x: { a: b; c: d };");
    }

    // And the substitution that was the point of the row: a var() over a
    // property whose value is a block resolves the whole of it.
    {
        TestPage page;
        page.load("<!doctype html><html><body>"
                  "<p id='e' style=\"--x: { a: b; c: d }; color: var(--x)\">t</p></body></html>");
        assert(page.js.eval("document.getElementById('e').style.length").to_string() == "2");
        assert(page.js.eval("getComputedStyle(document.getElementById('e')).getPropertyValue('--x')")
                   .to_string() == "{ a: b; c: d }");
    }
}
