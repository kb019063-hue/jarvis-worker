// Phase 1307, finding 1307: CSS Syntax component values in a media
// at-rule's prelude shield braces and semicolons until their group closes.
// The expected rule counts and insertRule results are Chromium 158's.
TEST(media_prelude_component_values_shield_the_rule_block) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>#p { color: black }</style></head>"
              "<body><p id='p'>probe</p></body></html>");
    auto ask = [&](const std::string& s) { return page.js.eval(s).to_string(); };
    const std::string helpers = R"JS(
        function sheet(t) {
            var s = document.createElement('style'); s.textContent = t;
            document.head.appendChild(s);
            var r = s.sheet.cssRules.length;
            s.remove(); return r;
        }
        function insert(t) {
            var s = document.createElement('style'); document.head.appendChild(s);
            var result; try { result = s.sheet.insertRule(t, 0); } catch (e) { result = e.name; }
            result += ':' + s.sheet.cssRules.length; s.remove(); return result;
        }
    )JS";
    assert(ask("(function(){" + helpers + R"JS(
        return [
            sheet('@media screen and (min-width: 1px {#p{color:red}}'),
            sheet('@media screen and (min-width: 1px {#p{color:red}} #p{color:blue}'),
            sheet('@media ((width) {#p{color:red}}'),
            sheet('@media (width: [1px) {#p{color:red}}'),
            sheet('@media (width: 1px; #p{color:red}}'),
            sheet('@media screen and (min-width: 1px'),
            sheet('@media screen and (min-width: 1px)')
        ].join('|'); })())JS") ==
        "0|0|0|0|"
        "0|0|0");
    assert(ask("(function(){" + helpers + R"JS(
        return [
            sheet('@media screen and (min-width:1px) {#p{color:red}}'),
            sheet('@media screen and (min-width:1px) {} #p{color:blue}'),
            sheet('@media screen and (foo: "{") {#p{color:red}}'),
            sheet('@media screen and (foo: /*( {*/ 1) {#p{color:red}}'),
            sheet('@media (unknown: {foo:bar}) {#p{color:red}}'),
            sheet('@media (unknown: foo(bar) {#p{color:red}}) {#p{color:blue}}'),
            sheet('@media screen and (min-width:1px {#p{color:red}}); #p{color:blue}'),
            sheet('@media screen and (min-width:1px {#p{color:red}}){} #p{color:blue}'),
            sheet('@media screen and (min-width:1px) {#p{color:red}')
        ].join('|'); })())JS") ==
        "1|2|1|1|"
        "1|1|1|2|1");
    assert(ask("(function(){" + helpers + R"JS(
        return [
            insert('@media screen and (min-width:1px {#p{color:red}}'),
            insert('@media (width: [1px) {#p{color:red}}'),
            insert('@media (width:1px; #p{color:red}}'),
            insert('@media screen and (min-width:1px) {#p{color:red}}'),
            insert('@media (foo: "{") {}'),
            insert('@media screen and (min-width:1px) {#p{color:red}')
        ].join('|'); })())JS") ==
        "SyntaxError:0|SyntaxError:0|SyntaxError:0|0:1|0:1|0:1");
}
