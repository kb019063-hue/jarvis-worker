// Phase 1179: an `@import` is a stylesheet the page can read.
//
// Until this phase the import rule was a rule and nothing more: its rules were
// never fetched, so a `<style>` element's `@import` reached neither
// `getComputedStyle` nor `CSSImportRule.styleSheet`, `document.styleSheets`
// listed no `<link rel="stylesheet">`, and `link.sheet` answered `null`.
//
// Every string here is Chromium 158's, asked over http at
// `page.html`, `p2.html`, `p5.html` and `p7.html` of the phase (39 + 23 + 9
// lines, and the link questions), on `main` and with the change: main differs
// on 36 of 62 lines, this head on one (a failed import's sheet is opaque in
// the browser, which this engine has no origin check for) and loses none.
//
// The pages here import `data:` URLs so that the suite reads bytes it owns:
// the document is `https://example.test/`, which has no network behind it.
// The inner imports are double-encoded on purpose, so that the decoded text of
// the outer sheet holds `%7B` and not `{` — a `{` inside a quoted URL ends the
// prelude for this engine's parser (written down in task 853's "Still open"),
// and that limit is not what this suite is about.
TEST(an_import_is_a_stylesheet_the_page_can_read) {
    using namespace litebird;
    TestPage page;
    page.load(
        "<!doctype html><html><head>"
        // 1. an inline sheet that imports a sheet.
        "<style id=s1>@import url(\"data:text/css,p%7Bcolor%3Argb%2811%2C12%2C13%29%7D\");</style>"
        // 2. a linked sheet that imports another, and has a rule of its own.
        "<link id=l1 rel=stylesheet href=\"data:text/css,%40import%20%22data%3Atext%2Fcss%2Cp%257Bbackground-"
        "color%253Argb%252831%252C32%252C33%2529%257D%22%3B%20p%7Bborder-left-color%3Argb%2821%2C22%2C23%"
        "29%3Bborder-left-style%3Asolid%7D\">"
        // 3. an import whose media list does not match: a sheet with rules,
        //    out of the cascade.
        "<style id=s2>@import url(\"data:text/css,p%7Bcolor%3Argb%2841%2C42%2C43%29%7D\") print;</style>"
        // 4. an import that cannot load: a sheet with no rules, not `null`.
        "<style id=s3>@import url(\"nope.css\");</style>"
        // 5. an import of a sheet that imports another.
        "<style id=s4>@import url(\"data:text/css,%40import%20%22data%3Atext%2Fcss%2Cp%257Boutline-color%253A"
        "rgb%252855%252C56%252C57%2529%257D%22%3B%20p%7Bword-spacing%3A4px%7D\");</style>"
        // 6. links that are no sheet at all: an icon, one with nothing to
        //    read, and a disabled one.
        "<link id=l3 rel=icon href=\"data:text/css,p%7Bcolor%3Argb%2841%2C42%2C43%29%7D\">"
        "<link id=l4 rel=stylesheet>"
        "<link id=l5 rel=stylesheet disabled href=\"data:text/css,p%7Bcolor%3Argb%2841%2C42%2C43%29%7D\">"
        "</head><body><p id=p>x</p></body></html>");
    JsInterpreter& js = page.js;
    js.eval("function att(f) { try { var v = f(); return v === undefined ? 'undefined' :"
            " (v === null ? 'null' : String(v)); } catch (e) { return 'threw ' + e.name; } }"
            "var p = document.getElementById('p');"
            "function cs(k) { return att(function () { return getComputedStyle(p)[k]; }); }"
            "function sheetOf(id) { return document.getElementById(id).sheet; }"
            "function ruleOf(id) { return sheetOf(id).cssRules[0]; }"
            "function subOf(id) { return ruleOf(id).styleSheet; }");
    auto read = [&](const char* expression) { return js.eval(expression).to_string(); };

    // ---- the cascade reads an import ------------------------------------
    // A `<style>` element's import used to reach nothing: these two were black
    // on main, which is the fault the phase is for.
    assert(read("cs('color')") == "rgb(11, 12, 13)");
    assert(read("cs('backgroundColor')") == "rgb(31, 32, 33)");
    assert(read("cs('borderLeftColor')") == "rgb(21, 22, 23)");
    assert(read("cs('outlineColor')") == "rgb(55, 56, 57)");
    assert(read("cs('wordSpacing')") == "4px");
    // A `print` import's rules are a sheet, and not a rule of this cascade.
    assert(read("cs('color')") == "rgb(11, 12, 13)");

    // ---- the rule's sheet ------------------------------------------------
    assert(read("ruleOf('s1').type") == "3");
    assert(read("att(function () { return subOf('s1') === null ? 'null' : 'sheet'; })") == "sheet");
    assert(read("subOf('s1').cssRules.length") == "1");
    assert(read("subOf('s1').cssRules[0].cssText") == "p { color: rgb(11, 12, 13); }");
    assert(read("att(function () { return subOf('s1').ownerRule === ruleOf('s1'); })") == "true");
    assert(read("att(function () { return subOf('s1').parentStyleSheet === sheetOf('s1'); })") == "true");
    // An imported sheet is no element's: `ownerNode` is `null` for one.
    assert(read("att(function () { return subOf('s1').ownerNode; })") == "null");
    // `href` of the sheet is the URL the rule names, as written.
    assert(read("subOf('s1').href") == "data:text/css,p%7Bcolor%3Argb%2811%2C12%2C13%29%7D");

    // ---- an import of an import -----------------------------------------
    assert(read("subOf('s4').cssRules.length") == "2");
    assert(read("subOf('s4').cssRules[0].constructor.name") == "CSSImportRule");
    assert(read("att(function () { return subOf('s4').cssRules[0].styleSheet.cssRules.length; })") == "1");
    assert(read("att(function () { return subOf('s4').cssRules[0].styleSheet.cssRules[0].cssText; })") ==
           "p { outline-color: rgb(55, 56, 57); }");

    // ---- an import that did not load ------------------------------------
    // The browser hands back a sheet, not `null`, and it holds no rules.
    assert(read("att(function () { return subOf('s3') === null ? 'null' : 'sheet'; })") == "sheet");
    assert(read("subOf('s3').cssRules.length") == "0");

    // ---- the media list of the import itself ----------------------------
    assert(read("ruleOf('s2').media.mediaText") == "print");
    assert(read("subOf('s2').cssRules.length") == "1");

    // ---- a linked sheet is a sheet `document.styleSheets` holds ---------
    // Six elements are in this page and five are sheets: the icon link, the
    // one with no `href` and the disabled one are not (Chromium 158 lists the
    // five).
    assert(read("document.styleSheets.length") == "5");
    assert(read("att(function () { return Array.prototype.map.call(document.styleSheets,"
                " function (s) { return s.ownerNode.id; }).join(','); })") == "s1,l1,s2,s3,s4");
    assert(read("att(function () { return document.styleSheets[1] === sheetOf('l1'); })") == "true");
    assert(read("att(function () { return sheetOf('l3') === null ? 'null' : 'sheet'; })") == "null");
    assert(read("att(function () { return sheetOf('l4') === null ? 'null' : 'sheet'; })") == "null");
    assert(read("att(function () { return sheetOf('l5') === null ? 'null' : 'sheet'; })") == "null");
    // The linked sheet's `href` is the address it was loaded from, and its own
    // `@import` is a rule of it, with the sheet behind that rule.
    assert(read("att(function () { return sheetOf('l1').href ==="
                " 'data:text/css,%40import%20%22data%3Atext%2Fcss%2Cp%257Bbackground-"
                "color%253Argb%252831%252C32%252C33%2529%257D%22%3B%20p%7Bborder-left-color%3Argb%2821%2C22%2C23%"
                "29%3Bborder-left-style%3Asolid%7D'; })") == "true");
    assert(read("sheetOf('l1').cssRules.length") == "2");
    assert(read("sheetOf('l1').cssRules[0].type") == "3");
    assert(read("att(function () { return sheetOf('l1').cssRules[0].styleSheet.cssRules.length; })") == "1");

    // ---- an edit through the imported sheet is an edit of the cascade ---
    assert(read("var kept = subOf('s1');") == "undefined");
    assert(read("att(function () { var imp = subOf('s1');"
                "  imp.insertRule('p { color: rgb(91, 92, 93); }', imp.cssRules.length);"
                "  return imp.cssRules.length + ' ' + getComputedStyle(p).color; })") ==
           "2 rgb(91, 92, 93)");
    assert(read("att(function () { var imp = subOf('s1'); imp.deleteRule(1);"
                "  return imp.cssRules.length + ' ' + getComputedStyle(p).color; })") ==
           "1 rgb(11, 12, 13)");
    // And deleting the import rule takes the whole sheet out of the cascade —
    // while the sheet a script held is still the sheet it was: a rule that
    // leaves its sheet does not take what it loaded with it.
    assert(read("att(function () { sheetOf('s1').deleteRule(0);"
                "  return sheetOf('s1').cssRules.length + ' ' + getComputedStyle(p).color; })") ==
           "0 rgb(0, 0, 0)");
    assert(read("att(function () { return kept === null ? 'null' : kept.cssRules.length; })") == "1");
    assert(read("kept.cssRules[0].cssText") == "p { color: rgb(11, 12, 13); }");
}
