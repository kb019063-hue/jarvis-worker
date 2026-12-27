// Phase 1426, finding 1426: a text baseline in a line sits where Chromium
// puts it. The baseline of a line is the face's ascent plus the half of its
// leading, and the engine took that ascent and descent unrounded, where
// Chromium rounds each to a whole pixel first. At `font: 20px/24px monospace`
// the engine put the baseline at 18 and Chromium at 19: the face's ascent is
// 18.56 and its descent 4.72, so the unrounded content area is 23.28 and the
// leading 0.36, where the rounded one is 19 and 5 and the leading none.
// `css_baseline_offset` rounds both before it takes the leading (Phase 1422).
//
// The page measures the baseline of each of 142 line boxes, one font size
// and line height each, from the top of its own block: a zero-height
// inline-block on the baseline has its top there, and every line is a
// block of its own, so no case sees another's height. The expected answers
// are Chromium 158.0.8127.0's, measured on 25 December 2026 with
// `tools/watch/chrome.sh`, for font sizes from 10 to 40 px and line heights
// of the size, 1.2 times it, 1.5 times it, twice it, three more and three
// less. The same rule holds for the default family, which is the same face
// in this engine and in the browser here.
//
// Not asserted: a line box shorter than its strut's content area, whose
// height is the line's own arithmetic (task 1402's and #1422's), and the
// middle and text-bottom offsets of a picture (#1425's).

TEST(a_text_baseline_in_a_line_sits_where_chromium_puts_it) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    page.js.load_page("<!doctype html><html><body></body></html>");
    page.js.notify_document_loaded();

    js.eval(R"JS(
        // [font size, line height] in pixels, one block a case
        var cases = [
            [10, 7],
            [10, 9],
            [10, 10],
            [10, 12],
            [10, 13],
            [10, 15],
            [10, 20],
            [11, 8],
            [11, 10],
            [11, 11],
            [11, 13],
            [11, 14],
            [11, 16],
            [11, 22],
            [12, 9],
            [12, 11],
            [12, 12],
            [12, 14],
            [12, 15],
            [12, 18],
            [12, 24],
            [13, 10],
            [13, 12],
            [13, 13],
            [13, 16],
            [13, 20],
            [13, 26],
            [14, 11],
            [14, 13],
            [14, 14],
            [14, 17],
            [14, 21],
            [14, 28],
            [15, 12],
            [15, 14],
            [15, 15],
            [15, 18],
            [15, 22],
            [15, 30],
            [16, 13],
            [16, 15],
            [16, 16],
            [16, 19],
            [16, 24],
            [16, 32],
            [17, 14],
            [17, 16],
            [17, 17],
            [17, 20],
            [17, 26],
            [17, 34],
            [18, 15],
            [18, 17],
            [18, 18],
            [18, 21],
            [18, 22],
            [18, 27],
            [18, 36],
            [19, 16],
            [19, 18],
            [19, 19],
            [19, 22],
            [19, 23],
            [19, 28],
            [19, 38],
            [20, 17],
            [20, 19],
            [20, 20],
            [20, 23],
            [20, 24],
            [20, 30],
            [20, 40],
            [21, 18],
            [21, 20],
            [21, 21],
            [21, 24],
            [21, 25],
            [21, 32],
            [21, 42],
            [22, 19],
            [22, 21],
            [22, 22],
            [22, 25],
            [22, 26],
            [22, 33],
            [22, 44],
            [23, 20],
            [23, 22],
            [23, 23],
            [23, 26],
            [23, 28],
            [23, 34],
            [23, 46],
            [24, 21],
            [24, 23],
            [24, 24],
            [24, 27],
            [24, 29],
            [24, 36],
            [24, 48],
            [26, 23],
            [26, 25],
            [26, 26],
            [26, 29],
            [26, 31],
            [26, 39],
            [26, 52],
            [28, 25],
            [28, 27],
            [28, 28],
            [28, 31],
            [28, 34],
            [28, 42],
            [28, 56],
            [30, 27],
            [30, 29],
            [30, 30],
            [30, 33],
            [30, 36],
            [30, 45],
            [30, 60],
            [32, 29],
            [32, 31],
            [32, 32],
            [32, 35],
            [32, 38],
            [32, 48],
            [32, 64],
            [36, 33],
            [36, 35],
            [36, 36],
            [36, 39],
            [36, 43],
            [36, 54],
            [36, 72],
            [40, 37],
            [40, 39],
            [40, 40],
            [40, 43],
            [40, 48],
            [40, 60],
            [40, 80]
        ];
        function all() {
            var body = document.body;
            body.setAttribute('style', 'margin:0');
            var out = [];
            for (var i = 0; i < cases.length; i++) {
                var d = document.createElement('div');
                d.setAttribute('style', 'font:' + cases[i][0] + 'px/' + cases[i][1] +
                               'px monospace;width:300px');
                d.appendChild(document.createTextNode('t'));
                var m = document.createElement('span');
                m.setAttribute('style', 'display:inline-block;width:1px;height:0');
                d.appendChild(m);
                body.appendChild(d);
                out.push(m.getBoundingClientRect().top - d.getBoundingClientRect().top);
            }
            return out.join(' ');
        }
    )JS");

    // Chromium 158.0.8127.0, the 142 cases in order. Before
    // this phase the same page answered 42 of them one pixel lower, the
    // first being 7 against 6 at 10px/7px, and 19 against 18 at 20px/24px.
    assert(js.eval("all()").to_string() ==
           "7 8 8 9 10 11 13 7 8 9 10 10 11 14 8 9 10 11 11 13 16 9 10 11 12 14 17 10 11 12 13 15 19 11 12 12 14 16 20 12 13 13 15 17 21 13 14 14 16 19 23 14 15 15 17 17 20 24 15 16 16 18 18 21 26 15 16 17 18 19 22 27 16 17 17 19 19 23 28 17 18 18 20 20 24 29 18 19 19 21 22 25 31 18 19 20 21 22 26 32 20 21 22 23 24 28 35 22 23 23 25 26 30 37 24 25 25 27 28 33 40 25 26 27 28 30 35 43 29 30 30 32 34 39 48 32 33 34 35 38 44 54");
}
