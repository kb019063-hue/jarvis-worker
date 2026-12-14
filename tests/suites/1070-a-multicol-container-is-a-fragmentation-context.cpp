// Phase 1070: a multi-column container keeps its first child's top margin and
// drops its last child's bottom one.
//
// CSS Multi-column 1 §7.1: a multi-column container is its own formatting
// context, so a margin does not collapse through its edges, and with two
// columns or more the end of the last column is a break that truncates the last
// child's bottom margin. The engine lays no columns out, but the geometry is
// measurable and it is what the paragraph's `1em` default exposed. Chromium 158,
// one paragraph of `margin:16px 0` in each (its line box is 19; this engine's
// is 20, so its own heights are one higher):
//
//   plain block        20   both margins collapse away
//   column-count:1     52   both margins inside, like `overflow:hidden`
//   column-count:2     36   top inside, bottom truncated at the break
//   columns:20px       36   a width computed a count of two or more
//   columns:400px      52   a width computed a count of one
//
// What the test pins is each *difference*, which is the margins.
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
        // A stated width, so the count the width computes does not depend on
        // the default page the suite runs in.
        make('width:200px;columns:20px', 'w20');
        make('width:200px;columns:400px', 'w400');
        make('column-count:2;columns:auto', 'reset');
    )JS");
    // A plain block collapses with the paragraph's margins. A multicol
    // container is its own formatting context even with one column, so both
    // margins stay inside it: Chromium 158 measures `column-count:1` 52 high
    // against the plain block's 20, and the engine's own line box is 20 where
    // the browser draws 19, which makes it 36 and 52 here.
    const float plain = js.eval("h('plain')").to_number();
    const float one = js.eval("h('one')").to_number();
    const float two = js.eval("h('two')").to_number();
    // One column: both margins inside, so two 16px margins more than the plain
    // block's single line box.
    assert(one == plain + 32.0f);
    // Two columns: one margin, the break having truncated the bottom.
    assert(two == plain + 16.0f);
    // And the width-only shorthand follows the count it computes.
    assert(js.eval("h('w20')").to_number() == two);
    assert(js.eval("h('w400')").to_number() == one);
    // `columns:auto` puts both halves back, so it is a plain block again.
    assert(js.eval("h('reset')").to_number() == plain);
}
