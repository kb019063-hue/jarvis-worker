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
}
