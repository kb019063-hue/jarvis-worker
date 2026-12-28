// Phase 1181, finding 1181: an `inline-flex` or `inline-grid` box is laid
// out as an atomic inline-level box, not as a block-level one (CSS Display 3
// §2.1, §2.4; CSS Flexbox 1 §3; CSS Grid 1 §3).
//
// The engine's `Display` had no inline form of `flex` and `grid`: the parser
// read `inline-flex` as `Flex` and `inline-grid` as `Grid`, so `layout_flex`
// and `layout_grid` gave the container the containing block's width whenever
// its own was `auto`, whatever its outside display was, and the box split its
// parent's line instead of sitting on it. Phase 1181 adds
// `Display::InlineFlex`/`Display::InlineGrid`, keeps `is_flex()`/`is_grid()`
// true for them (they lay out as a flex/grid formatting context), lets the
// line predicates (`is_block_level_box`, `establishes_ifc`,
// `collect_items`, the atomic walks) treat them as atomic inline-level boxes,
// and makes `layout_flex`/`layout_grid` shrink an inline-level auto width to
// fit (CSS 2.1 §10.3.9), as `layout_block` does for `inline-block`.
//
// The oracle is Chromium 158.0.8127.0: every number below was measured
// there with the page and script this suite runs, via
// `tools/watch/chrome.sh`. The width cases are the ones the row pins
// (docs/tasks/990-an-inline-flex-or-inline-grid-box-is-laid-out-as-a-block-level-box.md):
// `300px` against `6.03px`, and `300px` against `19.28px` for the box with
// an inline `::before`. The engine's monospace advance for these strings
// rounds a hundredth under Chromium's — the `inline-block` control measures
// the same 6.02 against Chromium's 6.03 — so the text widths are asserted
// within 0.02; the declared widths and every line-height number are exact.
//
// The first half is the row's shape for a line that *holds* such a box: the
// block's `line-height: 20px` strut is at least as high as the line (CSS
// 2.1 §10.8.1), which is what putting the box on the line gives, where the
// block-level layout answered with the box alone.
TEST(inline_flex_and_inline_grid_are_laid_out_as_block_level_boxes) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
  body { margin: 0; font: 16px/20px monospace; }
  .w { font: 10px/12px monospace; }
  .cell { width: 300px; }
  #k { font-size: 16px; }
  #k::before { content: "x"; }
  .strut { line-height: 20px; }
  .box { line-height: 1; font-size: 16px; }
</style>
<div class="strut"><div id="r1" class="box" style="display:inline-flex">text</div></div>
<div id="n1">after</div>
<div class="strut"><div id="r2" class="box" style="display:inline-flex"><div>d</div></div></div>
<div id="n2">after</div>
<div class="strut"><div id="r3" class="box" style="display:inline-grid"><div>d</div></div></div>
<div id="n3">after</div>
<div class="strut"><div id="r4" class="box" style="display:inline-block">text</div></div>
<div id="n4">after</div>
<div class="w">
<div class="cell"><div id="a" style="display:inline-flex">x</div></div>
<div class="cell"><div id="b" style="display:inline-grid">x</div></div>
<div class="cell"><div id="c" style="display:inline-flex"><span>s</span></div></div>
<div class="cell"><div id="d" style="display:inline-flex">x</div>tail</div>
<div class="cell"><div id="e" style="display:flex">x</div></div>
<div class="cell"><div id="f" style="display:inline-flex;width:40px">x</div></div>
<div class="cell"><div id="g" style="display:inline-flex;max-width:4px">x</div></div>
<div class="cell"><div id="h" style="display:inline-block">x</div></div>
<div class="cell"><div id="k" style="display:inline-flex"><span>a</span></div></div>
<div style="display:flex;width:200px"><div id="e16" style="display:inline-flex;flex:1 1 0%"><div style="width:20px;height:14px"></div></div><div id="e17" style="display:inline-grid;flex:1 1 0%"><div style="width:30px;height:18px"></div></div></div>
</div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var ids = ['r1', 'n1', 'r2', 'n2', 'r3', 'n3', 'r4', 'n4',
             'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'k'];
  var out = [];
  for (var i = 0; i < ids.length; i++) {
    var r = document.getElementById(ids[i]).getBoundingClientRect();
    out.push(ids[i] + ':w=' + (Math.round(r.width * 100) / 100) +
             ',t=' + (Math.round(r.top * 100) / 100) +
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

    // A line that holds an `inline-flex`, an `inline-grid` or the
    // `inline-block` control, in a block of `line-height: 20px` with the box
    // at `line-height: 1` and a 16px font (Chromium 158: the box is 16 high,
    // the block under it starts at 20 — the strut's line, CSS 2.1 §10.8.1).
    // Before Phase 1181 the box was a block-level one: its own height was the
    // line and the next block started at 16.
    assert(field("r1", "w") == 38.53 && field("r1", "t") == 2.0 && field("r1", "h") == 16.0);
    assert(field("n1", "t") == 20.0 && field("n1", "h") == 20.0);
    assert(field("r2", "t") == 42.0 && field("r2", "h") == 16.0);
    assert(field("n2", "t") == 60.0 && field("n2", "h") == 20.0);
    assert(field("r3", "t") == 82.0 && field("r3", "h") == 16.0);
    assert(field("n3", "t") == 100.0 && field("n3", "h") == 20.0);
    assert(field("r4", "t") == 122.0 && field("r4", "h") == 16.0);
    assert(field("n4", "t") == 140.0 && field("n4", "h") == 20.0);
    // The box's own width is its content's: `text` at 16px monospace is
    // 38.53 in both, and the one-word grid box 9.64 (9.63 here — the font
    // advance's hundredth, as for `a` below).
    assert(std::fabs(field("r2", "w") - 9.64) < 0.02);
    assert(std::fabs(field("r3", "w") - 9.64) < 0.02);
    assert(field("r4", "w") == 38.53);

    // The row's four width cases, in a block 300px wide with font
    // 10px/12px monospace: the box is as wide as its content, not as the
    // containing block (Chromium 158: 6.03; before Phase 1181: 300).
    assert(std::fabs(field("a", "w") - 6.03) < 0.02);
    assert(std::fabs(field("b", "w") - 6.03) < 0.02);
    assert(std::fabs(field("c", "w") - 6.03) < 0.02);
    assert(std::fabs(field("d", "w") - 6.03) < 0.02);
    // The cells stack: each box sits on its own line of the 12px line-height
    // (Chromium 158: tops 160, 172, 184).
    assert(field("a", "t") == 160.0 && field("b", "t") == 172.0 &&
           field("c", "t") == 184.0);

    // A block-level flex container keeps the containing block's width, an
    // inline-level one with a declared width keeps that, and `max-width`
    // clamps the shrink-to-fit result (Chromium 158: 300, 40, 4).
    assert(field("e", "w") == 300.0);
    assert(field("f", "w") == 40.0);
    assert(field("g", "w") == 4.0);

    // The `inline-block` control measures what `inline-flex` measures: both
    // 6.03 in Chromium, 6.02 here (the font advance's hundredth).
    assert(std::fabs(field("h", "w") - 6.03) < 0.02);
    assert(std::fabs(field("h", "w") - field("a", "w")) < 0.01);

    // The row's third case: an `inline-flex` holding `<span>a</span>` with an
    // inline `::before` of `content: "x"` is as wide as the two runs — 19.28
    // in Chromium 158, against 300 before Phase 1181.
    assert(std::fabs(field("k", "w") - 19.28) < 0.02);

    // A flex item that declares `inline-flex` or `inline-grid` is
    // blockified (CSS Display 3 §2.7): Chromium 158 answers `flex` and
    // `grid` for the two, and the container's algorithm gives each item
    // `flex: 1 1 0%` in a 200px row its main size — 100, not the 20 or 30
    // its own content measures. Main fails both halves: Phase 1158's
    // shrink-to-fit runs before the item's own layout and overwrites the
    // assigned width, and the read path does not blockify an element.
    const std::string items = page.js.eval(R"JS((function () {
  var out = [];
  ['e16', 'e17'].forEach(function (id) {
    var el = document.getElementById(id);
    out.push(id + ':w=' + (Math.round(el.getBoundingClientRect().width * 100) / 100));
    out.push(id + ':d=' + getComputedStyle(el).display);
  });
  return out.join('\n') + '\n';
})())JS").to_string();
    assert(items.find("e16:w=100\n") != std::string::npos);
    assert(items.find("e17:w=100\n") != std::string::npos);
    assert(items.find("e16:d=flex\n") != std::string::npos);
    assert(items.find("e17:d=grid\n") != std::string::npos);
}
