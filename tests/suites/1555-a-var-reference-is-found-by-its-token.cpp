// Phase 1555, finding 1514's open cause, task 847 row 14: a `var()` reference is
// found by its token, not by the substring `var(`.
//
// Before this phase the substitution scanner read the text. That was wrong in both
// directions, and the two wrongs hid each other: `--x: \76 ar(--y)` holds a
// reference to CSS Syntax 3 §4.3.4 — an escape is a name character of the token it
// stands in — and was passed over, because three letters `var` written after a
// backslash are not the four characters `var(`; and `--x: foo\2d var(--y)` is the
// function `foo-var`, `--x: 1var(--y)` one dimension with the unit `var`,
// `--x: #var(--y)` a hash and `--x: @var(--y)` an at-keyword, and all of those were
// read as calls, because the letters `var(` sit somewhere in the text (§4.3.1,
// §4.3.7, §4.3.8). `css_variable_call_at` in `include/litebird/css/CssText.hpp` is
// the one answer to *where is the next var() call*, read with the tokenizer's own
// `css_opens_ident`, `css_consume_ident`, `css_consume_number` and
// `css_url_token_end`; the substitution, the `variable_call_invalid` rejection and
// the `css_scan_var_functions` doors all call it, so they cannot fall out of step.
//
// Every answer below was measured against jsdom 31.0.0 and Chromium 158.0.0, which
// agree on all of it. So does the engine now: `scratch/probe12.py` asks these ten
// declarations at six reads, 60 answers, none apart. `--x: foo\2d var()` is the
// shape finding 1514 held back from both corpora next to the comment that said why,
// and it is in `declarations.py` and `style_api.py` now. The spelling of a value an
// escape spells is written back decoded through `setProperty` where both references
// write it as it was given — a rule of the serialiser, not of the scanner, and the
// reason this suite asks the declarations a page writes.

TEST(a_var_reference_is_found_by_its_token) {
    using namespace litebird;

    // The declarations a page writes, read at the two doors a reference answers:
    // the custom property's own computed value, and the longhand it was substituted
    // into. `--y: 5px` is on the same element throughout.
    {
        TestPage page;
        page.load("<!doctype html><html><body>"
                  "<p id='a' style=\"--y: 5px; --x: \\76 ar(--y); margin-top: var(--x)\">t</p>"
                  "<p id='b' style=\"--y: 5px; --x: foo\\2d var(--y); margin-top: var(--x)\">t</p>"
                  "<p id='c' style=\"--y: 5px; --x: var(--\\79); margin-top: var(--x)\">t</p>"
                  "<p id='d' style=\"--y: 5px; --x: V\\41R(--y); margin-top: var(--x)\">t</p>"
                  "<p id='e' style=\"--y: 5px; --x: 1var(--y); margin-top: var(--x)\">t</p>"
                  "<p id='f' style=\"--x: #var(a; b); color: red\">t</p>"
                  "<p id='g' style=\"--x: @var(a; b); color: red\">t</p>"
                  "<p id='h' style=\"--x: foo\\2d var(); color: red\">t</p>"
                  "<p id='i' style=\"--x: \\76 ar(); color: red\">t</p>"
                  "<p id='j' style=\"--y: 5px; --x: va\\72 (--y); margin-top: var(--x)\">t</p>"
                  "</body></html>");
        auto read = [&](const char* prop, const char* id) {
            return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) +
                                "')).getPropertyValue('" + prop + "')")
                .to_string();
        };
        auto declared = [&](const char* prop, const char* id) {
            return page.js.eval("document.getElementById('" + std::string(id) +
                                "').style.getPropertyValue('" + prop + "')")
                .to_string();
        };
        auto count = [&](const char* id) {
            return page.js.eval("document.getElementById('" + std::string(id) + "').style.length")
                .to_string();
        };

        // An escape that spells `var` is the function, and it substitutes: `\76 ar`
        // is `var`, and the one whitespace after a hex escape belongs to the escape,
        // so `va\72 (--y)` reaches its bracket as a name that has not ended.
        assert(read("--x", "a") == "5px");
        assert(read("margin-top", "a") == "5px");
        assert(read("--x", "j") == "5px");
        assert(read("margin-top", "j") == "5px");
        // The name a call gives is read the same way: `--\79` is the property `--y`,
        // and `V\41R` is `VAR`, which is `var` in another case (CSS Values are
        // ASCII case-insensitive in a function name, and a custom property's name is
        // not — `var(--Y)` is no reference to `--y`).
        assert(read("--x", "c") == "5px");
        assert(read("margin-top", "c") == "5px");
        assert(read("--x", "d") == "5px");
        assert(read("margin-top", "d") == "5px");
        // The declaration is written back as the page wrote it, at both reads.
        assert(declared("--x", "a") == "\\76 ar(--y)");
        assert(declared("--x", "c") == "var(--\\79)");
        assert(declared("--x", "d") == "V\\41R(--y)");
        assert(count("a") == "3");
        assert(count("c") == "3");

        // The letters that are not the function, which the substring read made into
        // one: `foo\2d var(--y)` is `foo-var`, and its value is the token stream it
        // is written as. A `--y` inside it is nothing — no reference was made.
        assert(declared("--x", "b") == "foo\\2d var(--y)");
        assert(read("--x", "b") == "foo\\2d var(--y)");
        assert(read("margin-top", "b") == "0px");
        // `1var(--y)` is one dimension with the unit `var` and a block; the block is
        // not a function's, so no substitution runs and the longhand keeps its
        // initial value, which margin-top's is: `0px`.
        assert(declared("--x", "e") == "1var(--y)");
        assert(read("--x", "e") == "1var(--y)");
        assert(read("margin-top", "e") == "0px");
        // A hash and an at-keyword carry names of their own (§4.3.1), so the bracket
        // opens a block and not a call: the semicolon inside it is a token of a
        // block, which a value does not hold, and the declaration stands.
        assert(declared("--x", "f") == "#var(a; b)");
        assert(read("--x", "f") == "#var(a; b)");
        assert(read("color", "f") == "rgb(255, 0, 0)");
        assert(declared("--x", "g") == "@var(a; b)");
        assert(read("--x", "g") == "@var(a; b)");
        assert(read("color", "g") == "rgb(255, 0, 0)");

        // The row's own gate, which finding 1514 measured and could not fix: the
        // empty call after an escaped hyphen is the function `foo-var`, so the
        // declaration is written as both references write it and its computed value
        // is the text — where the substring scanner saw `var()`, tried to substitute
        // an empty call, and answered nothing at all.
        assert(declared("--x", "h") == "foo\\2d var()");
        assert(read("--x", "h") == "foo\\2d var()");
        assert(count("h") == "2");
        assert(read("color", "h") == "rgb(255, 0, 0)");
        // And an empty call written *as* an escape is `var()`, which is refused: the
        // declaration is no declaration, and the one that follows it stands.
        assert(declared("--x", "i").empty());
        assert(read("--x", "i").empty());
        assert(count("i") == "1");
        assert(read("color", "i") == "rgb(255, 0, 0)");
    }

    // The value door, the same rule on the other side of `setProperty`: a name an
    // escape spells is a call, and the letters `var` inside `url()` are no call,
    // because a url token holds no function however its text reads.
    {
        TestPage page;
        page.load("<!doctype html><html><head><style>#s { --y: 5px }</style></head>"
                  "<body><div id='s'></div></body></html>");
        page.js.eval("var s = document.getElementById('s').style;");
        auto set_read = [&](const char* value) {
            page.js.eval(std::string("s.cssText = ''; s.setProperty('--x', '") + value + "');");
            return page.js.eval("s.getPropertyValue('--x') + '|' +"
                                " getComputedStyle(document.getElementById('s'))"
                                ".getPropertyValue('--x')")
                .to_string();
        };
        assert(set_read("foo\\\\2d var()") == "foo\\2d var()|foo\\2d var()");
        assert(set_read("\\\\76 ar(--y)") == "\\76 ar(--y)|5px");
        assert(set_read("1var(--y)") == "1var(--y)|1var(--y)");
        assert(set_read("@var(--y)") == "@var(--y)|@var(--y)");
        assert(set_read("var(--\\\\79)") == "var(--\\79)|5px");
        assert(set_read("V\\\\41R(--y)") == "V\\41R(--y)|5px");
        assert(set_read("va\\\\72 (--y)") == "va\\72 (--y)|5px");
        assert(set_read("#var(a; b)") == "#var(a; b)|#var(a; b)");
        // An empty call is refused wherever it is spelled, and `> ar()` is one.
        assert(set_read("\\\\76 ar()") == "|");

        // A value written into a regular property is a reference there too, and a
        // non-reference is refused there as the grammar refuses it.
        page.js.eval("s.cssText = ''; s.setProperty('margin-top', '\\\\76 ar(--y)');");
        assert(page.js.eval("getComputedStyle(document.getElementById('s'))"
                            ".getPropertyValue('margin-top')")
                   .to_string() == "5px");
        page.js.eval("s.cssText = ''; s.setProperty('margin-top', '1var(--y)');");
        assert(page.js.eval("s.length").to_string() == "0");
        page.js.eval("s.cssText = ''; s.setProperty('margin-top', '1px var(--y)');");
        assert(page.js.eval("s.length").to_string() == "1");
    }
}
