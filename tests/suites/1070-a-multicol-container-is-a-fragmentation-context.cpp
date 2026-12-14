// Phase 1070: a multi-column container keeps its first child's top margin and
// drops its last child's bottom one.
//
// CSS Multi-column 1 §7.1: a container of two or more columns is a
// fragmentation context, so a margin does not collapse through its edges. The
// engine lays no columns out, but the geometry is measurable and it is what the
// paragraph's `1em` default exposed: `<div style="columns:2">` around one
// paragraph of `margin:16px 0` is 35 high in Chromium (16 + 19), where
// `columns:1` is an ordinary block and collapses with it (51). The heights here
// are the engine's own line box (20 where the browser's is 19), so they read 36
// and 52; what the test pins is the *difference*, which is the margin.
TEST(a_multicol_container_is_a_fragmentation_context) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        function h(id) {
            return document.getElementById(id).getBoundingClientRect().height;
        }
        function make(style, id) {
            var d = document.createElement('div');
            d.setAttribute('id', id);
            d.setAttribute('style', style);
            var p = document.createElement('p');
            p.setAttribute('style', 'margin:16px 0');
            p.appendChild(document.createTextNode('x'));
            d.appendChild(p);
            document.body.appendChild(d);
            return d;
        }
        document.body.setAttribute('style', 'margin:0');
        make('columns:1', 'one');
        make('columns:2', 'two');
        make('', 'plain');
    )JS");
    // `columns:1` and a plain block collapse with the paragraph's margins; two
    // columns or more keep the top one inside and drop the bottom one.
    const float plain = js.eval("h('plain')").to_number();
    assert(js.eval("h('one')").to_number() == plain);
    // 16px of top margin is inside the container, so it is that much taller.
    assert(js.eval("h('two')").to_number() == plain + 16.0f);
}
