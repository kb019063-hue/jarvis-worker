// Phase 1244, finding 1244: a media query list reads back the way CSSOM §4.2
// serialises it, and not the way the page wrote it. `matchMedia(q).media`
// answered `q` as given, so `SCREEN` stayed `SCREEN` and `screen or print` —
// a query the grammar does not take — read back as a query; a sheet's list
// dropped the empty alternatives of `screen,,print` instead of writing them
// `not all`, so `,` was an empty list where a browser has two; and a `@media`
// rule's prelude read back as it was typed.
//
// The answers here are Chromium 158.0.8127.0's, asked of `matchMedia`,
// a `<style>` element's `sheet.media` and a `@media` rule's own list in
// `build/reference` (the harness `build/reference/media.cjs` runs a script in
// the reference browser; the same script runs in this engine through
// `--run-script`). 132 cases were asked of both and these are the ones that
// disagree with `main`: 96 of `matchMedia(...).media`, the sheet table's 19,
// the rule table's 4, and the 10 of `appendMedium`/`deleteMedium`. 131 of the
// 132 agree; the one that does not is an `@media` rule whose query ends inside
// a group, which Chromium's CSS parser refuses and this engine keeps, with the
// list properly `not all` — the parser's row, not this list's.
//
// What serialisation is: each alternative lowercased, one space where
// whitespace stands, a feature's colon written `feature: value` (Phase 864
// had that much), a media type of `all` left out when a condition follows it
// (`all and (min-width: 1px)` is `(min-width: 1px)`), a group the text left
// open closed where the text ends (`((width)` is `((width))`), an empty
// alternative and one that does not parse both `not all` (Media Queries 4
// §3.1), and the list that is empty or all whitespace the empty string with a
// length of 0.
TEST(a_media_query_list_reads_back_as_cssom_serialises_it) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head>" "</head><body><p id='p'>probe</p></body></html>");

    const auto ask = [&page](const std::string& expr) { return page.js.eval(expr).to_string(); };

    // ----------------------------------------------------------------
    // 1. `matchMedia(q).media`: the list as it reads, whatever was typed.
    // ----------------------------------------------------------------
    {
        struct { const char* q; const char* want; } cases[] = {
            // A media type: case, and the spaces around it, are not its text.
            {"screen", "screen"},
            {"SCREEN", "screen"},
            {"  screen  ", "screen"},
            {"all", "all"},
            {"print", "print"},
            {"not all", "not all"},
            {"NOT ALL", "not all"},
            {"only screen", "only screen"},
            // A feature's colon reads `feature: value`, and the words around
            // it are lowercased.
            {"screen and (min-width: 100px)", "screen and (min-width: 100px)"},
            {"screen and (min-width:100px)", "screen and (min-width: 100px)"},
            {"screen AND (MIN-WIDTH: 100px)", "screen and (min-width: 100px)"},
            {"(-webkit-min-device-pixel-ratio: 1)", "(-webkit-min-device-pixel-ratio: 1)"},
            {"(min-resolution: 2dppx)", "(min-resolution: 2dppx)"},
            // The comma list: one space after each comma, and an empty
            // alternative is `not all` and is still an alternative.
            {"screen,(min-width: 100px)", "screen, (min-width: 100px)"},
            {"screen , print", "screen, print"},
            {"screen,,print", "screen, not all, print"},
            {"screen,", "screen, not all"},
            {",screen", "not all, screen"},
            {"screen ,, ", "screen, not all, not all"},
            {"print, screen", "print, screen"},
            {"", ""},
            {" ", ""},
            {",", "not all, not all"},
            // A query the grammar does not take reads `not all`; one it does
            // take reads as written, even where nothing matches it.
            {"bogus", "bogus"},
            {"not bogus", "not bogus"},
            {"not screen", "not screen"},
            {"screen and (bogus-feature: 1)", "screen and (bogus-feature: 1)"},
            {"screen or print", "not all"},
            {"screen screen", "not all"},
            {"not not screen", "not all"},
            {"@media screen", "not all"},
            {"only (width)", "not all"},
            {"and (width)", "not all"},
            {"not", "not all"},
            {"all and", "not all"},
            {"screen and", "not all"},
            {"(min-width: 100px))", "not all"},
            // A condition: `or` is a joiner there, a group may be nested, and
            // an empty group is a group.
            {"(width)", "(width)"},
            {"(color)", "(color)"},
            {"()", "()"},
            {"not (width)", "not (width)"},
            {"(width) or (height)", "(width) or (height)"},
            {"(min-width: 100px) and (max-width: 900px)",
             "(min-width: 100px) and (max-width: 900px)"},
            {"screen and (width) and (height)", "screen and (width) and (height)"},
            {"((min-width: 1px))", "((min-width: 1px))"},
            {"print and (width)", "print and (width)"},
            {"not screen and (width)", "not screen and (width)"},
            {"screen and not (width)", "screen and not (width)"},
            {"only screen and (width)", "only screen and (width)"},
            // `all` before a condition says nothing, and is not written.
            {"all and (min-width: 1px)", "(min-width: 1px)"},
            // A group left open is closed where the text ends.
            {"screen and (min-width: 100px", "screen and (min-width: 100px)"},
            {"((width)", "((width))"},
            // A CSS comment is whitespace, wherever it stands and whether or
            // not the text ends inside it; a list that is only a comment is
            // the empty list.
            {"(color) /* c */", "(color)"},
            {"/* c */ (color)", "(color)"},
            {"(color) /* c", "(color)"},
            {"(/* c */color)", "(color)"},
            {"screen /* c */ and (color)", "screen and (color)"},
            {"SCREEN/*c*/, print", "screen, print"},
            {"(width)/*x*/,", "(width), not all"},
            {"/*x*/", ""},
            // A condition's groups are read the same way the alternative's
            // own are, and the colon inside each one is spaced: a nested
            // `max-width:900px` is `max-width: 900px` too.
            {"((min-width:100px) and (max-width:900px))", "((min-width: 100px) and (max-width: 900px))"},
            {"(not (color:8))", "(not (color: 8))"},
            {"(min-width:100px)and (max-width:900px)", "(min-width: 100px) and (max-width: 900px)"},
            {"(min-width : 100px)", "(min-width: 100px)"},
            {"(min-width:  100px)", "(min-width: 100px)"},
            {"(color:8 )", "(color: 8)"},
            {"(min-width:100px) and ((max-width:900px) or (color:8))",
             "(min-width: 100px) and ((max-width: 900px) or (color: 8))"},
            {"screen and ((min-width:100px) and (max-width:900px))",
             "screen and ((min-width: 100px) and (max-width: 900px))"},
            {"(min-width:1px) and (max-width:9px) and (color)", "(min-width: 1px) and (max-width: 9px) and (color)"},
            {"(not (color:8)) and (min-width:1px)", "(not (color: 8)) and (min-width: 1px)"},
            {"((color))", "((color))"},
            // A group holding more than a feature this engine knows is
            // `<general-enclosed>`: it reads back as the text it was written
            // as, and the query around it matches nothing.
            {"(bogus)", "(bogus)"},
            {"(bogus-feature: 1)", "(bogus-feature: 1)"},
            {"(foo:\"a:b\")", "(foo:\"a:b\")"},
            {"( foo : \"a:b\" )", "( foo : \"a:b\" )"},
            {"((foo))", "((foo))"},
            {"((min-width:100px)and(max-width:900px))", "((min-width:100px)and(max-width:900px))"},
            {"((MIN-WIDTH:100px)and(max-width:900px))", "((MIN-WIDTH:100px)and(max-width:900px))"},
            // `and(` with no space is a function token, not the keyword.
            {"(min-width:100px)and(max-width:900px)", "not all"},
        };
        for (const auto& c : cases) {
            const std::string got = ask(std::string("matchMedia('") + c.q + "').media");
            if (got != c.want) std::cerr << "matchMedia('" << c.q << "').media: " << got << "\n";
            assert(got == c.want);
        }
    }

    // ----------------------------------------------------------------
    // 2. A `<style>` element's `sheet.media`: `mediaText`, `length`,
    //    `item(i)` and the indexed read, over the same text. The element's
    //    own `media` attribute is the attribute, and stays as written.
    // ----------------------------------------------------------------
    {
        struct { const char* attr; const char* text; const char* items; } cases[] = {
            // `items` is what `length` says and `item(i)` answers, joined.
            {"screen", "screen", "screen"},
            {"SCREEN", "screen", "screen"},
            {"  screen  ", "screen", "screen"},
            {"print", "print", "print"},
            {"not all", "not all", "not all"},
            {"only screen", "only screen", "only screen"},
            {"screen and (min-width:100px)", "screen and (min-width: 100px)",
             "screen and (min-width: 100px)"},
            {"screen , print", "screen, print", "screen|print"},
            {"screen,,print", "screen, not all, print", "screen|not all|print"},
            {"", "", ""},
            {" ", "", ""},
            {",", "not all, not all", "not all|not all"},
            {"bogus", "bogus", "bogus"},
            {"not bogus", "not bogus", "not bogus"},
            {"screen or print", "not all", "not all"},
            {"screen screen", "not all", "not all"},
            {"(min-width: 100px)", "(min-width: 100px)", "(min-width: 100px)"},
            {"screen and (min-width: 100px", "screen and (min-width: 100px)",
             "screen and (min-width: 100px)"},
            {"((min-width:100px) and (max-width:900px)), PRINT",
             "((min-width: 100px) and (max-width: 900px)), print",
             "((min-width: 100px) and (max-width: 900px))|print"},
        };
        for (const auto& c : cases) {
            const std::string got = ask(std::string("(function(){var s=document.createElement('style');") +
                "s.setAttribute('media','" + c.attr + "');s.textContent='p{color:red}';" +
                "document.head.appendChild(s);var l=s.sheet.media,o=[];" +
                "for(var i=0;i<l.length;i++)o.push(l.item(i));" +
                "var r=[l.mediaText,o.join('|'),s.media].join('\\u0001');" +
                "document.head.removeChild(s);return r;})()");
            const std::string want = std::string(c.text) + "\u0001" + c.items + "\u0001" + c.attr;
            if (got != want) std::cerr << "style[media='" << c.attr << "']: " << got << "\n";
            assert(got == want);
        }
        // The list's own write reads back serialised, and the attribute it
        // was made from is still the attribute.
        const std::string got = ask("(function(){var s=document.createElement('style');"
            "s.setAttribute('media','SCREEN , (MIN-WIDTH:1px)');s.textContent='p{color:red}';"
            "document.head.appendChild(s);var l=s.sheet.media;l.mediaText='PRINT , (MIN-WIDTH:1px)';"
            "var r=[l.mediaText,l.length,s.getAttribute('media')].join('|');"
            "document.head.removeChild(s);return r;})()");
        if (got != "print, (min-width: 1px)|2|SCREEN , (MIN-WIDTH:1px)")
            std::cerr << "mediaText write: " << got << "\n";
        assert(got == "print, (min-width: 1px)|2|SCREEN , (MIN-WIDTH:1px)");
    }

    // ----------------------------------------------------------------
    // 3. A `@media` rule: its list, and the prelude its `cssText` writes.
    // ----------------------------------------------------------------
    {
        struct { const char* rule; const char* text; const char* prelude; } cases[] = {
            {"@media SCREEN and (MIN-WIDTH:100px) { p { color: red } }",
             "screen and (min-width: 100px)", "@media screen and (min-width: 100px) {"},
            {"@media screen or print { p { color: red } }", "not all", "@media not all {"},
            {"@media , { p { color: red } }", "not all, not all", "@media not all, not all {"},
            {"@media screen,,print { p { color: red } }", "screen, not all, print",
             "@media screen, not all, print {"},
        };
        for (const auto& c : cases) {
            const std::string got = ask(std::string("(function(){var s=document.createElement('style');") +
                "s.textContent='" + c.rule + "';document.head.appendChild(s);var r=s.sheet.cssRules[0];" +
                "var out=[r.media.mediaText,r.cssText.split('\\n')[0]].join('\\u0001');" +
                "document.head.removeChild(s);return out;})()");
            const std::string want = std::string(c.text) + "\u0001" + c.prelude;
            if (got != want) std::cerr << "rule " << c.rule << ": " << got << "\n";
            assert(got == want);
        }
    }

    // ----------------------------------------------------------------
    // 4. `appendMedium` and `deleteMedium`: a medium is one alternative, and
    //    a comma list is not a medium at all (Chromium appends nothing for
    //    one, and throws `NotFoundError` to delete one).
    // ----------------------------------------------------------------
    {
        struct { const char* medium; const char* after; } appends[] = {
            {"SCREEN", "screen"},
            {"print", "print"},
            {"(min-width:1px)", "(min-width: 1px)"},
            {"screen or print", "not all"},
            {"screen screen", "not all"},
            {"screen, print", ""},
        };
        for (const auto& c : appends) {
            const std::string got = ask(std::string("(function(){var s=document.createElement('style');") +
                "s.textContent='p{color:red}';document.head.appendChild(s);" +
                "s.sheet.media.appendMedium('" + c.medium + "');" +
                "var r=s.sheet.media.mediaText;document.head.removeChild(s);return r;})()");
            if (got != c.after) std::cerr << "appendMedium('" << c.medium << "'): " << got << "\n";
            assert(got == c.after);
        }
        struct { const char* medium; const char* after; } deletions[] = {
            {"screen", "print"},
            {"SCREEN", "print"},
        };
        for (const auto& c : deletions) {
            const std::string got = ask(std::string("(function(){var s=document.createElement('style');") +
                "s.setAttribute('media','SCREEN , print');s.textContent='p{color:red}';" +
                "document.head.appendChild(s);s.sheet.media.deleteMedium('" + c.medium + "');" +
                "var r=s.sheet.media.mediaText;document.head.removeChild(s);return r;})()");
            if (got != c.after) std::cerr << "deleteMedium('" << c.medium << "'): " << got << "\n";
            assert(got == c.after);
        }
        for (const char* medium : {"bogus", "not all", "screen, print"}) {
            const std::string got = ask(std::string("(function(){var s=document.createElement('style');") +
                "s.setAttribute('media','SCREEN , print');s.textContent='p{color:red}';" +
                "document.head.appendChild(s);var name='none';" +
                "try{s.sheet.media.deleteMedium('" + medium + "');}catch(e){name=e.name;}" +
                "document.head.removeChild(s);return name;})()");
            if (got != "NotFoundError") std::cerr << "deleteMedium('" << medium << "'): " << got << "\n";
            assert(got == "NotFoundError");
        }
    }
}
