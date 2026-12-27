// Phase 1422, finding 1422: a smaller inline font still participates in the
// line's baseline alignment when the strut has a short line-height.
//
// The expectations are Chromium 158's readings of one block per case, measured
// through `tools/watch/chrome.sh`. In particular, a 10px span in a 16px/8px
// line is 10px high: the strut and the span have different baselines, and the
// span's bottom edge is below the strut's. A same-size span remains an 8px
// line, which is the guard for Phase 1402's negative-half-leading clamp.
TEST(a_smaller_font_in_a_short_line_keeps_its_baseline_extent) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    page.js.load_page("<!doctype html><html><body></body></html>");
    page.js.notify_document_loaded();

    js.eval(R"JS(
        var cases = [
            ['small',  'font:16px/8px monospace', '<span style="font-size:10px">x</span>'],
            ['same',   'font:16px/8px monospace', '<span style="font-size:16px">x</span>'],
            ['large',  'font:16px/8px monospace', '<span style="font-size:20px">x</span>'],
            ['tiny',   'font:16px/8px monospace', '<span style="font-size:8px">x</span>'],
            ['middle', 'font:16px/8px monospace', '<span style="font-size:12px">x</span>'],
            ['own12',  'font:16px/8px monospace', '<span style="font-size:10px;line-height:12px">x</span>'],
            ['own0',   'font:16px/8px monospace', '<span style="font-size:10px;line-height:0">x</span>'],
            ['block',  'font:16px/8px monospace', '<div style="font-size:10px">x</div>'],
            ['atomic', 'font:16px/8px monospace', '<span style="display:inline-block;font-size:10px">x</span>'],
            ['parent0', 'font:16px/0px monospace', '<span style="font-size:10px">x</span>'],
            ['parent0same', 'font:16px/0px monospace', '<span style="font-size:16px">x</span>'],
            ['parent1', 'font:16px/1px monospace', '<span style="font-size:10px">x</span>']
        ];
        var body = document.body;
        body.setAttribute('style', 'margin:0');
        var out = [];
        for (var i = 0; i < cases.length; i++) {
            var d = document.createElement('div');
            d.setAttribute('style', cases[i][1]);
            d.innerHTML = cases[i][2];
            body.appendChild(d);
            out.push(d.getBoundingClientRect().height.toFixed(2));
        }
        out.join(' ');
    )JS");

    assert(js.eval("out.join(' ')").to_string() ==
           "10.00 8.00 10.00 11.00 9.00 12.00 8.00 8.00 10.00 2.00 0.00 3.00");
}
