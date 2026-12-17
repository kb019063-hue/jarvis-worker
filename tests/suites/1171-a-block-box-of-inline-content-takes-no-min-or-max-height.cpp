// Phase 1171, finding 1171: a block box that holds inline content takes no
// `min-height`, `max-height` or `box-sizing: border-box` height
// (CSS 2.1 §10.6.3, §10.7; CSS Sizing 3 §2.1, §5.2).
//
// `layout_inline_formatting_context` ends by taking the declared height as a
// content-box height and never applies `min-height`/`max-height`, while
// `layout_block`'s step 4 does all three — so a block with no inline content
// was right (`min-height: 20px` on an empty block is `20px`) and every box
// with text in it was wrong. Phase 1171 applies step 4's height resolution at
// both of the inline path's height assignments (the empty-items return and
// the end of the line layout), and fixes step 4's own over-constraint: the
// maximum is applied before the minimum so that a `min-height` greater than
// the `max-height` answers the minimum (CSS 2.1 §10.4), which is what
// Chromium 158.0.8127.0 gives.
//
// The oracle is Chromium 158.0.8127.0: every number below was measured there
// with the page and script this suite runs, including all three cases named in
// docs/tasks/990-a-block-box-of-inline-content-takes-no-min-or-max-height.md.
TEST(a_block_box_of_inline_content_takes_no_min_or_max_height) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
  body { margin: 0; font: 10px/12px monospace; }
</style>
<div id="c1"><div><i id="c1i" style="display:block;min-height:20px">x</i>one</div></div>
<div id="c2"><div><i id="c2i" style="display:block;max-height:4px;overflow:hidden">x</i>one</div></div>
<div id="c3"><div style="box-sizing:border-box;height:30px;padding:5px">x</div></div>
<div id="e1"><div style="height:30px;padding:5px">x</div></div>
<div id="e2"><div style="min-height:50px">x</div></div>
<div id="e3"><div style="height:100px;max-height:20px">x</div></div>
<div id="e4"><div style="min-height:40px;max-height:20px">x</div></div>
<div id="e5"><div style="box-sizing:border-box;min-height:20px;padding:5px">x</div></div>
<div id="e6"><div style="height:60px"><span id="e6s" style="display:inline-block;height:20px;box-sizing:border-box;padding:4px;border:1px solid">x</span></div></div>
<div id="e7"><div style="height:40px"><span id="e7s" style="display:inline-block;min-height:50px">x</span></div></div>
<div id="e8"><div style="min-height:30px"><span></span></div></div>
<div id="m1"><div style="min-height:40px;max-height:20px"></div></div>
<div id="m2"><div style="min-height:40px;max-height:20px"><span></span></div></div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var ids = ['c1', 'c1i', 'c2', 'c2i', 'c3', 'e1', 'e2', 'e3', 'e4', 'e5',
             'e6s', 'e7s', 'e8', 'm1', 'm2'];
  var out = [];
  for (var i = 0; i < ids.length; i++) {
    var el = document.getElementById(ids[i]);
    var r = el.getBoundingClientRect();
    out.push(ids[i] + ':w=' + (Math.round(r.width * 100) / 100) +
             ',h=' + (Math.round(r.height * 100) / 100));
  }
  return out.join('\n');
})())JS";

    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    const std::string got = page.js.eval(MEASURE).to_string();

    const auto field = [&](const char* id, const char* key) -> double {
        const std::string prefix = std::string(id) + ":";
        std::size_t at = 0;
        while (at < got.size()) {
            std::size_t end = got.find('\n', at);
            std::string line = got.substr(at, end == std::string::npos ? std::string::npos : end - at);
            if (line.compare(0, prefix.size(), prefix) == 0) {
                std::size_t k = line.find(std::string(key) + "=");
                assert(k != std::string::npos);
                k += std::strlen(key) + 1;
                std::size_t comma = line.find(',', k);
                return std::stod(line.substr(k, comma == std::string::npos ? std::string::npos : comma - k));
            }
            if (end == std::string::npos) break;
            at = end + 1;
        }
        assert(false && "missing test row");
        return -1.0;
    };

    // The task's three cases, in a block 300px wide with font 10px/12px
    // monospace (Chromium 158: the outer box and the `<i>` as written).
    // Before Phase 1171: c1 outer 24 (min-height not applied), c2 outer 24
    // (max-height not applied, i=12), c3 40 (the padding added to the height).
    assert(field("c1", "h") == 32.0 && field("c1i", "h") == 20.0);
    assert(field("c2", "h") == 16.0 && field("c2i", "h") == 4.0);
    assert(field("c3", "h") == 30.0);

    // The shapes that were already right keep their answers: a content-box
    // declared height, a minimum above the content, and a maximum below a
    // taller declared height.
    assert(field("e1", "h") == 40.0);
    assert(field("e2", "h") == 50.0);
    assert(field("e3", "h") == 20.0);

    // An over-constrained pair answers the minimum (CSS 2.1 §10.4): 40, not
    // 20 — on a box with text, on an empty block (layout_block's own step 4,
    // which had the same inversion), and through an empty inline child.
    assert(field("e4", "h") == 40.0);
    assert(field("m1", "h") == 40.0);
    assert(field("m2", "h") == 40.0);

    // `box-sizing: border-box` counts the padding inside both the minimum and
    // the declared height, and an inline-block goes through the same path.
    assert(field("e5", "h") == 22.0);
    assert(field("e6s", "h") == 20.0);
    assert(field("e7s", "h") == 50.0);

    // An inline child that produces no line boxes still takes the minimum
    // through the empty-items return of the inline path.
    assert(field("e8", "h") == 30.0);
}
