// Phase 1402, finding 1402: a line box is as tall as its strut's line-height,
// not as the face's ink that spills out of it.
//
// Found as the Still open point of
// `docs/tasks/990-an-inline-boxs-rectangle-is-a-line-height-tall.md` (row 113):
// a `line-height` smaller than the face's content area gives negative
// half-leading, so a text box's baseline sits *below* its own bottom edge. The
// line's height was taken as the baseline inside it, so a `font: 16px/8px`
// line was 9px on this sandbox where Chromium 158 makes it 8 — and every box
// after it stood a pixel low.
//
// The oracle is Chromium 158.0.0's readings of this markup, measured through
// `tools/watch/chrome.sh` on 23 December 2026. Every expectation is a
// line-height the page asked for, never a metric of the face, so the suite
// answers the same on the CI runner's monospace (an 18px content area in a
// 20px line) as on this sandbox's (19px).
TEST(a_line_box_is_as_tall_as_its_struts_line_height) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    page.js.load_page("<!doctype html><html><body></body></html>");
    page.js.notify_document_loaded();

    js.eval(R"JS(
        // Each case is a block of its own, appended in turn, so that the line
        // it holds is the only thing its height can come from.
        var cases = [
            // (a) line-heights below the face's content area, where the
            // negative half-leading starts
            ['lh0',  'font:16px/0px monospace',  'x'],
            ['lh1',  'font:16px/1px monospace',  'x'],
            ['lh4',  'font:16px/4px monospace',  'x'],
            ['lh8',  'font:16px/8px monospace',  'x'],
            // (c) at and above it, which already agreed
            ['lh10', 'font:16px/10px monospace', 'x'],
            ['lh12', 'font:16px/12px monospace', 'x'],
            ['lh16', 'font:16px/16px monospace', 'x'],
            ['lh20', 'font:16px/20px monospace', 'x'],
            ['lh24', 'font:16px/24px monospace', 'x'],
            // (b) the same line-height at other font sizes: still 8
            ['fs10', 'font:10px/8px monospace',  'x'],
            ['fs12', 'font:12px/8px monospace',  'x'],
            ['fs20', 'font:20px/8px monospace',  'x'],
            // two lines of a 40px-wide block: 2 by 8, not 2 by 9
            ['two',  'font:16px/8px monospace;width:40px', 'xxxx xxxx'],
            // a box taller than the line-height still makes the line: the
            // clamp keeps a box's ascent inside the box, it does not make a
            // short line of a tall one
            ['ibline', 'font:16px/8px monospace',
             '<span style="display:inline-block;width:10px;height:40px"></span>'],
            ['spline', 'font:16px/8px monospace',
             '<span style="line-height:30px">x</span>']
        ];
        function all() {
            var body = document.body;
            body.setAttribute('style', 'margin:0');
            var out = [];
            for (var i = 0; i < cases.length; i++) {
                var d = document.createElement('div');
                d.id = 'case-' + cases[i][0];
                d.setAttribute('style', cases[i][1]);
                d.innerHTML = cases[i][2];
                body.appendChild(d);
                out.push(d.getBoundingClientRect().height.toFixed(2));
            }
            return out.join(' ');
        }
    )JS");

    // Chromium 158.0.0, 23 December 2026: the line-heights the page asked for,
    // the two-line block at 2 by 8, and the two tall boxes as themselves.
    // Before this phase the same page answered
    // "5.00 6.00 7.00 9.00 10.00 12.00 16.00 20.00 24.00 8.00 8.00 10.00 18.00 40.00 30.00".
    assert(js.eval("all()").to_string() ==
           "0.00 1.00 4.00 8.00 10.00 12.00 16.00 20.00 24.00 8.00 8.00 8.00 16.00 40.00 30.00");
}
