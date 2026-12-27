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
// `c: d }` to the declaration after it. Two cascades read that attribute and
// both cut it: the one behind the object model's `getComputedStyle`, and the one
// behind layout, whose parser of its own (`CssParser::parse_declaration`)
// counted `(` and `[` as an open nest but not `{` — which applied a width
// written inside a block and lost a width written after one.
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

    // The cascade behind layout reads a declaration list as well, through a
    // second parser of its own — `CssParser::parse_declaration`, which counted
    // `(` and `[` as an open nest but not `{`. It answered both halves of the
    // row's question wrongly where the two references agree: the declaration
    // written after a block was lost (`--x: {a; b}; width: 25px` computed no
    // width at all, where jsdom 31 and Chromium 158 both answer `25px`), and a
    // declaration written inside one was applied (`--x: {color: red; width:
    // 30px}` computed `30px`, which neither reference does). Where a box's
    // width is the viewport's business, the equality of two unstyleable
    // siblings is what is held rather than a number, since jsdom answers
    // `auto` for a width it never lays out.
    {
        TestPage page;
        page.load("<!doctype html><html><head>"
                  "<style>#s1 { --x: {a; b}; width: 25px }"
                  "#s2 { --x: {color: red; width: 30px} }"
                  "#s3 { color: red; --x: {a; b}; width: 25px }</style></head><body>"
                  "<p id='a' style='--x: {a; b}; width: 25px'>t</p>"
                  "<p id='b' style='--x: {color: red; width: 30px}'>t</p>"
                  "<p id='plain'>t</p>"
                  "<p id='s1'>t</p><p id='s2'>t</p><p id='s3'>t</p>"
                  "</body></html>");
        auto read = [&](const char* prop, const char* id) {
            return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) +
                                "'))." + prop)
                .to_string();
        };
        // Both references answer 25px for these three, and rgb(255, 0, 0) for
        // the `color` written beside the block.
        assert(read("width", "a") == "25px");
        assert(read("width", "s1") == "25px");
        assert(read("width", "s3") == "25px");
        assert(read("color", "s3") == "rgb(255, 0, 0)");
        // And nothing a block holds reaches the box: the two paragraphs whose
        // only declaration is a block are as wide and as black as the one with
        // no style attribute at all.
        assert(read("width", "b") == read("width", "plain"));
        assert(read("width", "s2") == read("width", "plain"));
        assert(read("color", "b") == "rgb(0, 0, 0)");
        assert(read("color", "s2") == "rgb(0, 0, 0)");
        assert(read("display", "b") == "block");
    }

    // The rule door, where the same list is read from a `<style>` and the
    // question is what the rule holds. A prelude that is no selector —
    // `top:`, `.9x` — never made a nested rule in the two references, so the
    // declarations around it stay in the rule's own `style`; the engine had
    // marked the item nested before it knew, and answered an empty rule. A
    // prelude that *is* a selector still takes the run after it out, which is
    // CSS Nesting's nested-declarations rule, and that is unchanged here.
    {
        TestPage page;
        page.load("<!doctype html><html><head><style>"
                  "#a { top: {a; b}; color: red }"
                  "#b { .9x { color: red }; width: 5px }"
                  "#c { @nope { color: red }; color: blue }"
                  "#d { color: green; .9x { color: red }; width: 5px }"
                  "#e { a:hover { color: red }; width: 5px }"
                  "</style></head><body><p id='p'>t</p></body></html>");
        auto held = [&](const char* id) {
            return page.js.eval("document.styleSheets[0].cssRules[" + std::string(id) + "].style.cssText")
                .to_string();
        };
        assert(held("0") == "color: red;");
        assert(held("1") == "width: 5px;");
        assert(held("2") == "color: blue;");
        assert(held("3") == "color: green; width: 5px;");
        // The control: a real nested rule, and the run after it belongs to a
        // rule of its own — the same answer in both references, and the same
        // one this engine gives. (What the two references also answer here is
        // `#e.cssRules.length === 2`, which the engine does not hold yet:
        // finding 1453 records that door as open.)
        assert(held("4") == "");
        assert(page.js.eval("document.styleSheets[0].cssRules[1].style.length").to_string() == "1");
    }
}
