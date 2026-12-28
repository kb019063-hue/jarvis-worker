// Phase 1226, finding 1226: a grid item whose raw `display` says
// `inline-block` was laid out at its shrink-to-fit width, and the grid's
// stretch then set the box to its area without laying the children again,
// so a block child's percentage width answered against the shrunken box
// (CSS Display 3 §2.7 blockifies the item; CSS Grid 1 §4 gives it the
// area).
//
// `layout_block`'s §10.3.9 shrink-to-fit ran for the item because the
// style still says `inline-block` — the computed display is blockified —
// and `layout_inline_formatting_context`'s did the same when the item's
// content was inline. An in-flow flex or grid item is a block-level box
// and fills the area its container's algorithm gave it; out-of-flow and
// floated boxes keep their shrink-to-fit (CSS 2.1 §10.3.7, §10.3.5), and
// `width: fit-content` keeps its formula.
//
// The oracle is Chromium 158.0.8127.0: every number below was measured
// there with the page and script this suite runs, via
// `tools/watch/chrome.sh`. The widths that end in a hundredth are the
// monospace advance's rounding — the engine answers the same
// hundredth — so those four are asserted within 0.02; every height and
// the declared widths are exact. Main fails the first block: the item's
// content stayed at the shrink-to-fit width (host height 125, child
// 27.67 against Chromium's 85 and 67.59).
TEST(a_grid_items_block_child_is_laid_out_at_its_shrink_to_fit_width) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
  body { margin: 0; font: 16px/20px monospace; }
</style>
<div style="width:160px"><div style="display:grid"><div id="h" style="display:inline-block;padding:2px;border:1px solid"><div id="g" style="width:40%;padding:3px">X X X</div>a<span style="display:block;width:17px;height:9px;margin:2px"></span>b</div></div></div>
<div style="width:160px" id="ctrl"><div id="h2" style="display:inline-block;padding:2px;border:1px solid"><div id="g2" style="width:40%;padding:3px">X X X</div>a<span style="display:block;width:17px;height:9px;margin:2px"></span>b</div></div>
<div style="width:160px"><div style="display:grid"><div id="a" style="display:inline-block"><span id="b" style="display:inline-block;width:40%;padding:2px">X X X</span></div></div></div>
<div style="display:flex;width:200px"><div id="c" style="display:inline-block;padding:2px;flex:1 1 0%"><div id="e" style="width:40%;padding:2px">X X X</div></div></div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var ids = ['h', 'g', 'h2', 'g2', 'a', 'b', 'c', 'e'];
  var out = [];
  for (var i = 0; i < ids.length; i++) {
    var r = document.getElementById(ids[i]).getBoundingClientRect();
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

    // The row's case: a 160px grid's `inline-block` item holding a block
    // child of `width: 40%`. Chromium 158 lays the item at its area first:
    // the host is 160 by 85 and the child answers 40% of the 154 content
    // box — 67.59 by 26. Main laid the item at its shrink-to-fit width
    // (60.17) and only set the box to the area afterwards, so the child
    // answered 40% of 54.17 — 27.67 by 66 — and the host grew to 125.
    assert(field("h", "w") == 160.0 && field("h", "h") == 85.0);
    assert(std::fabs(field("g", "w") - 67.59) < 0.02);
    assert(field("g", "h") == 26.0);

    // The non-grid control: the same box in a plain block is shrink-to-fit
    // in both engines (Chromium 158: 60.17 by 125, child 27.66 by 66), so
    // the fix did not move what §10.3.9 still answers outside an item.
    assert(std::fabs(field("h2", "w") - 60.17) < 0.02);
    assert(field("h2", "h") == 125.0);
    assert(std::fabs(field("g2", "w") - 27.66) < 0.02);
    assert(field("g2", "h") == 66.0);

    // The same guard on the inline path: an `inline-block` grid item whose
    // content is inline only — one atomic child with a percentage — lays at
    // its area too (Chromium 158: host 160 by 24, child 68 by 24). The
    // measure-before-children branch of §10.3.9 ran for it on main.
    assert(field("a", "w") == 160.0 && field("a", "h") == 24.0);
    assert(field("b", "w") == 68.0 && field("b", "h") == 24.0);

    // And on the flex side: an `inline-block` flex item given `flex: 1 1 0%`
    // in a 200px row is 200 wide, and its `width: 40%` child answers against
    // it (Chromium 158: 200 by 28, child 82.39 by 24). The container's
    // algorithm gave the item its main size; the §10.3.9 shrink overwrote it
    // on main.
    assert(field("c", "w") == 200.0 && field("c", "h") == 28.0);
    assert(std::fabs(field("e", "w") - 82.39) < 0.02);
    assert(field("e", "h") == 24.0);
}
