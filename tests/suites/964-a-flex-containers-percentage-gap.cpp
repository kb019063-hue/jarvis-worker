// Phase 964, finding 964: a flex container's percentage `gap` is a share of
// the container's own content width, and a stretched flex container carries
// the stretch down to its own items.
//
// Two defects, both in the flex layout of `src/layout/LayoutBox.cpp` and the
// gap it reads:
//
// 1. `gap: 5%` was read as five pixels. `parse_length()` answers the bare
//    number for a percentage, because a length parser has no containing block;
//    the cascade kept `grid_column_gap = 5` and `gap = 5`, so the flex code's
//    `> 0.0f` tests found a length and used it. CSS Box Alignment 3 §8.3 makes
//    a percentage gap a share of the box's own width -- in both axes, whatever
//    the writing mode -- so the share is now kept beside the pixels (`gap_percent`,
//    the way `margin_percent` is) and resolved against
//    `dimensions.content.width` in `layout_flex()`.
//
// 2. A flex container that is itself a flex item and is stretched by
//    `align-items: stretch` had already laid its own items out against the
//    height it had when it ran, which was none, so an item that asked for no
//    height of its own stayed 0 tall. The stretch is now put in
//    `height_basis_override` and the inner run is repeated against it
//    (`display:flex;width:200px` in a 20px flex container: its 20px-tall item).
//
// Each expectation is Chromium 158.0.8127.0's answer for the same page, read
// with `tools/reference/` in this session.
TEST(a_flex_containers_percentage_gap) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0');
        var checks = [];
        function eq(name, got, exp) {
            if (Math.abs(got - exp) > 0.01) {
                checks.push(name + ': got ' + got + ', expected ' + exp);
            }
        }
        function addHtml(html) {
            var host = document.createElement('div');
            host.innerHTML = html;
            document.body.appendChild(host);
            return host;
        }
        function rect(id) {
            return document.getElementById(id).getBoundingClientRect();
        }

        // --- The row's own two lines, and controls beside them ---------------
        // The container is 400px wide, so `gap: 5%` is 20px: the second of two
        // 50px items stands at 70, not at 55 (5% read as 5px).
        addHtml(
            '<div style="width:400px">' +
            '<div style="display:flex;height:20px;gap:5%">' +
                '<div style="width:50px"></div><div id="p1" style="width:50px"></div></div>' +
            '<div style="display:flex;height:20px;gap:5px">' +
                '<div style="width:50px"></div><div id="p2" style="width:50px"></div></div>' +
            '<div style="display:flex;height:20px;gap:5%">' +
                '<div id="p3a" style="width:50px"></div><div id="p3b" style="width:50px"></div>' +
                '<div id="p3c" style="width:50px"></div></div>' +
            '<div id="p4" style="display:flex;width:200px;height:20px;gap:10%">' +
                '<div style="width:20px"></div><div id="p4b" style="width:20px"></div></div>' +
            '</div>'
        );
        eq('percent gap second item left', rect('p1').left, 70);
        eq('percent gap keeps the first at 0', rect('p3a').left, 0);
        eq('control px gap second item left', rect('p2').left, 55);
        eq('two gaps of 20px, the third item', rect('p3c').left, 140);
        eq('10% of a 200px container is 20px', rect('p4b').left, 40);

        // A share is a share of the container's content width, not of its
        // border box: 10px of padding either side of a 400px border-box
        // container leaves 380px, so 5% is 19px.
        addHtml(
            '<div style="display:flex;box-sizing:border-box;width:400px;height:20px;' +
                'padding:0 10px;gap:5%">' +
                '<div style="width:50px"></div><div id="pb" style="width:50px"></div></div>'
        );
        eq('percent gap of a padded container', rect('pb').left, 10 + 50 + 19);

        // --- A stretched flex container carries the stretch down ------------
        // The inner flex container is stretched to the outer one's 20px, and
        // its own item, which asks for no height, is 20 tall.
        addHtml(
            '<div style="display:flex;height:20px">' +
            '<div id="n1" style="display:flex;width:200px">' +
                '<div id="n1i" style="margin-left:10%;width:20px"></div></div></div>'
        );
        eq('stretched inner container height', rect('n1').height, 20);
        eq('stretched inner items height', rect('n1i').height, 20);
        eq('inner item percentage margin', rect('n1i').left, 20);

        // --- What must not move -------------------------------------------
        // A fixed `gap: 5px` still spaces by five, an item that sets its own
        // height keeps it inside a stretched container, and `align-items:
        // flex-start` stretches nothing.
        addHtml(
            '<div style="display:flex;height:20px">' +
            '<div id="f1" style="display:flex;width:200px">' +
                '<div id="f1i" style="width:20px;height:8px"></div></div></div>' +
            '<div style="display:flex;height:20px;align-items:flex-start">' +
            '<div id="f2" style="display:flex;width:200px">' +
                '<div id="f2i" style="width:20px"></div></div></div>' +
            '<div style="display:flex;height:40px;gap:2px">' +
                '<div style="width:10px"></div><div id="f3" style="width:10px"></div></div>'
        );
        eq('an item with its own height keeps it', rect('f1i').height, 8);
        eq('flex-start stretches nothing', rect('f2').height, 0);
        eq('a two pixel gap still spaces by two', rect('f3').left, 12);

        // --- `column-gap` and `row-gap` alone -------------------------------
        // A percentage column gap spaces a row container's items; its row
        // counterpart spaces a column container's.
        addHtml(
            '<div style="display:flex;height:20px;column-gap:5%;width:400px">' +
                '<div style="width:50px"></div><div id="g1" style="width:50px"></div></div>' +
            '<div id="cg" style="display:flex;flex-direction:column;width:400px;row-gap:5%">' +
                '<div style="width:10px;height:10px"></div>' +
                '<div id="g2" style="width:10px;height:10px"></div></div>'
        );
        eq('a column-gap share spaces a row container', rect('g1').left, 70);
        eq('a row-gap share spaces a column container', rect('g2').top - rect('cg').top, 30);

        // --- The grid reader, which shares the fields ----------------------
        // `layout_grid()` reads `grid_column_gap`, `grid_row_gap` and `gap`
        // too, so the share is resolved there as well: `gap: 5%` of a 400px
        // grid is 20px, and the second 50px track starts at 70.
        addHtml(
            '<div id="gr" style="display:grid;grid-template-columns:50px 50px;width:400px;gap:5%">' +
                '<div style="height:10px"></div><div id="g3" style="height:10px"></div></div>' +
            '<div id="gr2" style="display:grid;grid-template-columns:50px 50px;width:400px;gap:5px">' +
                '<div style="height:10px"></div><div id="g4" style="height:10px"></div></div>'
        );
        eq('a percentage gap of a grid container', rect('g3').left, 70);
        eq('control px gap of a grid container', rect('g4').left, 55);

        window.__failures = checks.join('\n');
    )JS");

    const std::string failures = js.eval("window.__failures").to_string();
    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());
}
