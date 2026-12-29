// Phase 1631, finding 1631: an inline element that is a child of a flex or
// grid container is one item (blockified, CSS Display 3 §2.7; CSS Flexbox 1
// §4; CSS Grid 1 §4), even when its build was split around a block-level
// child (CSS 2.1 §9.2.1.1). Before this phase the split pieces and the lifted
// block became separate flex items side by side: in a 300px cell with
// `font: 10px/12px monospace`, an `inline-flex` holding
// `<span>before<div style="height:30px">in</div>after</span>` was 78.27px
// wide and 30px high here (three items in a row), where the browser lays
// one item 36.12px wide and 54px high (a 12px line, the 30px block, a 12px
// line). The simple form -- `<span>s</span>` alone in the container -- has
// answered the browser's 12px since Phase 1276 blockified the item; this
// suite pins that as a control and asks the split forms the row's
// height-through-an-inline-element question in the shapes that were left.
// Widths are the engine's own text widths rounded to two decimals (the
// 36.12/30.10/24.08 of the runs at this font); every height is exact.
TEST(a_split_inline_element_is_one_flex_or_grid_item) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
  body { margin: 0; font: 10px/12px monospace; }
  .cell { width: 300px; }
</style>
<div class="cell"><div id="simple" style="display:inline-flex"><span id="simplespan">s</span></div></div>
<div class="cell"><div id="split" style="display:inline-flex"><span id="splitspan">before<div id="splitdiv" style="height:30px">in</div>after</span></div></div>
<div class="cell"><div id="gsplit" style="display:inline-grid"><span id="gsplitspan">before<div id="gsplitdiv" style="height:30px">in</div>after</span></div></div>
<div class="cell"><div id="lead" style="display:inline-flex"><span id="leadspan"><div id="leaddiv" style="height:30px">in</div>after</span></div></div>
<div class="cell"><div id="trail" style="display:inline-flex"><span id="trailspan">before<div id="traildiv" style="height:30px">in</div></span></div></div>
<div class="cell"><div id="nest" style="display:inline-flex"><span id="nestspan"><b>bold<div id="nestdiv" style="height:30px">in</div>tail</b></span></div></div>
<div class="cell"><div id="siblings" style="display:inline-flex"><span id="sibbefore">before</span><div id="sibdiv" style="height:30px">in</div><span id="sibafter">after</span></div></div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  function r(id) { return document.getElementById(id).getBoundingClientRect(); }
  function n(v) { return Math.round(v * 100) / 100; }
  function box(id) {
    var b = r(id);
    return id + ':w=' + n(b.width) + ',h=' + n(b.height);
  }
  function dy(id, base) { return id + ':dy=' + n(r(id).top - r(base).top); }
  var out = [
    box('simple'), box('simplespan'),
    box('split'), box('splitspan'), dy('splitdiv', 'split'),
    box('gsplit'), box('gsplitspan'), dy('gsplitdiv', 'gsplit'),
    box('lead'), box('leadspan'), dy('leaddiv', 'lead'),
    box('trail'), box('trailspan'), dy('traildiv', 'trail'),
    box('nest'), box('nestspan'), dy('nestdiv', 'nest'),
    box('siblings'), dy('sibdiv', 'siblings')
  ];
  return out.join('\n');
})())JS";

    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    const std::string got = page.js.eval(MEASURE).to_string();

    const auto field = [&](const char* id, const char* key) -> double {
        const std::string line = [&]() -> std::string {
            const std::string prefix = std::string(id) + ":";
            std::size_t at = 0;
            while (at < got.size()) {
                std::size_t end = got.find('\n', at);
                std::string row = got.substr(at, end == std::string::npos ? std::string::npos : end - at);
                if (row.compare(0, prefix.size(), prefix) == 0) return row;
                if (end == std::string::npos) break;
                at = end + 1;
            }
            assert(false && "missing test row");
            return {};
        }();
        const std::string needle = std::string(key) + "=";
        const std::size_t k = line.find(needle);
        assert(k != std::string::npos);
        return std::stod(line.substr(k + needle.size()));
    };

    // Control (Phase 1276): the unsplit inline item answers its 12px line.
    assert(field("simple", "h") == 12.0 && field("simplespan", "h") == 12.0);

    // The split item is one item: 12 + 30 + 12 high, as wide as its widest
    // line, and the lifted block stands 12px into it. The element's own
    // rectangle is the item's.
    assert(field("split", "w") == 36.12 && field("split", "h") == 54.0);
    assert(field("splitspan", "w") == 36.12 && field("splitspan", "h") == 54.0);
    assert(field("splitdiv", "dy") == 12.0);
    assert(field("gsplit", "w") == 36.12 && field("gsplit", "h") == 54.0);
    assert(field("gsplitspan", "w") == 36.12 && field("gsplitspan", "h") == 54.0);
    assert(field("gsplitdiv", "dy") == 12.0);

    // Leading and trailing blocks: the item is the block and its one line.
    assert(field("lead", "w") == 30.1 && field("lead", "h") == 42.0);
    assert(field("leadspan", "w") == 30.1 && field("leadspan", "h") == 42.0);
    assert(field("leaddiv", "dy") == 0.0);
    assert(field("trail", "w") == 36.12 && field("trail", "h") == 42.0);
    assert(field("trailspan", "w") == 36.12 && field("trailspan", "h") == 42.0);
    assert(field("traildiv", "dy") == 12.0);

    // A split inside a nested inline element is still the one outer item.
    assert(field("nest", "w") == 24.08 && field("nest", "h") == 54.0);
    assert(field("nestspan", "w") == 24.08 && field("nestspan", "h") == 54.0);
    assert(field("nestdiv", "dy") == 12.0);

    // Control: three separate children of the container stay three items
    // in a row; grouping by adjacency alone would wrongly merge them.
    assert(field("siblings", "w") == 78.27 && field("siblings", "h") == 30.0);
    assert(field("sibdiv", "dy") == 0.0);
}
