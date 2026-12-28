// Phase 1230, finding 1230: a document's stylesheets were read only to the
// 256th. `DocumentStyles::build_resolver` (`src/css/DocumentStyles.cpp`)
// stopped its walk of the document at `kMaxTotalSheets = 256`, so a page of
// 300 `<style>` elements had no rule, and no generated box, after its 255th:
// `#h0 {height:50px}` to `#h299 {height:50px}` over `div {height:20px}` gave
// every `div` 50px in Chromium 158 and the first 255 of them here, the rest
// 20px. The script-facing cascade never had the bound, so the two cascades
// disagreed about a page of this shape.
//
// A document may have any number of stylesheets, and the walk reads them all.
// The oracle is Chromium 158.0.0 (`build/reference`), measured on 19 December
// 2026: the row's page answers 50 for every one of the 300.
TEST(a_document_reads_all_its_stylesheets) {
    using namespace litebird;

    // The row's page: one sheet of `div{height:20px}` and then 300 sheets,
    // `#hN{height:50px}`. The id selector wins over the type selector, so
    // every box is 50px high, the first 255 of them and the rest alike.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        std::string sheets = "<style>div{height:20px}</style>";
        std::string body;
        for (int i = 0; i < 300; ++i) {
            sheets += "<style>#h" + std::to_string(i) + "{height:50px}</style>";
            body += "<div id='h" + std::to_string(i) + "'></div>";
        }
        js.load_page("<!doctype html><html><head>" + sheets + "</head><body>" + body + "</body></html>");
        js.notify_document_loaded();
        // The object model was never bounded: the cascade is what was.
        assert(js.eval("document.styleSheets.length").to_string() == "301");
        const int ids[] = {0, 1, 254, 255, 256, 257, 299};
        for (int id : ids) {
            const std::string n = std::to_string(id);
            assert(js.eval("document.getElementById('h" + n + "').offsetHeight").to_string() == "50");
            assert(js.eval("getComputedStyle(document.getElementById('h" + n + "')).height").to_string() == "50px");
        }
    }

    // The boundary the constant drew: a page of exactly 256 sheets and one of
    // 257. The 256th sheet (index 255) is the last the old walk read; the 257th
    // (index 256) is the first it dropped.
    {
        auto height_of = [&](int sheets, int id) {
            TestPage page(TestPage::WithUrl{});
            JsInterpreter& js = page.js;
            std::string head = "<style>div{height:20px}</style>";
            std::string body;
            for (int i = 0; i < sheets; ++i) {
                head += "<style>#h" + std::to_string(i) + "{height:50px}</style>";
                body += "<div id='h" + std::to_string(i) + "'></div>";
            }
            js.load_page("<!doctype html><html><head>" + head + "</head><body>" + body + "</body></html>");
            js.notify_document_loaded();
            return js.eval("document.getElementById('h" + std::to_string(id) + "').offsetHeight").to_string();
        };
        // 256 sheets: `div` and `#h0..#h254`. The last of them is read.
        assert(height_of(256, 254) == "50");
        // 257 sheets: `#h255` is the 257th, and it is read too.
        assert(height_of(257, 255) == "50");
        // A page of one sheet alone: the control.
        assert(height_of(1, 0) == "50");
    }

    // What a script adopted is read after the document's own sheets, and the
    // document's sheets are no longer a budget it can exhaust: 300 `<style>`
    // elements and then an adopted sheet, which wins over all of them.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        std::string sheets;
        std::string body;
        for (int i = 0; i < 300; ++i) {
            sheets += "<style>#h" + std::to_string(i) + "{height:50px}</style>";
            body += "<div id='h" + std::to_string(i) + "'></div>";
        }
        body += "<div id='z'></div>";
        js.load_page("<!doctype html><html><head>" + sheets + "</head><body>" + body +
                     "<script>var s=new CSSStyleSheet();s.replaceSync('#z{height:70px}');"
                     "document.adoptedStyleSheets=[s];</script></body></html>");
        js.notify_document_loaded();
        assert(js.eval("document.getElementById('z').offsetHeight").to_string() == "70");
        assert(js.eval("getComputedStyle(document.getElementById('z')).height").to_string() == "70px");
        // The document's own last sheet is read as well, and the adopted sheet
        // is after it, so a rule of the document's still answers.
        assert(js.eval("document.getElementById('h299').offsetHeight").to_string() == "50");
    }

    // The two cascades agree: the computed reader and the painted box answer
    // the same height for a box whose rule is the document's 300th sheet.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        std::string sheets;
        std::string body;
        for (int i = 0; i < 300; ++i) {
            sheets += "<style>#h" + std::to_string(i) + "{height:50px}</style>";
            body += "<div id='h" + std::to_string(i) + "'></div>";
        }
        js.load_page("<!doctype html><html><head>" + sheets + "</head><body>" + body + "</body></html>");
        js.notify_document_loaded();
        for (int id : {0, 255, 299}) {
            const std::string n = std::to_string(id);
            const std::string computed =
                js.eval("getComputedStyle(document.getElementById('h" + n + "')).height").to_string();
            const std::string painted =
                js.eval("String(document.getElementById('h" + n + "').getBoundingClientRect().height)").to_string();
            assert(computed == "50px");
            assert(painted == "50");
        }
    }
}
