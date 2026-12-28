// Phase 1514, finding 1514: what a `var()` call holds is a value, and so the
// semicolon at the top level of its argument list ends one instead of filling in
// a fallback, and a call with nothing before its first comma names no property to
// substitute (CSS Variables 1 §3). Row 11 of the table: the `setProperty` value
// parser, which stored the lists both references refuse.
//
// Before this phase `style.setProperty('--x', 'var(--y, 1px; 2px)')` answered
// `var(--y, 1px; 2px)` and the element held one declaration, so the fallback
// substituted and a width written the same way painted `1px` where jsdom 31.0.0
// and Chromium 158.0.0 both read nothing at all. The same text through the
// `style` attribute, a `cssText` write or a `<style>` was stored the same way,
// which is why the scan sits in `CssParser` and all four doors call it — the way
// row 8's `declaration_end` is shared.
//
// The three refusals that belong to one door only are held here too, because the
// row is the value door: `red; blue`, `red !important` and `a} b` are refused
// through `setProperty` and the property setter, and accepted as a declaration
// list written the same way (`--x: {a}; color: red` is two declarations, and both
// references keep both). The `!` is refused because the method carries the
// important flag in its third argument, not in its second.
//
// Every value below was measured on jsdom 31 and Chromium 158; the two agree on
// all of them, and so does the engine now. `var(--y, {a; b})` and `var(a\; b)`
// are the two shapes they do not agree on, and so are held nowhere.
TEST(a_variables_semicolon_ends_the_value) {
    using namespace litebird;

    // The value door: what a refusal leaves behind is nothing at all — no entry,
    // no length, nothing to read back — and no mark on what the block held before
    // the write.
    {
        TestPage page;
        page.load("<!doctype html><p>t</p>");
        auto refused = [&](const char* value) {
            page.js.eval("var s = document.createElement('div').style;"
                         "s.cssText = ''; s.setProperty('--y', 'keep');");
            page.js.eval((std::string("s.setProperty('--x', '") + value + "');").c_str());
            assert(page.js.eval("s.getPropertyValue('--x')").to_string().empty());
            assert(page.js.eval("s.getPropertyValue('--y')").to_string() == "keep");
            assert(page.js.eval("s.length").to_string() == "1");
            assert(page.js.eval("s.cssText").to_string() == "--y: keep;");
        };
        // The row's list, and its kin: the semicolon one function deeper, the
        // name in another case, the call cut short, and a call with nothing in it.
        refused("var(--y, 1px; 2px)");
        refused("calc(var(a; b))");
        refused("url(var(a;b))");
        refused("(var(a; b))");
        refused("[var(a;b)]");
        refused("VAR(a; b)");
        refused("var(a;b");
        refused("var()");
        refused("var(,)");
        refused("var( )");
        refused("[var()]");
        refused("calc(var())");
        // The value door's own three, which a declaration list reads differently.
        refused("red; blue");
        refused("red;");
        refused("red !important");
        refused("red!important");
        refused("a} b; color: red");
        refused("{a}; color: red");
        refused("[a; b] }");
        refused("!");
    }

    // What the scan does not refuse: a plain function, a block, a bracket and a
    // bare parenthesis are not a variable's argument list; an empty fallback is
    // still a fallback; and an escape before the semicolon or the bang makes it a
    // character of the value rather than a mark (CSS Syntax 3 §4.3.7).
    {
        TestPage page;
        page.load("<!doctype html><p>t</p>");
        auto kept = [&](const char* value, const char* stored) {
            page.js.eval("var s = document.createElement('div').style; s.cssText = '';");
            page.js.eval((std::string("s.setProperty('--x', '") + value + "');").c_str());
            assert(page.js.eval("s.getPropertyValue('--x')").to_string() == std::string(stored));
            assert(page.js.eval("s.length").to_string() == "1");
            assert(page.js.eval("s.cssText").to_string() ==
                   std::string("--x: ") + stored + ";");
        };
        kept("func(a; b)", "func(a; b)");
        kept("{a; b}", "{a; b}");
        kept("[a; b]", "[a; b]");
        kept("()", "()");
        kept("a{!}b", "a{!}b");
        kept("var(--a,)", "var(--a,)");
        kept("var(--a)", "var(--a)");
        kept("var(--y, url(a;b))", "var(--y, url(a;b))");
        kept("\"a;b\"", "\"a;b\"");
        // The two escaped marks, which are what the backslash says and not the
        // semicolon and the bang the door otherwise refuses.
        kept("red\\\\;blue", "red\\;blue");
        kept("red \\\\!important", "red \\!important");
    }

    // The same value on a property that is not a custom one: the refusal is about
    // the value and not about the name, and an ordinary property that can take the
    // text takes it whole.
    {
        TestPage page;
        page.load("<!doctype html><p>t</p>");
        page.js.eval("var s = document.createElement('div').style; s.cssText = '';");
        page.js.eval("s.setProperty('margin-top', 'calc(var(a; b))')");
        assert(page.js.eval("s.getPropertyValue('margin-top')").to_string().empty());
        assert(page.js.eval("s.length").to_string() == "0");
        page.js.eval("s.cssText = ''; s.setProperty('margin-top', 'var(--y, 25px)')");
        assert(page.js.eval("s.getPropertyValue('margin-top')").to_string() == "var(--y, 25px)");
    }

    // The list doors, where the row's text is a declaration among others: the
    // variable's semicolon takes the declaration out and leaves its neighbours,
    // which is what the block and the function do not.
    {
        TestPage page;
        page.load("<!doctype html><html><body>"
                  "<p id='a' style=\"--x: var(--y, 1px; 2px); color: red\"></p>"
                  "<p id='b' style=\"--x: {a}; color: red\"></p>"
                  "<p id='c' style=\"--x: var(); color: red\"></p>"
                  "<p id='d' style=\"--x: (var(a; b)); color: red; --z: func(a;b)\"></p>"
                  "</body></html>");
        auto text = [&](const char* id) {
            return page.js.eval("document.getElementById('" + std::string(id) + "').style.cssText")
                .to_string();
        };
        assert(text("a") == "color: red;");
        assert(text("b") == "--x: {a}; color: red;");
        assert(text("c") == "color: red;");
        assert(text("d") == "color: red; --z: func(a;b);");
        assert(page.js.eval("document.getElementById('a').style.length").to_string() == "1");
        assert(page.js.eval("document.getElementById('b').style.length").to_string() == "2");
        assert(page.js.eval("document.getElementById('b').style.getPropertyValue('--x')")
                   .to_string() == "{a}");
        // The same list through a `cssText` write, which is the other door of the
        // two that read a whole list at once.
        page.js.eval("var s = document.createElement('div').style;"
                     "s.cssText = '--x: var(--y,1px;2px); --y: keep; width: 5px'");
        assert(page.js.eval("s.cssText").to_string() == "--y: keep; width: 5px;");
        assert(page.js.eval("s.getPropertyValue('--x')").to_string().empty());
    }

    // The rule door: the same list read out of a `<style>`, where the declaration
    // the references drop is not in the rule's own `style` either.
    {
        TestPage page;
        page.load("<!doctype html><html><head><style>"
                  "#a { --x: var(--y, 1px; 2px); color: red }"
                  "#b { --x: var(); width: 5px }"
                  "#c { --x: func(a; b); --y: [var()] }"
                  "</style></head><body><p id='p'>t</p></body></html>");
        auto held = [&](const char* id) {
            return page.js.eval("document.styleSheets[0].cssRules[" + std::string(id) + "].style.cssText")
                .to_string();
        };
        assert(held("0") == "color: red;");
        assert(held("1") == "width: 5px;");
        assert(held("2") == "--x: func(a; b);");
    }

    // The property setter shares `StyleState::set_value` with `setProperty`, so it
    // refuses what the method refuses and keeps what it keeps. A custom property
    // has no named accessor: `s['--x'] = 'func(a; b)'` writes nothing at all in
    // jsdom 31.0.0 and Chromium 158.0.0, which is why the control is an ordinary
    // property here and not `--x`.
    {
        TestPage page;
        page.load("<!doctype html><p>t</p>");
        page.js.eval("var s = document.createElement('div').style; s.cssText = '';");
        page.js.eval("s.color = 'var(--y, 1px; 2px)'");
        assert(page.js.eval("s.length").to_string() == "0");
        page.js.eval("s.color = 'a} b'");
        page.js.eval("s.color = 'var()'");
        assert(page.js.eval("s.cssText").to_string() == "");
        page.js.eval("s.color = 'var(--y, 25px)'");
        assert(page.js.eval("s.color").to_string() == "var(--y, 25px)");
        assert(page.js.eval("s.length").to_string() == "1");
        page.js.eval("s['--x'] = 'func(a; b)'");
        assert(page.js.eval("s.cssText").to_string() == "color: var(--y, 25px);");
    }

    // The name an escape makes. An escaped character is a name character of the
    // token it stands in (CSS Syntax 3 §4.3.4), so the ident run before a bracket
    // reaches past the backslash: `a\var()` is the function `avar` and
    // `foo\2d var()` is `foo-var`, and neither of them is a variable, so their
    // semicolon and their empty argument list are ordinary text — which is what
    // finding 1514 got wrong at first and what the trial against Chromium 158.0
    // sent back for. The one whitespace a hex escape takes is not a boundary, so
    // `\76 ar(a; b)` is `var(a; b)` after all, and the second whitespace of
    // `foo\2d  var()` is. Every value below was measured on jsdom 31 and
    // Chromium 158, and the two agree on all of them.
    {
        TestPage page;
        page.load("<!doctype html><p>t</p>");
        auto wrote = [&](const char* value, const char* stored) {
            page.js.eval("var s = document.createElement('div').style; s.cssText = '';");
            page.js.eval((std::string("s.setProperty('--x', '") + value + "');").c_str());
            assert(page.js.eval("s.getPropertyValue('--x')").to_string() == std::string(stored));
        };
        // Four backslashes here are two in the JS the page runs and one in the CSS
        // that reaches the parser.
        wrote("a\\\\var()", "a\\var()");
        wrote("a\\\\var(--y; 1px)", "a\\var(--y; 1px)");
        wrote("foo\\\\2d var()", "foo\\2d var()");
        page.js.eval("s.cssText = ''; s.setProperty('--x', '\\\\76 ar(a; b)')");
        assert(page.js.eval("s.getPropertyValue('--x')").to_string().empty());
        assert(page.js.eval("s.length").to_string() == "0");
        page.js.eval("s.cssText = ''; s.setProperty('--x', 'foo\\\\2d  var()')");
        assert(page.js.eval("s.length").to_string() == "0");
        // The list doors read the same names: the escaped function keeps its
        // semicolon whole, and the name that an escape spells is refused.
        page.load("<!doctype html><html><body>"
                  "<p id='a' style=\"--x: a\\var(--y; 1px); color: red\"></p>"
                  "<p id='b' style=\"--x: foo\\2d var(); color: red\"></p>"
                  "<p id='c' style=\"--x: \\76 ar(a; b); color: red\"></p>"
                  "</body></html>");
        assert(page.js.eval("document.getElementById('a').style.getPropertyValue('--x')")
                   .to_string() == "a\\var(--y; 1px)");
        assert(page.js.eval("document.getElementById('a').style.length").to_string() == "2");
        assert(page.js.eval("document.getElementById('b').style.cssText")
                   .to_string() == "--x: foo\\2d var(); color: red;");
        assert(page.js.eval("document.getElementById('c').style.cssText")
                   .to_string() == "color: red;");
    }

    // The cascade behind layout reads the same list through a second parser, and
    // this is the door the row was paid for: a width whose value holds the
    // variable's semicolon is no width at all, so the box is as wide as its
    // unstyleable sibling — where the engine used to paint the fallback. jsdom
    // answers `auto` for a width it never lays out, so what is held is the
    // equality of two siblings and the substitution that still works.
    {
        TestPage page;
        page.load("<!doctype html><html><head>"
                  "<style>#s1 { --y: 30px; width: var(--y, 1px; 2px) }"
                  "#s2 { --y: 30px; width: calc(var()) }"
                  "#s3 { width: var(--nope, 25px) }"
                  "#s4 { --y: 30px; width: var(--y) }</style></head><body>"
                  "<p id='a' style='--y: 30px; width: var(--y, 1px; 2px)'>t</p>"
                  "<p id='b' style='--y: 30px; width: var( )'>t</p>"
                  "<p id='plain'>t</p>"
                  "<p id='s1'>t</p><p id='s2'>t</p><p id='s3'>t</p><p id='s4'>t</p>"
                  "</body></html>");
        auto read = [&](const char* prop, const char* id) {
            return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) +
                                "'))." + prop)
                .to_string();
        };
        const std::string page_width = read("width", "plain");
        assert(read("width", "a") == page_width);
        assert(read("width", "b") == page_width);
        assert(read("width", "s1") == page_width);
        assert(read("width", "s2") == page_width);
        // And the substitution that is a variable's whole point is untouched: a
        // fallback fills in when the name is not set, and a name reads when it is.
        assert(read("width", "s3") == "25px");
        assert(read("width", "s4") == "30px");
        assert(read("width", "plain") == page_width);
    }
}
