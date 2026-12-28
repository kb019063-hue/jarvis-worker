// Phase 1175, finding 1175: a `position: relative` box is moved by its insets
// whether or not it is in the block flow. CSS 2.1 §9.4.3 keeps the box's place
// in the flow and moves what is painted of it, and CSSOM View §6 measures the
// box where it is painted, so `getBoundingClientRect` reports the moved
// rectangle.
//
// On `main` the offset was added in one place only: where a block child is
// placed (`layout_block`, `src/layout/LayoutBox.cpp`). A floated box missed
// it twice over -- `layout_block` places a float through its own branch
// (`layout_float`, then `shift_position`) and returns before the block path,
// and so does the inline formatting context's "2b. Floats that share this
// formatting context" pass -- so a float with `left: 300px` stayed at the place
// the flow gave it. An inline box never had an offset at all: it has no place
// apart from the line fragments it is cut into, and each fragment was left
// where the line put it, so `<span style="position:relative;left:300px">`
// measured, and painted, at its flow place.
//
// Now both paths add the offset from the same `used_insets` the block path uses
// (`relative_insets`, `src/layout/LayoutBox.cpp`), and the fragments of a
// relatively positioned inline box are moved with it: the sum over its inline
// ancestors, so a span inside a moved span moves twice, while a box's own
// rectangle is measured from its own place plus its own offset and not from
// its descendants' (the fragment pass in `src/layout/LayoutTree.cpp`). The
// fragments are moved where the line's alignment and bidi rewriting have left
// them and before an inline-block takes its place from its fragment, so an
// inline-block inside a moved span moves with it.
//
// What did not change: the flow's place of either box. A float's band is the
// one it was given before the offset, so the word beside it stays at the
// float's flow edge 40px in; an inline box's fragments keep their place in the
// line, so the word after it stays where the line put it; and neither moves the
// lines or blocks below. The block case, the control, is untouched.
//
// The oracle is the task file's Chromium 158.0.0, the install `make
// diff-selectors` uses (`build/reference`), measured on 16 December 2026 at
// 800x600: its block row reads 300,40 and so did `main`'s; its float row and
// its inline row read 300,40, and `main` (`ad47f922`) read 0,0 for both. Every
// other expectation below is the standard's arithmetic on this markup -- a
// 400px block, `font: 16px/20px monospace` -- and the letter advance is
// measured rather than written down.
TEST(a_relative_floated_or_inline_box_is_moved_by_its_insets) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        // A fresh 400px line per case, so a moved box is only ever measured
        // against its own container.
        function block(height) {
            var d = document.createElement('div');
            d.setAttribute('style', 'width:400px;height:' + (height === undefined ? 80 : height) +
                                    'px;font:16px/20px monospace');
            document.body.appendChild(d);
            return d;
        }
        function spanIn(parent, declaration, text) {
            var s = document.createElement('span');
            s.setAttribute('style', declaration);
            s.textContent = text === undefined ? 'x' : text;
            parent.appendChild(s);
            return s;
        }
        function divIn(parent, declaration) {
            var d = document.createElement('div');
            d.setAttribute('style', declaration);
            parent.appendChild(d);
            return d;
        }
        function box(el) { return el.getBoundingClientRect(); }
        function rectIn(parent, el) {
            var r = box(el), p = box(parent);
            return [r.left - p.left, r.top - p.top, r.width, r.height];
        }
        function whereIn(parent, el) {
            return rectIn(parent, el).map(function (n) { return n.toFixed(2); }).join(' ');
        }

        // The letter's own advance, measured rather than written down.
        var letter = (function () {
            var b = block();
            return box(spanIn(b, '', 'x')).width;
        })();
        var three = letter * 3;
        var four = letter * 4;
        // A span's height is the face's ascent and descent, measured for the
        // same reason the advance is: the host picks the face, and the two
        // hosts this suite runs on do not agree on it (finding 1212). Here it
        // is 19 -- 15 and 4 -- where the line box is 20.
        var spanHt = box(spanIn(block(), '', 'x')).height;
        // And where that content area stands in the 20px line: half the
        // leading above it (CSS 2.1 §10.8.1), floored, which Chromium 158 does
        // and this engine does since Phase 1253. An 18px area (CI's monospace)
        // stands 1 down the line, a 19px one at its top.
        var spanOff = Math.floor((20 - spanHt) / 2);
        var wordCount = 10;   // `aaaa bbbb ...` in the wrapped cases

        function movedBlock() {
            var b = block();
            return whereIn(b, divIn(b, 'position:relative;left:300px;top:40px;width:40px;height:30px'));
        }
        function movedFloat(insets) {
            var b = block();
            return whereIn(b, spanIn(b, 'position:relative;float:left;' +
                                        (insets || 'left:300px;top:40px;') +
                                        'width:40px;height:30px', 'f'));
        }
        function floatNeighbour() {
            var b = block();
            spanIn(b, 'position:relative;float:left;left:300px;top:40px;width:40px;height:30px', 'f');
            return whereIn(b, spanIn(b, '', 'word'));
        }
        function movedRightFloat() {
            var b = block();
            return whereIn(b, spanIn(b, 'position:relative;float:right;right:50px;top:10px;' +
                                        'width:40px;height:30px', 'f'));
        }
        function movedRightBottomFloat() {
            var b = block();
            return whereIn(b, spanIn(b, 'position:relative;float:right;right:50px;bottom:4px;' +
                                        'width:40px;height:30px', 'f'));
        }
        function movedInline(insets, text) {
            var b = block();
            return whereIn(b, spanIn(b, 'position:relative;' + insets, text === undefined ? 'rel' : text));
        }
        function inlineNeighbour() {
            var b = block();
            spanIn(b, 'position:relative;left:300px;top:40px', 'rel');
            return whereIn(b, spanIn(b, '', 'word'));
        }
        function nestedPair() {
            var b = block();
            var outer = spanIn(b, 'position:relative;left:10px;top:5px', '');
            var inner = spanIn(outer, 'position:relative;left:20px;top:3px', 'nest');
            return [b, outer, inner];
        }
        function nestedOuter() { var p = nestedPair(); return whereIn(p[0], p[1]); }
        function nestedInner() { var p = nestedPair(); return whereIn(p[0], p[2]); }
        function afterMovedInline() {
            var b = block();
            spanIn(b, 'position:relative;left:300px;top:40px', 'rel');
            var d = divIn(b, 'width:400px;font:16px/20px monospace');
            d.textContent = 'host';
            return whereIn(b, d);
        }
        // An inline-block inside the moved span is placed from the moved
        // fragment, so it moves with the box around it. Its own place in the
        // line is the control's, so the expectation is the control plus the
        // span's offset -- nothing about a baseline is typed in.
        function inlineBlockPair() {
            var b = block();
            var outer = spanIn(b, 'position:relative;left:100px;top:20px', '');
            var moved = spanIn(outer, 'display:inline-block;width:20px;height:10px', 'x');
            var c = block(400);
            var plainOuter = spanIn(c, '', '');
            var control = spanIn(plainOuter, 'display:inline-block;width:20px;height:10px', 'x');
            return [b, moved, c, control];
        }
        function inlineBlockInsideMoved() { var p = inlineBlockPair(); return whereIn(p[0], p[1]); }
        function inlineBlockInsideMovedExpected() {
            var p = inlineBlockPair();
            var r = rectIn(p[2], p[3]);
            return [r[0] + 100, r[1] + 20, r[2], r[3]].map(function (n) { return n.toFixed(2); }).join(' ');
        }

        var wrappedText = 'aaaa bbbb cccc dddd eeee ffff gggg hhhh iiii jjjj';
        function wrappedInline() {
            var b = block(200);
            return whereIn(b, spanIn(b, 'position:relative;left:30px;top:10px', wrappedText));
        }
        // The same span unmoved: the union of the same three lines, so its
        // rectangle is the moved one less the offset.
        function wrappedExpected() {
            var b = block(200);
            var r = rectIn(b, spanIn(b, '', wrappedText));
            return [r[0] + 30, r[1] + 10, r[2], r[3]].map(function (n) { return n.toFixed(2); }).join(' ');
        }
    )JS");

    struct Case {
        const char* what;
        const char* expression;  // JS answering "left top width height" to grade
        const char* expected;    // JS answering the standard's rectangle
    };

    const Case cases[] = {
        // The control the engine already passed: a block in the flow.
        {"a block moved by left/top",
         "movedBlock()",
         "['300.00', '40.00', '40.00', '30.00'].join(' ')"},
        // A float keeps the band the flow gave it -- the word beside it stays
        // at the float's flow edge, 40px in -- and is painted 300,40 from
        // there. Chromium 158: 300,40.
        {"a float moved by left/top",
         "movedFloat()",
         "['300.00', '40.00', '40.00', '30.00'].join(' ')"},
        // An inline box's rectangle is the font's own height, not the
        // line's -- 15 + 4 where the line box is the 20 (finding 1212) -- and
        // which face that is, is the host's, so `spanHt` is measured.
        {"the word beside a moved float stays at the float's flow edge",
         "floatNeighbour()",
         "[40, spanOff, four, spanHt].map(function (n) { return n.toFixed(2); }).join(' ')"},
        // A float that floats right is put at the right edge (400 - 40) and
        // `right: 50px` moves it 50 in from there; `bottom: 4px` moves it up
        // from the top of its band.
        {"a right float moved by right/top",
         "movedRightFloat()",
         "[310, 10, 40, 30].map(function (n) { return n.toFixed(2); }).join(' ')"},
        {"a right float moved by right/bottom",
         "movedRightBottomFloat()",
         "[310, -4, 40, 30].map(function (n) { return n.toFixed(2); }).join(' ')"},
        // An inline box: the same 300,40. Chromium 158: 300,40, width 3
        // letters and the face's own height, not the line's 20 (finding
        // 1212), which is `spanHt`.
        {"an inline box moved by left/top",
         "movedInline('left:300px;top:40px')",
         "[300, 40 + spanOff, three, spanHt].map(function (n) { return n.toFixed(2); }).join(' ')"},
        {"the word after a moved inline box stays where the line put it",
         "inlineNeighbour()",
         "[three, spanOff, four, spanHt].map(function (n) { return n.toFixed(2); }).join(' ')"},
        // `right` and `bottom` move an inline box out of its line box: 20 left
        // and 4 up from the place the line gave it.
        {"an inline box moved by right/bottom",
         "movedInline('right:20px;bottom:4px')",
         "[-20, -4 + spanOff, three, spanHt].map(function (n) { return n.toFixed(2); }).join(' ')"},
        // A percentage inset is a share of the containing block's width: 10%
        // of 400px.
        {"an inline box moved by a percentage left",
         "movedInline('left:10%')",
         "[40, spanOff, three, spanHt].map(function (n) { return n.toFixed(2); }).join(' ')"},
        {"a float moved by a percentage left",
         "movedFloat('left:10%;top:0px;')",
         "[40, 0, 40, 30].map(function (n) { return n.toFixed(2); }).join(' ')"},
        // A span inside a moved span is moved by both, and the outer one's
        // rectangle is its own place plus its own offset -- not its
        // descendant's, which paints outside it.
        {"a span inside a moved span moves twice",
         "nestedInner()",
         "[30, 8 + spanOff, four, spanHt].map(function (n) { return n.toFixed(2); }).join(' ')"},
        {"a span around a moved span keeps its own offset",
         "nestedOuter()",
         "[10, 5 + spanOff, four, spanHt].map(function (n) { return n.toFixed(2); }).join(' ')"},
        // What is inside a moved inline box moves with it, an inline-block
        // included (it takes its place from the moved fragment).
        {"an inline-block inside a moved inline box moves with it",
         "inlineBlockInsideMoved()",
         "inlineBlockInsideMovedExpected()"},
        // The flow is where the lines still are: a moved inline box does not
        // move the block below it.
        {"a moved inline box leaves the next block where the flow put it",
         "afterMovedInline()",
         "[0, 20, 400, 20].map(function (n) { return n.toFixed(2); }).join(' ')"},
        // A moved inline box of a line that wraps: every fragment moves, and
        // the union is the moved one.
        {"every fragment of a moved inline box moves",
         "wrappedInline()",
         "wrappedExpected()"},
    };

    for (const Case& c : cases) {
        const std::string got = js.eval(c.expression).to_string();
        const std::string expected = js.eval(c.expected).to_string();
        if (got != expected) {
            std::fprintf(stderr, "%s: got %s, expected %s\n", c.what, got.c_str(), expected.c_str());
        }
        assert(got == expected);
    }
}
