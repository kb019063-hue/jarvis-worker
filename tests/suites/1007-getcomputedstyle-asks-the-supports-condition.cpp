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

    // The landing session's wide page of 10 December 2026: forty-one
    // conditions, each in its own sheet, run against Chromium 158 through
    // `tools/watch/try.sh`. Eight answers the phase's first cut had lost
    // are pinned here — a condition the grammar refuses makes the whole
    // at-rule invalid and the block is not in the sheet (`and`/`or` mixed
    // without parentheses, an unclosed parenthesis, a bare identifier), a
    // function-shaped `not( … )` is kept and answered false, a parenthesised
    // chain is kept and answered true, and the two declarations
    // `supports_declaration` used to refuse — a custom property with no
    // value, and `mask-repeat` — are answered as the references answer
    // them. The page's other answers: 182 of 258 mended by this phase,
    // none lost.
    {
        TestPage page;
        auto sheet = [](const char* id, const char* cond) {
            // The style takes the `s` of its number and the div the `p`,
            // as the landing session's page had them: one id per element.
            const std::string n(id + 1);
            return std::string("<style id=\"s") + n + "\">#" + id + " { color: rgb(1, 2, 3); } @supports " + cond +
                   " { #" + id + " { color: rgb(20, 40, 60); } }</style>";
        };
        page.load("<!doctype html>" + sheet("p23", "(mask-repeat: repeat-x)") +
                  sheet("p24", "(mask-repeat: nonsense)") + sheet("p26", "(--x:)") +
                  sheet("p33", "((display: grid) and (color: red))") +
                  sheet("p37", "(display: grid) and (color: red) or (width: 1px)") +
                  sheet("p38", "not(display: nonsense)") + sheet("p39", "(display: grid") +
                  sheet("p40", "garbage") +
                  "<div id=p23>a</div><div id=p24>b</div><div id=p26>c</div><div id=p33>d</div>"
                  "<div id=p37>e</div><div id=p38>f</div><div id=p39>g</div><div id=p40>h</div>");
        auto colour = [&](const char* id) {
            return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) + "')).color")
                .to_string();
        };
        // The two declarations the parser used to refuse: `mask-repeat` is
        // a property (with the value grammar the references give it), and
        // a custom property takes an empty value.
        assert(colour("p23") == "rgb(20, 40, 60)");
        assert(colour("p24") == "rgb(1, 2, 3)");
        assert(colour("p26") == "rgb(20, 40, 60)");
        // A parenthesised chain is one condition, kept and asked.
        assert(colour("p33") == "rgb(20, 40, 60)");
        assert(page.js.eval("document.getElementById('s33').sheet.cssRules.length").to_string() == "2");
        assert(page.js.eval("document.getElementById('s33').sheet.cssRules[1].conditionText").to_string() ==
               "((display: grid) and (color: red))");
        // `not( … )` is a function, not the keyword: the block is kept and
        // the condition is false, as both references answer it.
        assert(colour("p38") == "rgb(1, 2, 3)");
        assert(page.js.eval("document.getElementById('s38').sheet.cssRules.length").to_string() == "2");
        assert(page.js.eval("document.getElementById('s38').sheet.cssRules[1].conditionText").to_string() ==
               "not(display: nonsense)");
        // A condition the grammar refuses makes the at-rule invalid: the
        // block is not in the sheet, its children are not in the sheet,
        // and `cssRules[1]` is nothing to read — a TypeError, as in both
        // references. The base rule of the sheet is all there is.
        for (const char* id : {"p37", "p39", "p40"}) {
            assert(page.js.eval("document.getElementById('s" + std::string(id + 1) + "').sheet.cssRules.length")
                       .to_string() == "1");
            assert(page.js.eval("(function () { try { return document.getElementById('s" +
                                std::string(id + 1) + "').sheet.cssRules[1].type; } catch (e) { return e.name; } })()")
                       .to_string() == "TypeError");
        }
        assert(colour("p37") == "rgb(1, 2, 3)");
        assert(colour("p39") == "rgb(1, 2, 3)");
        assert(colour("p40") == "rgb(1, 2, 3)");
    }

    // The landing session's generated page of 420 conditions, 10 December
    // 2026: ten answers the phase's second cut lost, all measured on
    // Chromium 158 and jsdom 31 alike. Two grammars the engine answered
    // too generously under `not` and `and` — a colour and a length — and
    // one `selector()` shape: the function takes a single complex
    // selector, so a top-level comma makes a list the references refuse,
    // while the comma inside `:is( … )` is not top-level.
    {
        TestPage page;
        auto sheet = [](const char* id, const char* cond) {
            const std::string n(id + 1);
            return std::string("<style id=\"s") + n + "\">#" + id + " { color: rgb(1, 2, 3); } @supports " + cond +
                   " { #" + id + " { color: rgb(20, 40, 60); width: 33px; } }</style>";
        };
        page.load("<!doctype html>" + sheet("q1", "(color: nonsense)") + sheet("q2", "(width: nonsense)") +
                  sheet("q3", "not (color: nonsense)") + sheet("q4", "not (width: nonsense)") +
                  sheet("q5", "selector(a,b)") + sheet("q6", "not selector(a,b)") +
                  sheet("q7", "(color: nonsense) and (mask-repeat: repeat-x)") +
                  sheet("q8", "(mask-repeat: repeat-x) and selector(a,b)") +
                  sheet("q9", "selector(:is(div, span))") + sheet("q10", "selector(div, span)") +
                  "<div id=q1>a</div><div id=q2>b</div><div id=q3>c</div><div id=q4>d</div><div id=q5>e</div>"
                  "<div id=q6>f</div><div id=q7>g</div><div id=q8>h</div><div id=q9>i</div><div id=q10>j</div>");
        auto colour = [&](const char* id) {
            return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) + "')).color")
                .to_string();
        };
        // The two grammars: false direct, and the negation the leniency
        // used to invert.
        assert(colour("q1") == "rgb(1, 2, 3)");
        assert(colour("q2") == "rgb(1, 2, 3)");
        assert(colour("q3") == "rgb(20, 40, 60)");
        assert(colour("q4") == "rgb(20, 40, 60)");
        assert(colour("q7") == "rgb(1, 2, 3)");
        // One complex selector, not a list: the comma at the top level
        // refuses the condition; inside `:is( … )` it does not.
        assert(colour("q5") == "rgb(1, 2, 3)");
        assert(colour("q6") == "rgb(20, 40, 60)");
        assert(colour("q8") == "rgb(1, 2, 3)");
        assert(colour("q9") == "rgb(20, 40, 60)");
        assert(colour("q10") == "rgb(1, 2, 3)");
        // The refused conditions still hold their blocks: both references
        // keep them in the sheet and answer the condition false.
        for (const char* id : {"q1", "q2", "q5", "q10"}) {
            assert(page.js.eval("document.getElementById('s" + std::string(id + 1) + "').sheet.cssRules.length")
                       .to_string() == "2");
        }
    }

    // The landing session's grammar-generated page of 625 conditions, 10
    // December 2026, second round: every production of
    // `<supports-condition>` asked through a style sheet, `insertRule`,
    // `CSS.supports` and inside `@media`, against Chromium 158. The pins
    // are the shapes this round mended — a declaration with `!important`,
    // a prefixed property, the two font functions the grammar defines, an
    // operator with no space before it, the unknown forms the grammar
    // keeps and answers false, and what `insertRule` throws on.
    {
        TestPage page;
        auto sheet = [](const char* id, const char* cond) {
            const std::string n(id + 1);
            return std::string("<style id=\"s") + n + "\">#" + id + " { color: rgb(1, 2, 3); } @supports " + cond +
                   " { #" + id + " { color: rgb(20, 40, 60); width: 33px; } }</style>";
        };
        page.load("<!doctype html>" + sheet("g1", "(display: grid !important)") +
                  sheet("g2", "(-webkit-appearance: none)") + sheet("g3", "font-tech(color-COLRv1)") +
                  sheet("g4", "font-format(woff2)") + sheet("g5", "font-format(nonsense)") +
                  sheet("g6", "(display: grid)and (color: red)") + sheet("g7", "(display: grid) and(color: red)") +
                  sheet("g8", "(foo)") + sheet("g9", "not (foo)") + sheet("g10", "()") +
                  sheet("g11", "selector()") + sheet("g12", "not (width: calc(1px + ))") +
                  "<div id=g1>a</div><div id=g2>b</div><div id=g3>c</div><div id=g4>d</div><div id=g5>e</div>"
                  "<div id=g6>f</div><div id=g7>g</div><div id=g8>h</div><div id=g9>i</div><div id=g10>j</div>"
                  "<div id=g11>k</div><div id=g12>l</div>");
        auto colour = [&](const char* id) {
            return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) + "')).color")
                .to_string();
        };
        auto rules = [&](const char* id) {
            return page.js.eval("document.getElementById('s" + std::string(id + 1) + "').sheet.cssRules.length")
                .to_string();
        };
        // A declaration with `!important`, a prefixed property the browser
        // has, and the two font functions the grammar defines: all hold.
        assert(colour("g1") == "rgb(20, 40, 60)");
        assert(colour("g2") == "rgb(20, 40, 60)");
        assert(colour("g3") == "rgb(20, 40, 60)");
        assert(colour("g4") == "rgb(20, 40, 60)");
        // A format the engine does not hold does not hold.
        assert(colour("g5") == "rgb(1, 2, 3)");
        // The operator needs whitespace after it, not before: `(a)and (b)`
        // is the condition, `(a) and(b)` is a syntax error.
        assert(colour("g6") == "rgb(20, 40, 60)");
        assert(rules("g6") == "2");
        assert(rules("g7") == "1");
        // What the grammar lets through as something it does not know is
        // kept and answered false — `not` of it is true.
        assert(rules("g8") == "2");
        assert(colour("g8") == "rgb(1, 2, 3)");
        assert(colour("g9") == "rgb(20, 40, 60)");
        assert(rules("g10") == "2");
        assert(colour("g10") == "rgb(1, 2, 3)");
        assert(rules("g11") == "2");
        assert(colour("g11") == "rgb(1, 2, 3)");
        // A calculation that does not parse is not a length, so its
        // negation holds.
        assert(colour("g12") == "rgb(20, 40, 60)");
        // What does not parse in a style sheet does not parse in
        // `insertRule`: both references throw `SyntaxError`.
        auto insert = [&](const char* cond) {
            return page.js.eval("(function () { try { document.styleSheets[0].insertRule("
                                "'@supports " + std::string(cond) + " { #a { top: 1px } }', 0);"
                                " return 'inserted'; } catch (e) { return e.name; } })()")
                .to_string();
        };
        assert(insert("(display: grid) and(color: red)") == "SyntaxError");
        assert(insert("not not (display: grid)") == "SyntaxError");
        assert(insert("(display: grid) and not (display: grid)") == "SyntaxError");
        assert(insert("(display: grid) and (color: red) or (width: 1px)") == "SyntaxError");
        assert(insert("(display: grid)and (color: red)") == "inserted");
    }

    // The tokenizer's own cases, 10 December 2026, fourth round: the
    // condition is read as tokens and not as text. A comment is no token
    // and separates two; an identifier is its value however it is
    // spelled; `url(` is a URL token; every bracket kind pairs. Each pin
    // is an answer Chromium 158 gave on the generated page.
    {
        TestPage page;
        auto sheet = [](const char* id, const char* cond) {
            const std::string n(id + 1);
            return std::string("<style id=\"s") + n + "\">#" + id + " { color: rgb(1, 2, 3); } @supports " + cond +
                   " { #" + id + " { color: rgb(20, 40, 60); width: 33px; } }</style>";
        };
        page.load("<!doctype html>" + sheet("h1", "not/**/(foo)") +
                  sheet("h2", "(display: grid)/**/and/**/(display: grid)") +
                  sheet("h3", "(display: grid) a\\6e d (display: grid)") +
                  sheet("h4", "n\\6f t (foo)") + sheet("h5", "(d\\69 splay: grid)") +
                  sheet("h6", "(display: gr\\69 d)") + sheet("h7", "not(display: nonsense)") +
                  sheet("h8", "(display: grid) and(display: grid)") +
                  sheet("h9", "(size: a4)") + sheet("h10", "(-webkit-box-flex: 1)") +
                  sheet("h11", "(width: attr(x))") +
                  "<div id=h1>a</div><div id=h2>b</div><div id=h3>c</div><div id=h4>d</div><div id=h5>e</div>"
                  "<div id=h6>f</div><div id=h7>g</div><div id=h8>h</div><div id=h9>i</div>"
                  "<div id=h10>j</div><div id=h11>k</div>");
        auto colour = [&](const char* id) {
            return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) + "')).color")
                .to_string();
        };
        auto rules = [&](const char* id) {
            return page.js.eval("document.getElementById('s" + std::string(id + 1) + "').sheet.cssRules.length")
                .to_string();
        };
        // A comment where a space stands separates the tokens: the
        // negation holds, the chain holds.
        assert(rules("h1") == "2");
        assert(colour("h1") == "rgb(20, 40, 60)");
        assert(colour("h2") == "rgb(20, 40, 60)");
        // An identifier is its value however spelled: `a\6e d` is `and`,
        // `n\6f t` is `not`, `d\69 splay` and `gr\69 d` are the
        // declaration they spell.
        assert(colour("h3") == "rgb(20, 40, 60)");
        assert(colour("h4") == "rgb(20, 40, 60)");
        assert(colour("h5") == "rgb(20, 40, 60)");
        assert(colour("h6") == "rgb(20, 40, 60)");
        // `not(` with no comment is the function and false; `and` glued
        // to its parenthesis is a syntax error — the rule is not in the
        // sheet, as in both references.
        assert(colour("h7") == "rgb(1, 2, 3)");
        assert(rules("h8") == "1");
        assert(colour("h8") == "rgb(1, 2, 3)");
        // Registered knowledge the browser answers: `size` is a `@page`
        // property, `-webkit-box-flex` a registered alias, `attr()`
        // substitutes a length — the landing page's three held rows,
        // decided to the browser's list, 11 December 2026.
        assert(colour("h9") == "rgb(20, 40, 60)");
        assert(colour("h10") == "rgb(20, 40, 60)");
        assert(colour("h11") == "rgb(20, 40, 60)");
        // `conditionText` reads the condition back as written, comment
        // and escapes included.
        assert(page.js.eval("document.getElementById('s1').sheet.cssRules[1].conditionText").to_string() ==
               "not/**/(foo)");
        // What does not tokenize as a condition does not parse in
        // `insertRule`: a URL token, an unmatched bracket, a function
        // name that begins the condition and an operator glued to its
        // parenthesis.
        auto insert = [&](const char* cond) {
            // The condition goes into a JavaScript string literal: a
            // backslash in it is doubled so the JS parser reads the
            // condition back as it was written.
            std::string esc;
            for (const char* p = cond; *p; ++p) esc += (*p == '\\') ? "\\\\" : std::string(1, *p);
            return page.js.eval("(function () { try { document.styleSheets[0].insertRule("
                                "'@supports " + esc + " { #a { top: 1px } }', 0);"
                                " return 'inserted'; } catch (e) { return e.name; } })()")
                .to_string();
        };
        assert(insert("url(x)") == "SyntaxError");
        assert(insert("(--v: [)") == "SyntaxError");
        assert(insert("selector(div))") == "SyntaxError");
        assert(insert("selector(div) and(display: grid)") == "SyntaxError");
        assert(insert("selector(div)or(display: grid)") == "SyntaxError");
        assert(insert("not selector(div) and (display: grid)") == "SyntaxError");
        assert(insert("(display: grid)/**/and/**/(color: red)") == "inserted");
        assert(insert("n\\6f t (foo)") == "inserted");
    }
}
