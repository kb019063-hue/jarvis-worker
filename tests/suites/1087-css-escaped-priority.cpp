// Phase 1087: priority's identifier may contain escapes, while the bang and
// the identifier are still separate CSS tokens.
TEST(css_escaped_priority) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><div id='e'></div>");
    page.js.eval("var e=document.getElementById('e'), s=e.style");
    page.js.eval(R"JS(s.cssText='--x: abc !im\\70 ortant')JS");
    assert(page.js.eval("s.getPropertyValue('--x')").to_string() == "abc");
    assert(page.js.eval("s.getPropertyPriority('--x')").to_string() == "important");
    assert(page.js.eval("s.cssText").to_string() == "--x: abc !important;");
    page.js.eval(R"JS(s.cssText='--x: abc !\\69 mportant')JS");
    assert(page.js.eval("s.getPropertyPriority('--x')").to_string() == "important");
    page.js.eval(R"JS(s.cssText='--x: abc \\!im\\70 ortant')JS");
    assert(page.js.eval("s.getPropertyPriority('--x')").to_string().empty());
    page.js.eval(R"JS(s.cssText='--x: [abc !im\\70 ortant]')JS");
    assert(page.js.eval("s.getPropertyPriority('--x')").to_string().empty());
    page.js.eval(R"JS(s.cssText='--x: "abc !im\\70 ortant"')JS");
    assert(page.js.eval("s.getPropertyPriority('--x')").to_string().empty());
    page.js.eval(R"JS(s.cssText='--x: abc !im/**/\\70 ortant')JS");
    assert(page.js.eval("s.getPropertyPriority('--x')").to_string().empty());
    page.js.eval(R"JS(s.cssText='--x: abc !/**/im\\70 ortant')JS");
    assert(page.js.eval("s.getPropertyPriority('--x')").to_string() == "important");
    page.js.eval(R"JS(var st=document.createElement('style'); st.textContent='#e { color: red !\\69 mportant; color: blue; --x: abc !im\\70 ortant }'; document.head.appendChild(st))JS");
    assert(page.js.eval("st.sheet.cssRules[0].style.getPropertyPriority('--x')").to_string() == "important");
    assert(page.js.eval("getComputedStyle(e).color").to_string() == "rgb(255, 0, 0)");
}
