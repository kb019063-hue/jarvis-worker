// Phase 1135, finding 1135: a grid container's own text was laid out as a bare
// text box, whose height is `font-size * 1.25` (`LayoutBox::layout_text`) —
// the font's normal line height, whatever the container's `line-height` said.
// `display: grid` with `line-height: 30px` and the text `x` was a 12.5px item
// where Chromium 158 gives 30px, and beside a 12px block child 24.5px against
// 24px.
//
// `normalize_grid_children` now wraps each run of a grid container's text in
// an anonymous block item, as `normalize_flex_children` does for a flex
// container (CSS Grid 1 section 4, the same anonymous-item rule). The wrapper
// is a block container, so the run is laid out as the line boxes it is, at the
// container's used `line-height`.
//
// The oracle is Chromium 158.0.8127.0, the answers the task records
// (docs/tasks/990-a-flex-or-grid-container-lays-raw-text-out-at-line-height-normal.md):
// 12, 30 and 24 for the three hosts it names. The other two rows are the same
// rule read two ways: a block element between two runs of text, and a
// `line-height` of 20px. Phase 990's `x5`, `x7`, `x11`, `x12` and `x13` rows
// carried a `>` tolerance on the height for exactly this raw-text excess; they
// are exact now (54, 60, 83, 53, 53), which is what that suite's own note
// records as the browser's.
//
// Still open, and not asserted here: an inline *element* that is a grid item
// (`<span style="line-height:40px">x</span>` in a grid host) is 12.5px here
// where the browser gives 40px. That is the blockification of an inline item —
// its computed `display` stays `inline` and it has no rectangle a script can
// read — which is the flex item's gap as well
// (docs/tasks/980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md),
// not this raw-text one.
TEST(a_grid_container_lays_its_raw_text_out_at_its_line_height) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 10px/12px monospace; }
.c { width: 300px; }
#g1 { display: grid }
#g2 { display: grid; line-height: 30px }
#g3 { display: grid }
#g4 { display: grid }
#g5 { display: grid; line-height: 20px }
</style>
<div class="c"><div id="g1">x</div></div>
<div class="c"><div id="g2">x</div></div>
<div class="c"><div id="g3"><div style="height:12px"></div>x</div></div>
<div class="c"><div id="g4">a<span style="display:block;width:17px;height:9px;margin:2px"></span>b</div></div>
<div class="c"><div id="g5">one two three</div></div>
)HTML";
    const char* const MEASURE = R"JS((function () {
  var ids = ['g1', 'g2', 'g3', 'g4', 'g5'];
  var out = [];
  for (var i = 0; i < ids.length; i++) {
    var r = document.getElementById(ids[i]).getBoundingClientRect();
    out.push(ids[i] + ':h=' + (Math.round(r.height * 1000) / 1000) +
             ',w=' + (Math.round(r.width * 1000) / 1000));
  }
  return out.join('\n');
})())JS";

    // A document that holds this page and nothing else: the page `TestPage`
    // loads for itself would leave a second `html` element behind, which the
    // layout does not build.
    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    const std::string got = page.js.eval(MEASURE).to_string();

    const auto line_of = [&](const std::string& name) {
        const std::string prefix = name + ":";
        std::size_t at = 0;
        while (at < got.size()) {
            const std::size_t end = got.find('\n', at);
            const std::string line = got.substr(at, end == std::string::npos ? std::string::npos : end - at);
            if (line.compare(0, prefix.size(), prefix) == 0) return line;
            if (end == std::string::npos) break;
            at = end + 1;
        }
        return std::string();
    };
    const auto height_of = [&](const std::string& name) {
        const std::string line = line_of(name);
        const std::size_t at = line.find("h=");
        if (at == std::string::npos) return std::string();
        const std::size_t comma = line.find(',', at);
        return line.substr(at + 2, comma == std::string::npos ? std::string::npos : comma - at - 2);
    };

    // The three the task names, and the two readings beside them.
    assert(height_of("g1") == "12");     // the container's own line-height
    assert(height_of("g2") == "30");     // `line-height: 30px` reaches the run
    assert(height_of("g3") == "24");     // a 12px block child and a 12px run
    assert(height_of("g4") == "37");     // 12 + (9 + 2 + 2) + 12
    assert(height_of("g5") == "20");     // `line-height: 20px`, one line
    // A grid container is still 300px wide: the wrapper is a block item, and
    // the anonymous block takes the column's width.
    assert(line_of("g1").find("w=300") != std::string::npos);
    std::printf("      [1135] a grid container's raw text is a line box at its own line-height: 12, 30, 24, 37, 20\n");
}
