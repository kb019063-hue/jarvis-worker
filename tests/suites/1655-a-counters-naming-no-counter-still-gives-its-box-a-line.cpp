// Phase 1655, finding 1655: a generated box whose content list holds a
// `counters()` that names no counter in scope still has its line.
// Evaluating `counters(c, ".")` with no counter `c` in scope gave the
// empty string here, so the generated box laid out no text: a block-level
// `::before { content: counters(c, ".") }` of a 300px host in
// `font: 16px/12px monospace` gave a 0px host and `auto`/`auto` used
// sizes, where Chromium 158.0.0 gives a 12px host and `300px`/`12px` —
// the same as its `counter(c)` beside it, which renders the
// nonexistent-counter value `0` (CSS Lists 3). Chromium lays that `0`
// out here too: an inline-block or flex-item generated box of the same
// list is a one-glyph width there (9.64062px at this font), where an
// empty string measures 0px (measured, not asserted: the width is the
// font's). So `counters()` over no in-scope counter renders the
// nonexistent-counter value, in the style asked, as `counter()` does.
//
// Evaluation therefore runs against the layout's counters in the order
// they were pushed — outer scopes first — which is also the order a
// `counters()` joins nested values by. A list that still evaluates to
// nothing (a `none` style, `no-open-quote` alone) keeps its empty text
// for the used-size reader, which answers `300px`/`0px` for it — Chromium
// 158's answer — instead of `auto`.
//
// The neighbours delimit it, all measured in Chromium 158 the same way
// (the page and script this suite runs, through
// `tools/watch/chrome.sh`): `content: ""` is genuinely empty (0px host,
// `300px`/`0px` used), an `attr()` that is not there is the empty string
// (0px), an open-quote at quote depth 0 with empty quotes is 0px, and a
// `counters()` beside an empty string still takes its line.
//
// Not asked here: an open-quote at depth 0 painting where Chromium
// paints nothing — row 126's next bullet, not this phase's.
TEST(a_counters_naming_no_counter_still_gives_its_box_a_line) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 16px/12px monospace; }
.h { width: 300px; }
.h::before { display: block; }
#a::before { content: counters(c, ".") }
#b::before { content: counter(c) }
#c::before { content: "" }
#d { counter-reset: c 5 }
#d::before { content: counters(c, ".") }
#e::before { content: counters(c, "."); display: inline }
#f::before { content: "x" counters(c, ".") "y" }
#g::before { content: "" counters(nope, ".") }
#h::before { content: counters(nope, ".", upper-roman) }
#i::before { content: counters(nope, ".") counters(alsonope, "-") }
#j::before { content: no-open-quote }
#k { display: grid }
#k::before { content: counters(nope, "."); display: inline }
#l::before { content: counters(nope, "."); height: 30px }
</style>
<div class="h" id="a"></div>
<div class="h" id="b"></div>
<div class="h" id="c"></div>
<div class="h" id="d"></div>
<div class="h" id="e"></div>
<div class="h" id="f"></div>
<div class="h" id="g"></div>
<div class="h" id="h"></div>
<div class="h" id="i"></div>
<div class="h" id="j"></div>
<div class="h" id="k">t</div>
<div class="h" id="l"></div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var out = [];
  ['a','b','c','d','e','f','g','h','i','j','k','l'].forEach(function (id) {
    var el = document.getElementById(id);
    var cs = getComputedStyle(el, '::before');
    out.push(id + ':' + el.getBoundingClientRect().height + ' ' + cs.width + ' ' + cs.height);
  });
  return out.join('\n');
})())JS";

    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    const std::string got = page.js.eval(MEASURE).to_string();

    const auto line = [&](const char* id) -> std::string {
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
    };

    // The defect: a counters() naming no counter, in its shapes.
    assert(line("a") == "a:12 300px 12px");
    assert(line("g") == "g:12 300px 12px");
    assert(line("h") == "h:12 300px 12px");
    assert(line("i") == "i:12 300px 12px");
    assert(line("k") == "k:24 300px 12px");
    assert(line("l") == "l:30 300px 30px");

    // The controls Chromium gives and main already had.
    assert(line("b") == "b:12 300px 12px");
    assert(line("c") == "c:0 300px 0px");
    assert(line("d") == "d:12 300px 12px");
    assert(line("e") == "e:12 auto auto");
    assert(line("f") == "f:12 300px 12px");
    assert(line("j") == "j:0 300px 0px");
}
