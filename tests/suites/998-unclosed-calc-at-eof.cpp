// Phase 998: CSS Syntax consumes open functions and blocks at EOF. The
// answers below were measured in jsdom 31 and Chromium 158.
TEST(unclosed_calc_at_eof) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><div id='e'></div>");
    page.js.eval("var e=document.getElementById('e'); var s=e.style");
    auto value = [&](const char* script, const char* expected) {
        page.js.eval("s.cssText=''");
        page.js.eval(script);
        assert(page.js.eval("s.getPropertyValue('width')").to_string() == expected);
    };
    value("s.setProperty('width','calc(1px')", "calc(1px)");
    assert(page.js.eval("s.cssText").to_string() == "width: calc(1px);");
    value("s.width='calc(1px + 2px'", "calc(3px)");
    value("s.setProperty('width','calc(1px + 2em')", "calc(2em + 1px)");
    value("s.cssText='width: calc(100% - 2px'", "calc(100% - 2px)");
    value("s.setProperty('width','calc(calc(1px')", "calc(1px)");
    value("s.setProperty('width','calc(calc(1px)')", "calc(1px)");
    value("s.setProperty('width','calc((1px')", "calc(1px)");
    value("s.setProperty('width','calc(1px /* comment */')", "calc(1px)");
    value("s.cssText='width: calc(1px + 2px !important'", "");
    value("s.setProperty('width','calc(1px +')", "");
    value("s.setProperty('width','calc(')", "");
    value("s.setProperty('width','calc(banana')", "");
    value("s.setProperty('width','calc(5')", "");
    value("s.setProperty('width','calc(1px + 1')", "");
    value("s.setProperty('width','calc(1px; color:red')", "");
    value("s.setProperty('width','calc(1px + 2quux')", "");
    // Do not join tokens across comments or decode an escaped parenthesis
    // into an actual block before deciding whether recovery is valid.
    value("s.cssText='width: calc(1/**/px'", "");
    value("s.setProperty('width','calc(1px + \\\\28 2px')", "");
    value("s.cssText='width: calc(1px + \\\\28 2px'", "");
    value("s.setProperty('width','calc(1px /* unfinished')", "calc(1px)");
    // Invalid writes cannot remove or overwrite the previous declaration.
    page.js.eval("s.width='10px'; s.setProperty('width','calc(1px +')");
    assert(page.js.eval("s.width").to_string() == "10px");
    page.js.eval("s.setProperty('margin-left','calc(1px')");
    assert(page.js.eval("s.getPropertyValue('margin-left')").to_string() == "calc(1px)");
    page.js.eval("s.setProperty('width','calc(1px', 'important')");
    assert(page.js.eval("s.getPropertyPriority('width')").to_string() == "important");
}
