// Phase 1157, finding 1157: a run of a flex or grid container's own text that
// holds only white space is not rendered (as if `display: none`), whatever
// `white-space` says (CSS Flexbox 1 §4, CSS Grid 1 §4).
//
// `build_layout_tree` keeps whitespace-only text nodes when `white-space` is
// `pre`, `pre-wrap`, `pre-line`, or `break-spaces`. Before Phase 1157,
// `normalize_flex_children` and `normalize_grid_children` wrapped every
// in-flow `TextNode` run (other than an inline generated box) in an anonymous
// block item, turning preserved white space — alone, leading, trailing after
// an element, or between non-text items — into an item with a line box of its
// own.
//
// `normalize_flex_or_grid_children` now drops every whitespace-only raw text
// node that is not immediately preceded by a kept text run (preserving a
// trailing whitespace node that follows kept text, even across an out-of-flow
// box or collapsed comment, matching Chromium 158.0.8127.0).
//
// The oracle is Chromium 158.0.8127.0 (including every case named in
// docs/tasks/1151-white-space-alone-that-pre-keeps-is-a-flex-or-grid-item.md).
TEST(white_space_alone_in_flex_or_grid_is_no_item) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
  body { margin: 0; font: 16px/20px sans-serif; }
  .f { display: flex; }
  .g { display: grid; }
  .pre { white-space: pre; }
  .pw { white-space: pre-wrap; }
  .pl { white-space: pre-line; }
  .bs { white-space: break-spaces; }
  .lh { line-height: 30px; }
  .gap { column-gap: 20px; width: 240px; }
  .g3 { grid-template-columns: auto auto auto; }
  .ib { display: inline-block; white-space: pre; line-height: 30px; }
  .ibf { display: inline-flex; white-space: pre; line-height: 30px; }
  .ibg { display: inline-grid; white-space: pre; line-height: 30px; }
  .a { position: absolute; width: 0; height: 0; }
  .n { display: none; }
  .c { display: contents; }
  .box { width: 20px; height: 20px; }
</style>
<div id="t1" class="g pre"> </div>
<div id="t2" class="g pre lh"> </div>
<div id="t3" class="g pw lh"> </div>
<div id="t4" class="g pw lh">
</div>
<div id="t5" class="f pre lh"> </div>
<div id="t6" class="f bs lh">  	
 </div>
<div id="t7" class="f pl lh">
</div>
<div class="ib"><div id="t8" class="ibf">   </div></div>
<div class="ib"><div id="t9" class="ibg">   </div></div>
<div class="ib"><div id="t10" class="ibf">x</div></div>
<div class="ib"><div id="t11" class="ibg">x</div></div>
<div class="ib"><div id="t12" class="ibf">x     </div></div>
<div id="t13" class="f pre lh gap"> <div class="a"></div> <div class="box b"></div> </div>
<div id="t14" class="g pre lh gap g3">   <div class="box b"></div>   </div>
<div id="t15" class="f pre lh gap"><div class="box"></div>   <div class="box b"></div></div>
<div id="t16" class="g pre lh gap g3"><div class="box"></div>   <div class="box b"></div></div>
<div id="t16c" class="g pre lh gap g3"><div class="box"></div><div class="box b"></div></div>
<div id="t17" class="f pre lh gap">x<div class="a"></div>   <div class="box b"></div></div>
<div id="t18" class="f pre lh gap">x<span class="n">h</span>   <div class="box b"></div></div>
<div id="t19" class="f pre lh gap">x<!--c-->   <div class="box b"></div></div>
<div id="t19c" class="f pre lh gap">x   <div class="box b"></div></div>
<div id="t20" class="f pre lh gap"><span class="c">   </span><div class="box b"></div></div>
<div id="t21" class="f pre lh gap"><span>s</span>   <div class="box b"></div></div>
<div id="t21c" class="f pre lh gap"><span>s</span><div class="box b"></div></div>
<div id="t22" class="f pre lh">&nbsp;</div>
<div id="t23" class="g pre lh">&nbsp;</div>
<div id="t24" class="f pre lh"><div class="a"></div>   </div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var ids = ['t1','t2','t3','t4','t5','t6','t7','t8','t9','t10','t11','t12',
             't13','t14','t15','t16','t16c','t17','t18','t19','t19c','t20',
             't21','t21c','t22','t23','t24'];
  var out = [];
  for (var i = 0; i < ids.length; i++) {
    var id = ids[i];
    var el = document.getElementById(id);
    var r = el.getBoundingClientRect();
    var b = el.querySelector('.b');
    var br = b ? b.getBoundingClientRect() : null;
    out.push(id + ':w=' + (Math.round(r.width * 100) / 100) +
             ',h=' + (Math.round(r.height * 100) / 100) +
             (br ? ',bx=' + (Math.round((br.left - r.left) * 100) / 100) +
                   ',by=' + (Math.round((br.top - r.top) * 100) / 100) : ''));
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

    // Task rows: whitespace alone is dropped in grid and flex under pre,
    // pre-wrap, break-spaces, and pre-line (Chromium 158: all 0).
    for (const char* id : {"t1", "t2", "t3", "t4", "t5", "t6", "t7"}) {
        assert(field(id, "h") == 0.0);
    }

    // Inline-flex and inline-grid with whitespace alone take 0 width and 0 height
    // (before Phase 1157: non-zero width, h=30); with real text they wrap and size.
    assert(field("t8", "w") == 0.0 && field("t8", "h") == 0.0);
    assert(field("t9", "w") == 0.0 && field("t9", "h") == 0.0);
    assert(field("t10", "w") > 0.0 && field("t10", "h") == 30.0);
    assert(field("t11", "w") > 0.0 && field("t11", "h") == 30.0);
    assert(field("t12", "w") > field("t10", "w") + 10.0 && field("t12", "h") == 30.0);

    // Leading, trailing, out-of-flow-interleaved, and between-item whitespace
    // runs are dropped instead of taking a gap, column, or 30px line-height.
    assert(field("t13", "h") == 20.0 && field("t13", "bx") == 0.0 && field("t13", "by") == 0.0);
    assert(field("t14", "h") == 20.0 && field("t14", "bx") == 0.0 && field("t14", "by") == 0.0);
    assert(field("t15", "h") == 20.0 && field("t15", "bx") == 40.0 && field("t15", "by") == 0.0);
    assert(field("t16", "h") == 20.0 && field("t16", "bx") == field("t16c", "bx") && field("t16", "by") == 0.0);

    // Trailing whitespace separated from kept text only by an out-of-flow box,
    // display: none, or a DOM comment follows Chromium 158: out-of-flow splits
    // into a kept second item (2 gaps: t18.bx + 20), while display: none and
    // comments coalesce into the first item identically to plain "x   ".
    assert(field("t18", "h") == 30.0 && std::abs(field("t18", "bx") - field("t19c", "bx")) < 0.02);
    assert(field("t19", "h") == 30.0 && std::abs(field("t19", "bx") - field("t19c", "bx")) < 0.02);
    assert(field("t18", "bx") > field("t10", "w") + 20.0);
    assert(field("t17", "h") == 30.0 && std::abs((field("t17", "bx") - field("t18", "bx")) - 20.0) < 0.1);

    // Display: contents whitespace and whitespace after an inline element item
    // are dropped identically to controls with no whitespace node.
    assert(field("t20", "h") == 20.0 && field("t20", "bx") == 0.0);
    assert(std::abs(field("t21", "bx") - field("t21c", "bx")) < 0.02 && field("t21", "by") == 0.0);

    // Non-ASCII spaces (&nbsp;) are not collapsible document white space: kept.
    assert(field("t22", "h") == 30.0);
    assert(field("t23", "h") == 30.0);

    // An out-of-flow child plus preserved white space produces no rendered item.
    assert(field("t24", "h") == 0.0);

    std::printf("      [1157] white space alone under white-space: pre is no flex or grid item (24 cases): ok\n");
}
