// Phase 1752, finding 1514's open shape, task 1752: a `<bad-url-token>` ends the
// declaration that holds it.
//
// `url(` is not a function of the value's own. CSS Syntax 3 §4.3.6 makes an unquoted
// url whose text holds a `(`, a quote, or whitespace followed by anything but `)` a
// *bad* url token, and §4.3.7 consumes its remnants to the next `)` or to the end of
// the input. So `url(var(--y))` is one bad url token `url(var(--y)` and a `)` left
// over, and §5.4.1 puts `<bad-url-token>` among the tokens a `<declaration-value>` may
// not hold: the declaration is none, whatever stands after the token. jsdom 31.0.0 and
// Chromium 158.0.0 refuse it alike, at the attribute, in a sheet, through `setProperty`
// and in the computed read; `tools/computed/1752-bad-url-token-probe.py` measured
// 45 shapes at 8 doors, 346 graded reads, and found 116 of them where both references
// agree and this engine differed (main `6ac3139`); 2 are left after this row. `css_holds_bad_url_token` in `include/litebird/css/CssText.hpp` is
// now the one answer to that question, and the doors read it.
//
// What stays a value is what the references keep: `url(a)`, a *quoted* `url("a(b")`,
// whose parenthesis is inside the string and not in the url token, and `url(a\28 b)`,
// where the escape stands for the parenthesis and never ends the token. Finding 1514
// held `url(a\28 b)` back for the last of those: `css_url_token_end` skipped a
// backslash and one character, so the hex escape's own digits and the whitespace that
// ends them were read as the url's text, and ` b)` looked like whitespace before a
// `b` — bad, when §4.3.7 says the escape is one character of the address. It now
// consumes the escape with `css_consume_escape`, which is the same reader the ident
// scan uses.
//
// The row's other half, which this phase does not do: an unclosed `var(` at the end of
// a *regular* property's value. `margin-top: var(--y` counts as a declaration in both
// references (`style.length` 3 where this engine says 2, and the computed margin is
// `5px` where this engine computes `0px`), but the two split on how the value reads
// back — jsdom writes `var(--y)`, Chromium `var(--y` — so there is no text to record.
// `docs/tasks/1752-a-url-token-that-holds-a-paren-is-refused.md` says so with those
// figures, and the EOF-recovery path of #997 (`eof_length_math_property`) is where it
// would be mended.

TEST(a_url_token_holding_a_paren_ends_its_declaration) {
    using namespace litebird;

    // The attribute door. Every element carries `--y: 5px`, the shape, and
    // `color: red` after it, so a declaration that runs off the end of the value is
    // visible as the loss of the declaration that followed.
    {
        TestPage page;
        page.load("<!doctype html><html><body>"
                  "<div id='a' style='--y: 5px; --x: url(var(--y)); color: red'>t</div>"
                  "<div id='b' style='--y: 5px; --x: url(a(b)c); color: red'>t</div>"
                  "<div id='c' style='--y: 5px; --x: url((a)); color: red'>t</div>"
                  "<div id='d' style='--y: 5px; --x: url( var(--y) ); color: red'>t</div>"
                  "<div id='e' style='--y: 5px; --x: url(data:x(y)z); color: red'>t</div>"
                  "<div id='f' style='--y: 5px; --x: url(a b); color: red'>t</div>"
                  "<div id='g' style='--y: 5px; --x: url(a; color: red'>t</div>"
                  "<div id='h' style='--y: 5px; --x: var(--nope, url(a(b))); color: red'>t</div>"
                  "<div id='i' style='--y: 5px; margin-top: var(--y, url(a(b))); color: red'>t</div>"
                  "<div id='j' style='--y: 5px; --x: url(var(--y)) !important; color: red'>t</div>"
                  "<div id='k' style='--y: 5px; --x: URL(var(--y)); color: red'>t</div>"
                  "<div id='l' style='--y: 5px; --x: func(url(a(b))); color: red'>t</div>"
                  "<div id='m' style='--y: 5px; --x: @url(a(b)); color: red'>t</div>"
                  "<div id='n' style='--y: 5px; --x: #url(a(b)); color: red'>t</div>"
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
        auto colour = [&](const char* id) {
            return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) +
                                "')).color")
                .to_string();
        };

        // A bad url token, and the declaration is none: nothing read back, and the
        // `color` after it stands, so the value did not run on past the `;`.
        assert(declared("--x", "a").empty());
        assert(read("--x", "a").empty());
        assert(count("a") == "2");
        assert(colour("a") == "rgb(255, 0, 0)");
        for (const char* id : {"b", "c", "d", "e", "f", "h"}) {  // h: the remnant ends at the
                                                                   // url's own `)`, which then
                                                                   // closes the var call
            assert(declared("--x", id).empty());
            assert(read("--x", id).empty());
            assert(count(id) == "2");
            assert(colour(id) == "rgb(255, 0, 0)");
        }
        // `url(a` on its own is a whole `<url-token>` and a value (the probe's `eof-open`,
        // which the references keep); this one is bad, because §4.3.6 puts whitespace
        // before anything but `)` in the list. §4.3.7 then runs its remnants to the end of
        // the input, so `; color: red` is inside the token: one declaration — `--y`, closed
        // before the url opened — the value refused, and the colour the page asked for gone
        // with the text that took it. Measured alike by jsdom 31.0.0 and Chromium 158.
        assert(declared("--x", "g").empty());
        assert(count("g") == "1");
        assert(colour("g") == "rgb(0, 0, 0)");
        // A reference whose fallback is a bad url is refused where it is substituted,
        // so the longhand keeps the value the page has without it.
        assert(declared("margin-top", "i").empty());
        assert(read("margin-top", "i") == "0px");
        // The priority is no help, and neither is another name for the function: the
        // `!important` of `--x: url(var(--y)) !important` is a priority on a declaration
        // that is none, and `URL(` is the same url token read without regard to case.
        for (const char* id : {"j", "k", "l"}) {
            assert(declared("--x", id).empty());
            assert(read("--x", id).empty());
            assert(count(id) == "2");
            assert(colour(id) == "rgb(255, 0, 0)");
        }
        assert(declared("--x", "j").empty());
        assert(read("color", "j") == "rgb(255, 0, 0)");
        // An at-keyword and a hash carry a name of their own, so the bracket after them
        // opens a block and its parentheses pair: both references keep these two values,
        // and §4.3.6's rule is about a url token, which these are not.
        assert(declared("--x", "m") == "@url(a(b))");
        assert(read("--x", "m") == "@url(a(b))");
        assert(count("m") == "3");
        assert(declared("--x", "n") == "#url(a(b))");
        assert(count("n") == "3");
    }

    // What the references keep: a whole url token, a quoted one whose parenthesis is
    // inside the string, and an escaped one, which is a character of the address and
    // never the parenthesis that would make the token bad.
    {
        TestPage page;
        page.load("<!doctype html><html><body>"
                  "<div id='a' style='--y: 5px; --x: url(a); color: red'>t</div>"
                  "<div id='b' style='--y: 5px; --x: url(&quot;a(b&quot;); color: red'>t</div>"
                  "<div id='c' style=\"--y: 5px; --x: url(a\\28 b); color: red\">t</div>"
                  "<div id='d' style='--y: 5px; --x: url(a;b); color: red'>t</div>"
                  "<div id='e' style='--y: 5px; --x: var(--nope, url(a;b)); color: red'>t</div>"
                  "<div id='f' style='--y: 5px; --x: url(a\\29 b); color: red'>t</div>"
                  "</body></html>");
        auto declared = [&](const char* prop, const char* id) {
            return page.js.eval("document.getElementById('" + std::string(id) +
                                "').style.getPropertyValue('" + prop + "')")
                .to_string();
        };
        auto read = [&](const char* prop, const char* id) {
            return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) +
                                "')).getPropertyValue('" + prop + "')")
                .to_string();
        };
        auto count = [&](const char* id) {
            return page.js.eval("document.getElementById('" + std::string(id) + "').style.length")
                .to_string();
        };
        assert(declared("--x", "a") == "url(a)");
        assert(count("a") == "3");
        assert(declared("--x", "b") == "url(\"a(b\")");
        assert(count("b") == "3");
        // The escape of §4.3.7: `\28` *is* the parenthesis, so the token ends at the
        // url's own `)`, and the declaration is a declaration. Measured on both
        // references, which read `url(a\28 b)` back exactly as it was written.
        assert(declared("--x", "c") == "url(a\\28 b)");
        assert(read("--x", "c") == "url(a\\28 b)");
        assert(count("c") == "3");
        // A semicolon inside a url token is a character of the address, not the end of
        // the declaration (finding 1514), and it is still one when the url is bad.
        assert(declared("--x", "d") == "url(a;b)");
        assert(count("d") == "3");
        assert(declared("--x", "e") == "var(--nope, url(a;b))");
        assert(read("--x", "e") == "url(a;b)");
        assert(count("e") == "3");
        assert(declared("--x", "f") == "url(a\\29 b)");
    }

    // The sheet door and the script door read the same rule, so a value handed to
    // `setProperty` is refused there too and leaves the block empty.
    {
        TestPage page;
        page.load("<!doctype html><html><head><style>"
                  "#s { --y: 5px; --x: url(var(--y)); background-image: url(image-set(a)) }"
                  "#t { --y: 5px; --x: url(a\\28 b) }"
                  "</style></head><body><div id='s'></div><div id='t'></div></body></html>");
        // Found by its selector, not by an index: a harness that has a sheet of its
        // own would otherwise be read instead.
        auto rule_read = [&](const char* sel, const char* prop) {
            return page.js.eval(std::string("(function(){var ss=document.styleSheets;"
                                "for(var i=0;i<ss.length;i++){var rs=ss[i].cssRules;"
                                "for(var j=0;j<rs.length;j++){if(rs[j].selectorText==='") + sel +
                                "'){return rs[j].style.getPropertyValue('" + prop + "');}}}"
                                "return 'NORULE';})()")
                .to_string();
        };
        assert(rule_read("#s", "--x").empty());
        assert(rule_read("#s", "background-image").empty());
        assert(rule_read("#s", "--y") == "5px");
        assert(rule_read("#t", "--x") == "url(a\\28 b)");
        page.js.eval("var s = document.getElementById('s').style;");
        auto set_read = [&](const char* prop, const char* value) {
            page.js.eval(std::string("s.cssText = ''; s.setProperty('") + prop + "', '" + value + "');");
            return page.js.eval("s.getPropertyValue('" + std::string(prop) + "') + '|' + s.length")
                .to_string();
        };
        assert(set_read("--x", "url(var(--y))") == "|0");
        assert(set_read("--x", "url(a(b)c)") == "|0");
        assert(set_read("background-image", "url(var(--y))") == "|0");
        assert(set_read("--x", "url(a)") == "url(a)|1");
        // The argument travels through a JS string literal, so its backslash is written
        // twice there and once in the text; what comes back is the eleven characters
        // `url(a\28 b)`, one backslash.
        assert(set_read("--x", "url(a\\\\28 b)") == "url(a\\28 b)|1");
        // A value the grammar refuses for its own reason is refused the same way, and
        // this is not that row: `url(red)` is a whole url token, and `color` refuses it.
        assert(set_read("color", "url(red)") == "|0");
    }

    // The scan's own question, asked of the header: what a url token is, quoted or
    // not, escaped or not, inside another function or after an at-keyword.
    {
        assert(litebird::css_holds_bad_url_token("url(var(--y))"));
        assert(litebird::css_holds_bad_url_token("url(a(b)c)"));
        assert(litebird::css_holds_bad_url_token("url(data:x(y)z)"));
        // An address that holds none of §4.3.6's characters is a whole `<url-token>` even
        // without its `)`, so `url(a` is not a *bad* url token: `setProperty('--x','url(a')`
        // keeps it in both references and here, and so does the attribute (the probe's
        // `eof-open`). The text written above it is what the row's `g` element holds, and
        // that one is bad — see below.
        assert(!litebird::css_holds_bad_url_token("url(a"));
        assert(!litebird::css_holds_bad_url_token("url(a;b)"));  // `;` is a url code point
        // Reaching the end of the input without a `)` is not what makes a url bad; §4.3.6's
        // characters are. `url(a b` holds whitespace before a `b` and `url(a(b` a
        // parenthesis, so both are bad and end their declaration — which is what both
        // references do with them, and the row's `eof-ws` and `eof-paren`.
        assert(litebird::css_holds_bad_url_token("url(a b"));
        assert(litebird::css_holds_bad_url_token("url(a(b"));
        // And an address that holds none of them is a `<url-token>` however it ends:
        // `url("a.png` never closed its string, `url(a\)b)` no more than that, and both are
        // values — as `tests/suites/1136-a-mask-image-that-is-no-image-is-refused.cpp` has
        // held at the same doors since Phase 1136.
        assert(!litebird::css_holds_bad_url_token("url(\"a.png"));
        assert(!litebird::css_holds_bad_url_token("url(a\)b"));
        assert(!litebird::css_holds_bad_url_token("url(a.png"));
        assert(!litebird::css_holds_bad_url_token("url(a)"));
        assert(litebird::css_holds_bad_url_token("func(url(a(b)))"));
        // Whitespace before the url's own `)` is allowed; whitespace before anything
        // else is the end of the token and the start of a bad one (§4.3.6).
        assert(!litebird::css_holds_bad_url_token("url( a )"));
        assert(litebird::css_holds_bad_url_token("url(a b)"));
        assert(!litebird::css_holds_bad_url_token("url(\"a(b\")"));
        assert(!litebird::css_holds_bad_url_token("url(a\\28 b)"));
        assert(!litebird::css_holds_bad_url_token("url(a\\)b)"));
        assert(!litebird::css_holds_bad_url_token("@url(a(b))"));
        assert(!litebird::css_holds_bad_url_token("#url(a(b))"));
        assert(!litebird::css_holds_bad_url_token("linear-gradient(red, blue)"));
        // The name an escape spells is the name the tokenizer read: `\75 rl(` is `url(`.
        assert(litebird::css_holds_bad_url_token("\\75 rl(a(b)"));
    }
}
