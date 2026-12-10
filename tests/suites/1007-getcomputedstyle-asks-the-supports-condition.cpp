// Phase 1007, finding 1007: what `getComputedStyle` reads asks the
// `@supports` condition, as the cascade that paints does, and a `@supports`
// block is a rule of the sheet with its `conditionText` and its children —
// the object model both references hold.
//
// Row 111 of the table: twelve paragraphs, each with one rule in a
// `@supports` block of its own, measured against Chromium 158 by the landing
// session on 8 December 2026. What was painted followed the condition; what
// `getComputedStyle` read did not — every block's rules were read as applied,
// whatever the condition said — and `cssRules` flattened the block's children
// into the sheet, so no rule of the block had a `conditionText` at all.
// Every answer below was re-measured on Chromium 158 and jsdom 31 while this
// was written; the two references agree on all of them, and the engine gave
// the same before this phase only for the blocks whose condition holds.
TEST(getcomputedstyle_asks_the_supports_condition) {
    using namespace litebird;

    // The row's table, read back: the block whose condition holds answers its
    // colour, the three whose conditions do not hold answer the default —
    // what is painted already answered, and now the read agrees with it.
    {
        TestPage page;
        page.load("<!doctype html><style>"
                  "@supports (display: grid) { #s1 { color: rgb(1, 1, 1) } }"
                  "@supports (display: nonsense) { #s2 { color: rgb(2, 2, 2) } }"
                  "@supports selector(:nonsense) { #s5 { color: rgb(5, 5, 5) } }"
                  "@supports (display: grid) and (not (display: inline-grid)) { #s6 { color: rgb(6, 6, 6) } }"
                  "</style>"
                  "<div id=s1>a</div><div id=s2>b</div><div id=s5>c</div><div id=s6>d</div>");
        auto colour = [&](const char* id) {
            return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) + "')).color")
                .to_string();
        };
        assert(colour("s1") == "rgb(1, 1, 1)");
        assert(colour("s2") == "rgb(0, 0, 0)");
        assert(colour("s5") == "rgb(0, 0, 0)");
        assert(colour("s6") == "rgb(0, 0, 0)");

        // `cssRules`: four blocks, each a `CSSSupportsRule` (type 12) holding
        // its one child — not four style rules of the sheet. The condition is
        // the text as written after `@supports`, and `cssText` is the block
        // serialized the way both references serialize it, byte for byte.
        assert(page.js.eval("document.styleSheets[0].cssRules.length").to_string() == "4");
        assert(page.js.eval("CSSRule.SUPPORTS_RULE").to_string() == "12");
        assert(page.js.eval("document.styleSheets[0].cssRules[0].type").to_string() ==
               page.js.eval("CSSRule.SUPPORTS_RULE").to_string());
        auto condition = [&](int index) {
            return page.js.eval("document.styleSheets[0].cssRules[" + std::to_string(index) + "].conditionText")
                .to_string();
        };
        assert(condition(0) == "(display: grid)");
        assert(condition(1) == "(display: nonsense)");
        assert(condition(2) == "selector(:nonsense)");
        assert(condition(3) == "(display: grid) and (not (display: inline-grid))");
        assert(page.js.eval("document.styleSheets[0].cssRules[0].cssRules.length").to_string() == "1");
        assert(page.js.eval("JSON.stringify(document.styleSheets[0].cssRules[0].cssText)").to_string() ==
               "\"@supports (display: grid) {\\n  #s1 { color: rgb(1, 1, 1); }\\n}\"");
        assert(page.js.eval("document.styleSheets[0].cssRules[0].cssRules[0].cssText").to_string() ==
               "#s1 { color: rgb(1, 1, 1); }");
    }

    // Both conditions of a nested pair are asked: a `@media` block whose
    // query matches holds a `@supports` block whose condition does not, and
    // nothing of it reaches the element. A `@layer` block still holds its
    // rules unconditionally, as it did before this phase.
    {
        TestPage page;
        page.load("<!doctype html><style>"
                  "@media screen { @supports (display: nonsense) { #n { color: rgb(5, 5, 5) } } }"
                  "@layer a { #l { color: rgb(3, 3, 3) } }"
                  "</style>"
                  "<div id=n>a</div><div id=l>b</div>");
        assert(page.js.eval("getComputedStyle(document.getElementById('n')).color").to_string() == "rgb(0, 0, 0)");
        assert(page.js.eval("getComputedStyle(document.getElementById('l')).color").to_string() == "rgb(3, 3, 3)");
    }

    // A script's writes: a block inserted into the sheet is a rule of it,
    // its condition is asked in the cascade like any other, a rule inserted
    // into the block is its child, and deleting the block takes both away.
    // (`conditionText` is read, not written: a write leaves the condition
    // the sheet was parsed with, as both references answer.)
    {
        TestPage page;
        page.load("<!doctype html><style>#t { color: rgb(6, 6, 6) }</style><div id=t>a</div><div id=w>b</div>");
        assert(page.js.eval("(function () {"
                            "  var s = document.styleSheets[0];"
                            "  s.insertRule('@supports (display: flex) { #w { color: rgb(9, 9, 9) } }', 0);"
                            "  var r = s.cssRules[0];"
                            "  r.conditionText = 'nope';"
                            "  return r.type + ' ' + r.conditionText + ' ' +"
                            "         getComputedStyle(w).color + ' ' + getComputedStyle(t).color;"
                            "})()")
                   .to_string() == "12 (display: flex) rgb(9, 9, 9) rgb(6, 6, 6)");
        assert(page.js.eval("(function () {"
                            "  var r = document.styleSheets[0].cssRules[0];"
                            "  r.insertRule('#u { color: rgb(7, 7, 7) }', 0);"
                            "  return r.cssRules.length + ' ' + getComputedStyle(w).color;"
                            "})()")
                   .to_string() == "2 rgb(9, 9, 9)");
        assert(page.js.eval("(function () {"
                            "  var s = document.styleSheets[0];"
                            "  s.deleteRule(0);"
                            "  return s.cssRules.length + ' ' +"
                            "         getComputedStyle(w).color + ' ' + getComputedStyle(t).color;"
                            "})()")
                   .to_string() == "1 rgb(0, 0, 0) rgb(6, 6, 6)");
    }

    // The condition is the engine's own answer, the one `CSS.supports` and
    // the paint cascade give: a system colour is a colour (Phase 937), so
    // the block is entered, exactly as the references enter it. (A value
    // that is not a colour at all is not asked here: the engine's own
    // `supports_declaration` still answers too generously for some of them
    // — that is `CSS.supports`'s open row, #922, and both cascades in this
    // engine ask it together, so the read and the paint agree either way.)
    {
        TestPage page;
        page.load("<!doctype html><style>"
                  "@supports (color: ActiveBorder) { #a { color: rgb(2, 2, 2) } }"
                  "</style>"
                  "<div id=a>a</div>");
        assert(page.js.eval("getComputedStyle(document.getElementById('a')).color").to_string() == "rgb(2, 2, 2)");
    }
}
