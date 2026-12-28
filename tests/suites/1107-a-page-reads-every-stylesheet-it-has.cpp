// Phase 1107, task 125 (`docs/tasks/990-the-engine-reads-at-most-256-stylesheets.md`):
// the engine read at most 256 stylesheets.
//
// `DocumentStyles::build_resolver` walked the document with a
// `kMaxTotalSheets = 256` counter and stopped at the 256th sheet, so a page
// with 300 `<style>` elements -- one rule each, `#h0 {height:50px}` to
// `#h299 {height:50px}` over `div {height:20px}` -- gave every `div` a height
// of 50px in Chromium 158 and the first 255 of them here: the 256th and those
// after it were 20px, in `getComputedStyle` as in the layout. The constant had
// stood since Phase 36, and no test named it. A page that tries one case per
// `<style>` element, as the landing session's pages of 10 and 11 December do,
// lost every case after its 255th to it.
//
// The count is now far above what any document has (2^20), and it is a count
// again rather than a byte budget because a byte budget was tried first and
// lost a case: a document whose *first* sheet is an 8 MiB comment starved its
// second, small sheet, where a count of 256 read both (measured by Junco's
// trial of this pull request's first head, 2 LOST of 8). What is worth
// bounding is the fetching -- an inline `<style>` is already in memory in the
// document -- and `StyleSheetCache::kMaxExternalFetches` bounds that.
//
// The script-facing cascade (`src/js/DomStyleBindings.cpp`) never had a count
// at all, which is why `getComputedStyle` and the layout agreed on the wrong
// answer here rather than disagreeing.
//
// The page is 300 sheets and one rule each, plus the last sheet's rule read
// twice: through `getComputedStyle` and through `getBoundingClientRect`, so
// that the two cascades are both held to it. The second half is the case the
// byte budget lost: a sheet of 8 MiB of comment, then a sheet of one rule.
TEST(a_page_reads_every_stylesheet_it_has) {
    using namespace litebird;
    const auto root = std::filesystem::temp_directory_path() /
                      ("litebird-1107-sheets-" + std::to_string(getpid()));
    std::filesystem::create_directories(root);
    {
        std::ofstream page(root / "sheets.html");
        page << "<!doctype html><html><head><style>div { height: 20px; width: 10px }</style>";
        for (int i = 0; i < 300; ++i) {
            page << "<style>#h" << i << " { height: 50px }</style>";
        }
        page << "</head><body>";
        for (int i = 0; i < 300; ++i) {
            page << "<div id=h" << i << ">x</div>";
        }
        page << "</body></html>";
    }
    ResourceLoader::set_origin_root_for_testing("http://1107-sheets.test", root.string());

    BrowserShell shell(800, 600);
    assert(shell.navigate_to("http://1107-sheets.test/sheets.html"));
    JsInterpreter& js = *shell.js_engine();

    // The 255th sheet is the last one the old counter read; the 256th is the
    // first it did not, and the 300th the last of the page.
    assert(js.eval("getComputedStyle(document.getElementById('h254')).height").to_string() == "50px");
    assert(js.eval("getComputedStyle(document.getElementById('h255')).height").to_string() == "50px");
    assert(js.eval("getComputedStyle(document.getElementById('h256')).height").to_string() == "50px");
    assert(js.eval("getComputedStyle(document.getElementById('h299')).height").to_string() == "50px");

    // The same answer out of the layout: the boxes are 50px tall, not 20px.
    assert(js.eval("String(document.getElementById('h256').getBoundingClientRect().height)").to_string() == "50");
    assert(js.eval("String(document.getElementById('h299').getBoundingClientRect().height)").to_string() == "50");

    // Every sheet of the page is in `document.styleSheets`, and the last one
    // is a sheet with a rule: an object model that stopped at 256 would answer
    // 256 here as the cascade did.
    assert(js.eval("document.styleSheets.length").to_string() == "301");
    assert(js.eval("document.styleSheets[300].cssRules.length").to_string() == "1");

    // A gigantic sheet before a small one does not starve it. This is the case
    // a document-wide byte budget lost: the comment is 8 MiB and one rule
    // follows it, so a bound summed over the document read the comment and
    // dropped the rule.
    {
        std::ofstream page(root / "big-then-small.html");
        page << "<!doctype html><html><head></head><body><div id=target>x</div></body></html>";
    }
    assert(shell.navigate_to("http://1107-sheets.test/big-then-small.html"));
    JsInterpreter& js2 = *shell.js_engine();
    js2.eval(R"JS(
        var target = document.getElementById('target');
        var big = document.createElement('style');
        var small = document.createElement('style');
        big.textContent = '/*' + 'x'.repeat(8 * 1024 * 1024) + '*/';
        small.textContent = '#target { color: rgb(7, 17, 27); width: 77px }';
        document.head.appendChild(big);
        document.head.appendChild(small);
    )JS");
    assert(js2.eval("getComputedStyle(target).width").to_string() == "77px");
    assert(js2.eval("String(target.getBoundingClientRect().width)").to_string() == "77");
    assert(js2.eval("getComputedStyle(target).color").to_string() == "rgb(7, 17, 27)");

    // A sheet a script has switched off, or whose rule it has deleted or
    // changed, is what the layout applies — not the text it was written with.
    // This is Lander's return of the 13 December watch: reading every sheet is
    // right, but the layout's cascade reads a style element's *text*, so a
    // sheet beyond the old 256 was the first place the disagreement showed.
    // `main` is wrong on the same lines inside the first 256, where it reads the
    // sheet and applies the text as written.
    struct Case {
        const char* what;
        const char* setup;      // JS run after the probe and its sheet exist
        const char* width;      // getComputedStyle(probe).width, as Chromium 158
        const char* box_width;  // offsetWidth, as Chromium 158
    };
    // Each runs on a fresh page whose probe's sheet is the 257th, so the old
    // count would have hidden it.
    const Case cases[] = {
        {"read, then disabled", "probe.offsetWidth; sheet.sheet.disabled = true;", "auto", "0"},
        {"disabled before any read", "sheet.sheet.disabled = true;", "auto", "0"},
        {"read, disabled, read, enabled again",
         "probe.offsetWidth; sheet.sheet.disabled = true; probe.offsetWidth; sheet.sheet.disabled = false;",
         "23px", "23"},
        {"read, then its rule deleted", "probe.offsetWidth; sheet.sheet.deleteRule(0);", "auto", "0"},
        {"read, then its text emptied", "probe.offsetWidth; sheet.textContent = '';", "auto", "0"},
        {"read, then removed", "probe.offsetWidth; sheet.remove();", "auto", "0"},
        {"read, then its media set to print", "probe.offsetWidth; sheet.media = 'print';", "auto", "0"},
        {"read, then its rule's width changed through the rule's style",
         "probe.offsetWidth; sheet.sheet.cssRules[0].style.width = '31px';", "31px", "31"},
        {"never written to", "probe.offsetWidth;", "23px", "23"},
    };
    const std::string page_script = std::string(
        "var probe = document.createElement('i'); probe.id = 'probe'; document.body.appendChild(probe);\n"
        "for (var i = 0; i < 256; i++) {\n"
        "  var s = document.createElement('style');\n"
        "  s.textContent = '#other' + i + ' { width: 7px }';\n"
        "  document.head.appendChild(s);\n"
        "}\n"
        "var sheet = document.createElement('style');\n"
        "sheet.textContent = '#probe { display: block; width: 23px; height: 1px }';\n"
        "document.head.appendChild(sheet);\n");
    for (const Case& c : cases) {
        assert(shell.navigate_to("http://1107-sheets.test/big-then-small.html"));
        JsInterpreter& js3 = *shell.js_engine();
        js3.eval(page_script + c.setup);
        assert(js3.eval("getComputedStyle(document.getElementById('probe')).width").to_string() == c.width);
        assert(js3.eval("String(document.getElementById('probe').offsetWidth)").to_string() == c.box_width);
    }

    // A write costs what it writes, not the sheet it is made in: the landing
    // session's return of 14 December. The whole sheet used to be written out
    // at every CSSOM write, so 2,000 `insertRule`s into one sheet took 7.8 s
    // against `main`'s 9 ms. Two thousand writes into a 2,000-rule sheet, then
    // one read of the layout, is a fraction of a second now -- and what the
    // read answers is still the sheet the script built.
    assert(shell.navigate_to("http://1107-sheets.test/big-then-small.html"));
    JsInterpreter& js4 = *shell.js_engine();
    const std::string wrote = js4.eval(R"JS(
        var host = document.createElement('div'); host.id = 'host';
        for (var i = 0; i < 500; i++) {
            var e = document.createElement('i'); e.id = 'w' + i; host.appendChild(e);
        }
        document.body.appendChild(host);
        var sheet = document.createElement('style');
        document.head.appendChild(sheet);
        for (var i = 0; i < 500; i++) {
            sheet.sheet.insertRule('#w' + (i % 500) + ' { display: block; width: ' + (i + 1) + 'px }', i);
        }
        sheet.sheet.insertRule('#w0 { color: rgb(1, 2, 3) }', 500);
        String(document.getElementById('w499').offsetWidth)
    )JS").to_string();
    // The last rule for w499 is the 500th, `width: 500px`... and the 501st rule
    // is about w0's colour: w499 keeps 500.
    assert(wrote == "500");
    assert(js4.eval("getComputedStyle(document.getElementById('w0')).color").to_string() == "rgb(1, 2, 3)");

    // The record of a written sheet ends when the browser's sheet does: the
    // element's children change (text set, a node added, a text node's data
    // written), the element leaves a document or enters one, its `innerHTML` is
    // written (the browser makes a new sheet from the new children), or its
    // `type` is written (a type that is not CSS makes the sheet cease to be, a
    // CSS type makes it again) -- and then both cascades read the element's
    // text as `main` does, until a script writes to the sheet again: the written
    // rules are gone from `getComputedStyle` as well as from the layout. This is
    // Lander's return of the 14 December watch (the `tx` page), of the 16
    // December watch, and of Virel's Chromium 158 trial of 22 December, which
    // found that after `innerHTML` is set to nothing, or after `type` is set to
    // `text/plain` and the element is removed and appended again, Chromium
    // answers `auto` for `getComputedStyle(probe).width` where the record that
    // outlived the sheet answered the written rule's width. The CSSOM sheet
    // object a script holds keeps the rules written to it -- `cssRules` reads
    // them -- but the cascades read the element's text. The one write the
    // browser does *not* end the record on is held here as well: the element's
    // own `disabled`, which delegates to the sheet's `disabled` flag (HTML
    // §4.2.6) and switches the sheet off and on while the record and its rules
    // stay -- and is not a content attribute at all, which the cases below the
    // lifetimes hold.
    struct LifetimeCase {
        const char* what;
        const char* write;   // JS run after the probe and its sheet exist
        const char* then;    // JS run after the write
        const char* width;   // getComputedStyle(probe).width, as Chromium 158
        const char* box_width;  // offsetWidth, as Chromium 158
    };
    // The sheet's own text gives the probe 23px; the write makes its rule 40px
    // (or, for the `sheet.disabled` write, leaves the text's 23px as the only
    // rule the record holds). Where the record ends, both cascades read the
    // element's text again (23px, or nothing -- `auto` and 0 -- when the text
    // is gone or the type is not CSS): the written rule is gone from
    // `getComputedStyle` too (Virel's Chromium 158 trial, 22 December).
    const LifetimeCase lifetimes[] = {
        {"textContent set to a rule of 60px",
         "sheet.sheet.insertRule('#probe { display: block; width: 40px }', 1);",
         "sheet.textContent = '#probe { display: block; width: 60px }';",
         "60px", "60"},
        {"a text node appended: a rule of 70px",
         "sheet.sheet.insertRule('#probe { display: block; width: 40px }', 1);",
         "sheet.appendChild(document.createTextNode(' #probe { width: 70px }'));",
         "70px", "70"},
        {"the text node's data set to a rule of 80px",
         "sheet.sheet.insertRule('#probe { display: block; width: 40px }', 1);",
         "sheet.firstChild.data = '#probe { display: block; width: 80px }';",
         "80px", "80"},
        {"removed and appended to the head again",
         "sheet.sheet.insertRule('#probe { display: block; width: 40px }', 1);",
         "sheet.remove(); document.head.appendChild(sheet);",
         "23px", "23"},
        {"appended to the body (moved)",
         "sheet.sheet.insertRule('#probe { display: block; width: 40px }', 1);",
         "document.body.appendChild(sheet);",
         "23px", "23"},
        {"innerHTML set to nothing",
         "sheet.sheet.insertRule('#probe { display: block; width: 40px }', 1);",
         "sheet.innerHTML = '';",
         "auto", "0"},
        {"the element's disabled = true, then false",
         "sheet.sheet.insertRule('#probe { display: block; width: 40px }', 1);",
         "sheet.disabled = true; sheet.disabled = false;",
         "40px", "40"},
        {"sheet.disabled = true, then the element's disabled = true, then false",
         "sheet.sheet.disabled = true;",
         "sheet.disabled = true; sheet.disabled = false;",
         "23px", "23"},
        {"type = text/plain, removed and appended again",
         "sheet.sheet.insertRule('#probe { display: block; width: 40px }', 1);",
         "sheet.type = 'text/plain'; sheet.remove(); document.head.appendChild(sheet);",
         "auto", "0"},
    };
    const std::string lifetime_script = std::string(
        "var probe = document.createElement('i'); probe.id = 'probe'; document.body.appendChild(probe);\n"
        "var sheet = document.createElement('style');\n"
        "sheet.textContent = '#probe { display: block; width: 23px; height: 1px }';\n"
        "document.head.appendChild(sheet);\n");
    for (const LifetimeCase& c : lifetimes) {
        assert(shell.navigate_to("http://1107-sheets.test/big-then-small.html"));
        JsInterpreter& js5 = *shell.js_engine();
        js5.eval(lifetime_script + c.write + c.then);
        { auto w = js5.eval("getComputedStyle(document.getElementById('probe')).width").to_string();
          auto b = js5.eval("String(document.getElementById('probe').offsetWidth)").to_string();
          if (w != c.width || b != c.box_width)
            fprintf(stderr, "LIFETIME FAIL: %s | gCS got %s want %s | offset got %s want %s\n", c.what, w.c_str(), c.width, b.c_str(), c.box_width);
          assert(w == c.width);
          assert(b == c.box_width); }
    }

    // `disabled` is not a content attribute of `<style>` (HTML §4.2.6): the
    // IDL property delegates to the associated sheet's disabled flag, so
    // `styleEl.disabled = true` switches the sheet off without leaving an
    // attribute behind, while `<style disabled>` and `setAttribute("disabled",
    // "")` leave the sheet applied -- in the document and in a ShadowRoot
    // alike. Virel's Chromium 158 trial of 22 December lost all three of these
    // to a content-attribute check in both cascades; this holds the mend.
    JsInterpreter& js6 = *shell.js_engine();
    assert(js6.eval(R"JS(
        var s = document.createElement('style');
        s.textContent = '#d { color: rgb(10, 20, 30) }';
        document.head.appendChild(s);
        var d = document.createElement('div'); d.id = 'd'; document.body.appendChild(d);
        var applied = getComputedStyle(d).color;
        var attr_before = s.hasAttribute('disabled');
        s.disabled = true;
        var after_idl = getComputedStyle(d).color;
        var attr_after_idl = s.hasAttribute('disabled');
        var idl_get = s.disabled;
        s.disabled = false;
        var after_idl_false = getComputedStyle(d).color;
        s.setAttribute('disabled', '');
        var after_attr = getComputedStyle(d).color;
        var host = document.createElement('div'); document.body.appendChild(host);
        var root = host.attachShadow({mode: 'open'});
        var s2 = document.createElement('style');
        s2.setAttribute('disabled', '');
        s2.textContent = '#sp { color: rgb(9, 8, 7) }';
        root.appendChild(s2);
        var sp = document.createElement('sp'); sp.id = 'sp'; root.appendChild(sp);
        var shadow = getComputedStyle(sp).color;
        [applied, attr_before, after_idl, attr_after_idl, idl_get, after_idl_false, after_attr, shadow].join('|')
    )JS").to_string() ==
        "rgb(10, 20, 30)|false|rgb(0, 0, 0)|false|true|rgb(10, 20, 30)|rgb(10, 20, 30)|rgb(9, 8, 7)");
}
