// Phase 1517, finding 1517: the outer insertRule scanner must consume a
// complete CSS rule when component values contain nested blocks. These six
// answers are Chromium 158's result, rule count and serialized first rule.
TEST(media_prelude_insert_rule_nested_blocks) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><style>#probe{color:black}</style><div id=probe>text</div>");
    const std::string script = R"JS(
        (function() {
            function insert(t) {
                var s = document.createElement('style');
                document.head.appendChild(s);
                var result;
                try { result = s.sheet.insertRule(t, 0); }
                catch (e) { result = e.name; }
                var length = s.sheet.cssRules.length;
                var first = length ? JSON.stringify(s.sheet.cssRules[0].cssText) : '<none>';
                s.remove();
                return result + ':' + length + ':' + first;
            }
            return [
                insert('@media screen and (foo: {x:y}) {#probe{color:red}}'),
                insert('@media (unknown: foo(bar) {#probe{color:red}}) {#probe{color:blue}}'),
                insert('@media (unknown: {foo:bar}) {#probe{color:red}}'),
                insert('@supports (display:block) {@media (width {#probe{color:red}}} #probe{color:blue}'),
                insert('@media screen { @media (width {#probe{color:red}} } #probe{color:blue}'),
                insert('@media screen and (min-width:1px {#probe{color:red}} ) {#probe{color:blue}}')
            ].join('|');
        })()
    )JS";
    assert(page.js.eval(script).to_string() ==
        R"EXPECTED(0:1:"@media screen and (foo: {x:y}) {\n  #probe { color: red; }\n}"|0:1:"@media (unknown: foo(bar) {#probe{color:red}}) {\n  #probe { color: blue; }\n}"|0:1:"@media (unknown: {foo:bar}) {\n  #probe { color: red; }\n}"|0:1:"@supports (display:block) {\n}"|0:1:"@media screen {\n}"|0:1:"@media screen and (min-width:1px {#probe{color:red}} ) {\n  #probe { color: blue; }\n}")EXPECTED");
}
