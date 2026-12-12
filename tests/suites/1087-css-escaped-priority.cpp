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
    page.js.eval(R"JS(s.cssText='--x: abc !important !im\\70 ortant')JS");
    assert(page.js.eval("s.getPropertyPriority('--x')").to_string().empty());
    page.js.eval("s.cssText=''");
    page.js.eval(R"JS(var st=document.createElement('style'); st.textContent='#e { --x: abc !im\\70 ortant; --x: other }'; document.head.appendChild(st))JS");
    assert(page.js.eval("st.sheet.cssRules[0].style.getPropertyPriority('--x')").to_string() == "important");
    assert(page.js.eval("getComputedStyle(e).getPropertyValue('--x')").to_string() == "abc");

    // A backslash before a line break outside a string is not an escape.
    // Invalid writes leave the old declaration intact, through each door.
    page.js.eval("st.remove(); var bad='n'+String.fromCharCode(92,10)+'one'; s.cssText=''; s.setProperty('counter-reset',bad)");
    assert(page.js.eval("s.getPropertyValue('counter-reset')").to_string().empty());
    page.js.eval("s.cssText='counter-reset: '+bad");
    assert(page.js.eval("s.getPropertyValue('counter-reset')").to_string().empty());
    page.js.eval("e.setAttribute('style','counter-reset: '+bad)");
    assert(page.js.eval("getComputedStyle(e).counterReset").to_string() == "none");
    page.js.eval("e.removeAttribute('style'); st=document.createElement('style'); st.textContent='#e { counter-reset: '+bad+' }'; document.head.appendChild(st)");
    assert(page.js.eval("st.sheet.cssRules[0].style.counterReset").to_string().empty());
    assert(page.js.eval("getComputedStyle(e).counterReset").to_string() == "none");
    page.js.eval("st.remove(); s.backgroundImage='none'; s.backgroundImage='none'+String.fromCharCode(92)");
    assert(page.js.eval("s.backgroundImage").to_string() == "none");
    page.js.eval("s.cssText=''; st=document.createElement('style'); st.textContent='#e { background-image: none'+String.fromCharCode(92)+' }'; document.head.appendChild(st)");
    assert(page.js.eval("st.sheet.cssRules[0].style.backgroundImage").to_string().empty());
    assert(page.js.eval("getComputedStyle(e).backgroundImage").to_string() == "none");
    page.js.eval("st.remove()");
    // The four names in the original finding, via both declaration doors.
    page.js.eval("var cases=[['animation-name','n','one','animationName','none'],['counter-reset','n','one','counterReset','none'],['transition-property','a','ll','transitionProperty','all'],['background-image','n','one','backgroundImage','none']]");
    for (int i = 0; i < 4; ++i) {
        const auto n = std::to_string(i);
        page.js.eval("var c=cases[" + n + "]; e.setAttribute('style',c[0]+': '+c[1]+String.fromCharCode(92,10)+c[2])");
        assert(page.js.eval("e.style.getPropertyValue(c[0])").to_string().empty());
        assert(page.js.eval("getComputedStyle(e)[c[3]]").to_string() == (i == 2 ? "all" : "none"));
        page.js.eval("e.removeAttribute('style'); st=document.createElement('style'); st.textContent='#e { '+c[0]+': '+c[1]+String.fromCharCode(92,10)+c[2]+' }'; document.head.appendChild(st)");
        assert(page.js.eval("st.sheet.cssRules[0].style.getPropertyValue(c[0])").to_string().empty());
        assert(page.js.eval("getComputedStyle(e)[c[3]]").to_string() == (i == 2 ? "all" : "none"));
        page.js.eval("st.remove()");
    }
    // A custom property's token stream and a var() fallback are not an
    // ordinary property's grammar; neither is rejected by this narrow check.
    page.js.eval("s.setProperty('--x',bad); s.setProperty('counter-reset','var(--u, '+bad+')')");
    assert(!page.js.eval("s.getPropertyValue('--x')").to_string().empty());
    assert(!page.js.eval("s.getPropertyValue('counter-reset')").to_string().empty());
}
