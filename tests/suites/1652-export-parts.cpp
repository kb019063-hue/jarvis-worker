// Phase 1652, finding 1652: `exportparts` (CSS Shadow Parts §4) hands a part of a shadow tree to
// the tree above it, under the name the host gives it, and a rule of that tree that names the part
// styles the element. Until this phase the engine knew only the element's own host, so `#o::part(x)`
// never reached a part that `exportparts` had forwarded through a shadow host, in the cascade
// `getComputedStyle` reads and in the one layout paints from.
//
// Three cases, each written from the spec, not measured in Chromium (no browser runs in the sandbox):
// B forwards a name under its own name (`exportparts="inner"`), so the rule for `inner` styles it;
// C forwards `inner` as `other: outside`, so the name `outside` names nothing there and the element
// keeps its own colour; D forwards through two hosts, `p` to `q` in the inner tree and `q` to `r` in
// the outer one, so the rule for `r` reaches the span.
TEST(export_parts_hands_a_part_to_the_tree_above) {
    using namespace litebird;
    TestPage page;
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"></head><body>
<div id="o2"></div><div id="o3"></div><div id="o4"></div>
<script>
var o2 = document.getElementById('o2').attachShadow({mode:'open'});
o2.innerHTML = '<div id="m2" exportparts="inner"></div>';
o2.querySelector('#m2').attachShadow({mode:'open'}).innerHTML = '<span id="sb" part="inner">B</span>';
var o3 = document.getElementById('o3').attachShadow({mode:'open'});
o3.innerHTML = '<div id="m3" exportparts="other: outside"></div>';
o3.querySelector('#m3').attachShadow({mode:'open'}).innerHTML = '<span id="sc" part="inner">C</span>';
var o4 = document.getElementById('o4').attachShadow({mode:'open'});
o4.innerHTML = '<div id="m4" exportparts="q: r"></div>';
var m4 = o4.querySelector('#m4').attachShadow({mode:'open'});
m4.innerHTML = '<div id="d4" exportparts="p: q"></div>';
m4.querySelector('#d4').attachShadow({mode:'open'}).innerHTML = '<span id="sd" part="p">D</span>';
var st = document.createElement('style');
st.textContent = '#o2::part(inner){color:teal} #o3::part(outside){color:purple} #o4::part(r){color:orange}';
document.body.appendChild(st);
</script></body></html>)HTML");
    JsInterpreter& js = page.js;
    const std::string colours = js.eval(R"JS(
        function col(root, id) {
            return getComputedStyle(root.querySelector('#' + id)).color;
        }
        var out = [];
        out.push('B ' + col(document.getElementById('o2').shadowRoot.querySelector('#m2').shadowRoot, 'sb'));
        out.push('C ' + col(document.getElementById('o3').shadowRoot.querySelector('#m3').shadowRoot, 'sc'));
        out.push('D ' + col(document.getElementById('o4').shadowRoot.querySelector('#m4').shadowRoot.querySelector('#d4').shadowRoot, 'sd'));
        out.join('\n');
    )JS").to_string();
    const std::string expected = R"TXT(B rgb(0, 128, 128)
C rgb(0, 0, 0)
D rgb(255, 165, 0))TXT";
    if (colours != expected) std::fprintf(stderr, "COLOURS:\n%s\n--- expected:\n%s\n", colours.c_str(), expected.c_str());
    assert(colours == expected);
}
