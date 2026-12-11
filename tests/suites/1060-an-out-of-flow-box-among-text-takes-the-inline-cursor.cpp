// Phase 1060: the static position of an inline-level out-of-flow box among text.
// CSS 2.1 §10.3.7 places such a box, when it states no inset on the inline axis,
// where its hypothetical inline box would start -- the cursor it reached on the
// line -- and not at the corner of its containing block. Phase 774 named the
// static position for a block-level child and left this one: the inline pass
// skipped the box, so nothing was recorded and the box went to (0, 0).
//
// Every expected pair below is Chromium 158's on this markup, measured through
// the landing session's reference browser (`tools/watch/chrome.sh`). The tree is
// built by script rather than handed to `page.load`, because a `TestPage` that
// loads a whole page never lays it out; appending to `document.body` does.
TEST(an_out_of_flow_box_among_text_takes_the_inline_cursor) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0;font:16px/20px serif');
        // A paragraph of text with a positioned span among it, the shape a badge
        // over a link's text or a tooltip in a sentence has.
        function para(before, id, after, extra, into) {
            var p = document.createElement('p');
            p.setAttribute('style', 'margin:0');
            if (before) p.appendChild(document.createTextNode(before));
            var s = document.createElement('span');
            s.setAttribute('id', id);
            s.setAttribute('style', 'position:absolute' + (extra || ''));
            s.appendChild(document.createTextNode('x'));
            p.appendChild(s);
            if (after) p.appendChild(document.createTextNode(after));
            (into || document.body).appendChild(p);
            return p;
        }
        function at(id) {
            var b = document.getElementById(id).getBoundingClientRect();
            return Math.round(b.left * 100) / 100 + ' ' + Math.round(b.top * 100) / 100;
        }
        para('abcd ', 'w1', 'efgh');
        para('abc ', 'w2', 'def', ';left:50px');
        para('', 'w3', 'xyz');
        // A float in scope pushes the line's start out by its width.
        var box = document.createElement('div');
        box.setAttribute('style', 'width:400px');
        document.body.appendChild(box);
        var fl = document.createElement('div');
        fl.setAttribute('style', 'float:left;width:100px;height:60px');
        box.appendChild(fl);
        para('aaaa ', 'w4', 'bbbb', '', box);
    )JS");
    // `abcd ` is four characters and a space in the page's serif face: the box
    // would have gone at 44.08. It is not at 0, which was the defect.
    assert(js.eval("at('w1')").to_string() == "44.07 0");
    // An explicit `left` wins over the static position, as it always did.
    assert(js.eval("at('w2')").to_string() == "50 20");
    // Nothing before it on its line: the line's content edge.
    assert(js.eval("at('w3')").to_string() == "0 40");
    // The float's intrusion is part of where the box would have been drawn.
    assert(js.eval("at('w4')").to_string() == "143.24 60");
}
