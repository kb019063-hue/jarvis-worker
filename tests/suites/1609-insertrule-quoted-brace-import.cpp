// Phase 1609, finding 1609: `insertRule` refused a valid `@import` whose
// quoted URL holds a brace. The statement check looked for a `{` anywhere in
// the text, so `@import url("data:text/css,p{color:red}");` was sent down the
// block path and threw `SyntaxError`, where Chromium 158 inserts it. A brace
// inside quotes opens no block, and only one outside them does.
//
// Task 853 (row 19) says Chromium 158 inserts the braced data URL; the
// engine's answer for the two forms below was read from this build.
TEST(insertrule_reads_an_import_whose_quoted_url_holds_a_brace) {
    using namespace litebird;

    TestPage page;
    page.load("<!doctype html><style id=s></style><p>x</p>");
    // Each insertion answers its own rule's text, or the error it throws.
    auto insert = [&](const char* text) {
        return page.js.eval(
            "(function(){ try {"
            " const sheet = document.getElementById('s').sheet;"
            " sheet.insertRule(" + std::string(text) + ", 0);"
            " return 'ok ' + sheet.cssRules.length;"
            "} catch (e) { return 'threw ' + e.name; } })()").to_string();
    };
    // The quoted URL holds the brace: the import is inserted at the front.
    assert(insert("'@import url(\"data:text/css,p{color:red}\");'") == "ok 1");
    assert(insert("'@import \"data:text/css,p{color:red}\";'") == "ok 2");
}
