// Phase 1070: `p`'s user-agent margin is `1em`, not a fixed `8px`.
//
// The HTML standard's Rendering section gives a paragraph `margin-block: 1em`.
// This engine's sheet said `8px 0`, so a page whose first child is a paragraph
// sat 8px too high -- and because that margin collapses up through `body` and
// `html`, every box after it moved by the same 8px. The row that found it,
// `docs/tasks/759-...`, names it as one of the three follow-ups Phase 774 left:
// "the user-agent sheet's `p { margin: 8px 0 }` where the standard says `1em`".
//
// Every expected value is Chromium 158's. The tree is built by script because a
// `TestPage` given a whole page never lays it out.
TEST(a_paragraphs_top_margin_is_its_own_em) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        function computed(id, prop) {
            return getComputedStyle(document.getElementById(id))[prop];
        }
        function box(id) {
            var b = document.getElementById(id).getBoundingClientRect();
            return Math.round(b.left * 100) / 100 + ' ' + Math.round(b.top * 100) / 100;
        }
        document.body.setAttribute('style', 'margin:0');
        // The shape the row's repro has: a paragraph first, then a sibling.
        var p1 = document.createElement('p');
        p1.setAttribute('id', 'p1');
        p1.appendChild(document.createTextNode('Some text here'));
        document.body.appendChild(p1);
        // A UA sheet's em is the element's own font size, not the root's.
        var big = document.createElement('div');
        big.setAttribute('style', 'font-size:20px');
        document.body.appendChild(big);
        var p2 = document.createElement('p');
        p2.setAttribute('id', 'p2');
        p2.appendChild(document.createTextNode('bigger'));
        big.appendChild(p2);
        var small = document.createElement('div');
        small.setAttribute('style', 'font-size:10px');
        document.body.appendChild(small);
        var p3 = document.createElement('p');
        p3.setAttribute('id', 'p3');
        p3.appendChild(document.createTextNode('smaller'));
        small.appendChild(p3);
    )JS");
    // A paragraph's margin is 1em, resolved against its own font size.
    assert(js.eval("computed('p1', 'marginTop')").to_string() == "16px");
    assert(js.eval("computed('p2', 'marginTop')").to_string() == "20px");
    assert(js.eval("computed('p3', 'marginTop')").to_string() == "10px");
    // And it is used: the first paragraph does not sit against the body's top
    // edge. Chromium puts it at x=0 y=16 on a body with `margin:0`.
    assert(js.eval("box('p1')").to_string() == "0 16");
}
