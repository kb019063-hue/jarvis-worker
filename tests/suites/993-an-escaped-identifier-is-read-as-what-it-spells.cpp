// Phase 993, finding 993: an escape that is written where an identifier starts,
// a backslash that ends a value, a name with a colon or a newline in it, and a
// custom property's value, are read as CSS Syntax 3 §4.3.7 and §4.3.8 read them.
//
// Phase 944 decoded every escape in a declaration. Chromium 158 answers eight
// declarations of task 957 differently, and the answers are these: `width: \31 px`
// is an identifier (`1px`), not a length, so the declaration is dropped;
// `animation-name: \31 23` keeps its escape, the identifier that begins with a
// digit; `--x: r\65 d` and a `setProperty` of a custom property keep their source;
// a value that ends in a backslash, a name with an escaped colon, and a name with
// an escaped newline are invalid and are dropped.
TEST(an_escaped_identifier_is_read_as_what_it_spells) {
    using namespace litebird;

    TestPage page;
    page.load("<!DOCTYPE html><body><div id=\"t\"></div></body>");
    const std::string result = page.js.eval(R"JS(
        (function () {
            var out = [];
            var d = document.getElementById('t');
            function style(text) {
                d.setAttribute('style', text);
                return d.style.cssText;
            }
            // A style attribute: each of the eight, as Chromium 158 reads it.
            out.push(style('width: \\31 px'));            // dropped: an identifier, not a length
            out.push(style('animation-name: \\31 23'));   // the escape stays
            out.push(style('--x: r\\65 d'));              // a custom value keeps its source
            out.push(style('color: red\\'));              // a value that ends in a backslash
            out.push(style('color\\: red'));              // an escaped colon is part of the name
            out.push(style('co\\\nlor: red'));            // an escaped newline is not an escape
            // setProperty: the custom value and the identifier that spells a digit.
            d.setAttribute('style', '');
            d.style.setProperty('--ab', 'r\\65 d');
            out.push(d.style.getPropertyValue('--ab'));
            d.style.setProperty('animation-name', '\\31 23');
            out.push(d.style.animationName);
            // The escapes that the fix must keep decoding: a colour spelt in hex.
            out.push(style('color: \\72 ed'));
            return out.join('|');
        })()
    )JS").to_string();
    assert(result ==
           "|animation-name: \\31 23;|--x: r\\65 d;||||r\\65 d|\\31 23|color: red;");
}
