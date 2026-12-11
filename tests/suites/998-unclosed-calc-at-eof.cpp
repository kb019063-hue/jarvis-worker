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
    // A sign separated from its number is a delimiter, not a signed token.
    // The shared closed-calc parser is permissive; EOF recovery must not
    // introduce that acceptance through a new CSSOM or stylesheet door.
    value("s.setProperty('width','calc( + 1px')", "");
    value("s.setProperty('width','calc( - 1px')", "");
    value("s.setProperty('width','calc(( + 1px')", "");
    value("s.setProperty('width','calc(1px + - 2px')", "");
    value("s.setProperty('width','calc(1px * + 2')", "");
    value("s.setProperty('width','calc(+1px')", "calc(1px)");
    value("s.setProperty('width','calc(1px + +2px')", "calc(3px)");
    // The existing variable-substitution path already accepted a calc whose
    // final ')' closes var(), even when calc itself reaches EOF.
    value("s.setProperty('width','calc(1px + var(--x, 2px)')", "calc(1px + var(--x, 2px)");
    value("s.cssText='width: calc(1px + var(--x, 2px)'", "calc(1px + var(--x, 2px)");
    value("s.setProperty('width','calc(var(--x, [a])')", "calc(var(--x, [a])");
    value(R"JS(s.setProperty('width','calc(1px + var(--x, \\32 px)'))JS", "calc(1px + var(--x, \\32 px)");
    value("s.setProperty('width','calc(1px; color:red')", "");
    value("s.setProperty('width','calc(1px + 2quux')", "");
    // Do not join tokens across comments or decode an escaped parenthesis
    // into an actual block before deciding whether recovery is valid.
    value("s.cssText='width: calc(1/**/px'", "");
    // A colon in a comment before the separator is not the separator.
    value("s.cssText='width/*:*/: calc(1/**/px'", "");
    value("s.cssText='/*:*/width: calc(1/**/px'", "");
    value("s.cssText='width/*:*/: calc(1px'", "calc(1px)");
    value("s.setProperty('width','calc(1px + \\\\28 2px')", "");
    value("s.cssText='width: calc(1px + \\\\28 2px'", "");
    // Escaping the function name must not make escaped argument tokens into
    // operators during the decision whether this is an EOF calculation.
    value(R"JS(s.setProperty('width','c\\61 lc(1px + \\2b 2px'))JS", "");
    value(R"JS(s.cssText='width: c\\61 lc(1px + \\2b 2px')JS", "");
    value("s.setProperty('width','calc(1px /* unfinished')", "calc(1px)");
    // Invalid writes cannot remove or overwrite the previous declaration.
    page.js.eval("s.width='10px'; s.setProperty('width','calc(1px +')");
    assert(page.js.eval("s.width").to_string() == "10px");
    page.js.eval("s.setProperty('width','calc( + 1px')");
    assert(page.js.eval("s.width").to_string() == "10px");
    page.js.eval("s.cssText='margin-left: calc( + 1px'");
    assert(page.js.eval("s.getPropertyValue('margin-left')").to_string().empty());
    page.js.eval("s.setProperty('margin-left','calc(1px')");
    assert(page.js.eval("s.getPropertyValue('margin-left')").to_string() == "calc(1px)");
    page.js.eval("s.setProperty('width','calc(1px', 'important')");
    assert(page.js.eval("s.getPropertyPriority('width')").to_string() == "important");

    // Recovery shares declaration parsing with Phase 993's source-preserving
    // custom values and Phase 996's two-axis radius shorthand.
    page.js.eval(R"JS(s.cssText='--proof: r\\65 d; border-radius: 50% / 25%; width: calc(1px')JS");
    assert(page.js.eval("s.getPropertyValue('--proof')").to_string() == "r\\65 d");
    assert(page.js.eval("s.borderRadius").to_string() == "50% / 25%");
    assert(page.js.eval("s.width").to_string() == "calc(1px)");
    page.js.eval(R"JS(s.cssText='width\\: calc(1px')JS");
    assert(page.js.eval("s.width").to_string().empty());

    // A rule's '}' inside calc is not EOF and must not close the function.
    page.js.eval("e.removeAttribute('style'); var st=document.createElement('style'); document.head.appendChild(st)");
    page.js.eval("st.textContent='#e { margin-left: calc(1px + 2px } #u { color: red }'");
    assert(page.js.eval("st.sheet.cssRules.length").to_string() == "1");
    assert(page.js.eval("st.sheet.cssRules[0].style.marginLeft").to_string().empty());
    assert(page.js.eval("getComputedStyle(e).marginLeft").to_string() == "0px");
    page.js.eval("st.textContent='#e { width: calc(1px + 2px }'");
    assert(page.js.eval("st.sheet.cssRules[0].style.width").to_string().empty());
    page.js.eval("st.textContent='#e { margin-left: calc(1px + 2px'");
    assert(page.js.eval("st.sheet.cssRules[0].style.marginLeft").to_string() == "calc(3px)");
    // Raw source at rule EOF must not join comment-separated tokens in other
    // declarations, including the property name.
    page.js.eval("st.textContent='#e { margin: 1px/**/2px'");
    assert(page.js.eval("st.sheet.cssRules[0].style.margin").to_string() == "1px 2px");
    page.js.eval("st.textContent='#e { width: 1/**/px'");
    assert(page.js.eval("st.sheet.cssRules[0].style.width").to_string().empty());
    page.js.eval("st.textContent='#e { margin: calc(1px +/**/2px'");
    assert(page.js.eval("st.sheet.cssRules[0].style.margin").to_string().empty());
    page.js.eval("st.textContent='#e { margin: 1px calc(1px +/**/2px'");
    assert(page.js.eval("st.sheet.cssRules[0].style.margin").to_string().empty());
    page.js.eval("st.textContent='#e { wid/**/th: 5px'");
    assert(page.js.eval("st.sheet.cssRules[0].style.width").to_string().empty());
    page.js.eval(R"JS(st.textContent='#e { --x: a\\(b !important')JS");
    assert(page.js.eval("st.sheet.cssRules[0].style.getPropertyPriority('--x')").to_string() == "important");
    page.js.eval(R"JS(s.cssText='--x: a\\(b !important')JS");
    assert(page.js.eval("s.getPropertyPriority('--x')").to_string() == "important");
    // Adoption must not reparse decoded CSSOM text as an open function and
    // accidentally swallow a following rule.
    page.js.eval(R"JS(var u=document.createElement('div'); u.id='u'; document.body.appendChild(u); var sh=new CSSStyleSheet(); sh.replaceSync('#e { font-family: a\\(b !important } #u { color: rgb(9,9,9) }'); document.adoptedStyleSheets=[sh])JS");
    assert(page.js.eval("getComputedStyle(u).color").to_string() == "rgb(9, 9, 9)");
    page.js.eval("document.adoptedStyleSheets=[]; u.remove()");
    page.js.eval("st.textContent='#e { margin-left: calc( + 1px'");
    assert(page.js.eval("st.sheet.cssRules[0].style.marginLeft").to_string().empty());
    page.js.eval("st.textContent='#e { margin-left: calc(1px + var(--x, 2px)'");
    assert(page.js.eval("st.sheet.cssRules[0].style.marginLeft").to_string() == "calc(1px + var(--x, 2px)");
    // `!important` inside the open calc is not a priority token. Even if a
    // deferred var is later substituted, that new text is not a fresh EOF
    // input and must not be made into a valid length by this recovery.
    page.js.eval("st.remove(); st=document.createElement('style'); document.head.appendChild(st); e.style.setProperty('--u','8px'); st.sheet.insertRule('#e { margin-left: calc(var(--u) !important')");
    const std::string deferred = page.js.eval("getComputedStyle(e).marginLeft").to_string();
    // Older main echoes the unresolved var(); newer main computes its initial
    // value. Neither may re-recover a substituted calc as a new 8px value.
    assert(deferred == "0px" || deferred == "calc(var(--u)");
    page.js.eval("st.remove(); st=document.createElement('style'); document.head.appendChild(st)");
    page.js.eval("st.textContent='#e { margin-left: calc(1px +/**/2px'");
    assert(page.js.eval("st.sheet.cssRules[0].style.marginLeft").to_string().empty());
    page.js.eval("st.textContent=''; st.sheet.insertRule('#e { width: calc(1px + 2px }')");
    assert(page.js.eval("st.sheet.cssRules[0].style.width").to_string().empty());
    // The function may close later; the stray brace remains an invalid calc
    // token, and unrelated declarations and following rules must survive.
    // Use a fresh sheet after insertRule: replacing its source after a CSSOM
    // insertion has a separate, pre-existing rule synchronization issue.
    page.js.eval("st.remove(); st=document.createElement('style'); document.head.appendChild(st)");
    page.js.eval("st.textContent='#e { color: red; height: calc(1px + 2px } ); top: 7px } #u { color: red }'");
    assert(page.js.eval("st.sheet.cssRules.length").to_string() == "2");
    assert(page.js.eval("st.sheet.cssRules[0].style.height").to_string().empty());
    assert(page.js.eval("st.sheet.cssRules[0].style.color").to_string() == "red");
    assert(page.js.eval("st.sheet.cssRules[0].style.top").to_string() == "7px");
    page.js.eval("st.textContent='#e { padding-left: calc(1px + 2px } ) }'");
    assert(page.js.eval("st.sheet.cssRules[0].style.paddingLeft").to_string().empty());
    // Escapes can form the function name without making escaped punctuation
    // into a delimiter. This must take the same invalid-value path.
    page.js.eval(R"JS(st.textContent='#e { width: c\\61 lc(1px + 2px } ) } #u { color: red }')JS");
    assert(page.js.eval("st.sheet.cssRules.length").to_string() == "2");
    assert(page.js.eval("st.sheet.cssRules[0].style.width").to_string().empty());
    page.js.eval("st.textContent='#e { --x: calc(1px + {2px}) }'");
    assert(!page.js.eval("st.sheet.cssRules[0].style.getPropertyValue('--x')").to_string().empty());
}
