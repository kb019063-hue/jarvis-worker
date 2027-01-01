// Phase 1789, finding 1789: a `counters()` that names no counter in
// scope renders the nonexistent-counter value, formatted in the style
// asked, as `counter()` of the same name does. It does not evaluate to
// nothing: Chromium 158.0.0.0 lays out that value, so an inline-block
// generated box of the list is one glyph wide there (9.64062px at
// `font: 16px/12px monospace`, identical to its `counter(cup)` and to a
// literal "0") where an empty list measures 0px, and the block form
// takes a 12px line where `content: ""` takes none. This is Phase
// 1655's mend, lost when its lot was reverted whole (3cd387b45); the
// kept-empty-text half of that phase is already on main (Phase 1751),
// so what is restored here is the evaluation itself.
//
// All expectations below are Chromium 158's on this page
// (`tools/watch/chrome.sh`), in document order:
//
//   a counters(cup, ".") block, no such counter   -> 12px line, 300px/12px
//   b counter(cup) block (the control)            -> the same
//   c "" block (the control)                      -> no line, 300px/0px
//   d counters(cup, ".", upper-alpha) block       -> 12px line
//   e counters(cup, ".", none) block              -> styled as nothing:
//                                                    no line, 300px/0px
//   f no-open-quote counters() no-close-quote     -> 12px line
//   g counters(cup, ".") inline, empty host       -> the host takes the
//                                                    line (12px); the
//                                                    inline box itself
//                                                    still answers auto
//   h counters(c, ".") with c reset to 2          -> 12px line (control)
//   i counters(cup, ".") on ::after, block        -> 12px line
//
// Inline-block widths are asserted in glyphs (the used width over a
// one-glyph reference box's), so no font metric is copied into the
// expectations:
//
//   j counters(cup, ".") inline-block             -> 1 glyph
//   k counter(cup) inline-block (the control)     -> 1 glyph
//   l counters(cup, ".") "x" inline-block         -> 2 glyphs
//   m "x" counters(cup, ".") inline-block         -> 2 glyphs
//   n "x" inline-block (the control)              -> 1 glyph
TEST(a_counters_naming_no_counter_gives_its_box_a_line) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 16px/12px monospace }
.h { width: 300px }
#a::before { display: block; content: counters(cup, ".") }
#b::before { display: block; content: counter(cup) }
#c::before { display: block; content: "" }
#d::before { display: block; content: counters(cup, ".", upper-alpha) }
#e::before { display: block; content: counters(cup, ".", none) }
#f::before { display: block; content: no-open-quote counters(cup, ".") no-close-quote }
#g::before { content: counters(cup, ".") }
#h { counter-reset: c 2 }
#h::before { display: block; content: counters(c, ".") }
#i::after { display: block; content: counters(cup, ".") }
.ib::before { display: inline-block }
#j::before { content: counters(cup, ".") }
#k::before { content: counter(cup) }
#l::before { content: counters(cup, ".") "x" }
#m::before { content: "x" counters(cup, ".") }
#n::before { content: "x" }
#ref::before { content: "x" }
</style>
<div class="h" id="a"></div><div class="h" id="b"></div><div class="h" id="c"></div>
<div class="h" id="d"></div><div class="h" id="e"></div><div class="h" id="f"></div>
<div class="h" id="g"></div><div class="h" id="h"></div><div class="h" id="i"></div>
<div class="h ib" id="j"></div><div class="h ib" id="k"></div><div class="h ib" id="l"></div>
<div class="h ib" id="m"></div><div class="h ib" id="n"></div><div class="ib" id="ref"></div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var out = [];
  var u = parseFloat(getComputedStyle(document.getElementById('ref'), '::before').width);
  ['a','b','c','d','e','f','g','h'].forEach(function (id) {
    var el = document.getElementById(id);
    var cs = getComputedStyle(el, '::before');
    out.push(id + ':' + el.getBoundingClientRect().height + ' ' + cs.width + ' ' + cs.height);
  });
  var eli = document.getElementById('i');
  var csi = getComputedStyle(eli, '::after');
  out.push('i:' + eli.getBoundingClientRect().height + ' ' + csi.width + ' ' + csi.height);
  ['j','k','l','m','n'].forEach(function (id) {
    var el = document.getElementById(id);
    var cs = getComputedStyle(el, '::before');
    out.push(id + ':' + Math.round(parseFloat(cs.width) / u) + ' ' + cs.height);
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

    // No counter of that name in scope: the nonexistent-counter value
    // in the style asked, exactly as `counter()` gives it. An empty
    // string (c) and a `none`-styled value (e) are the controls that
    // take no line.
    assert(line("a") == "a:12 300px 12px");
    assert(line("b") == "b:12 300px 12px");
    assert(line("c") == "c:0 300px 0px");
    assert(line("d") == "d:12 300px 12px");
    assert(line("e") == "e:0 300px 0px");
    assert(line("f") == "f:12 300px 12px");

    // Inline, the counters() still lays its value out: the empty host
    // takes the line, while the inline box answers auto/auto.
    assert(line("g") == "g:12 auto auto");

    // A counter that is in scope is joined as before, on either pseudo.
    assert(line("h") == "h:12 300px 12px");
    assert(line("i") == "i:12 300px 12px");

    // One glyph for the value, two beside an "x" -- never nothing.
    assert(line("j") == "j:1 12px");
    assert(line("k") == "k:1 12px");
    assert(line("l") == "l:2 12px");
    assert(line("m") == "m:2 12px");
    assert(line("n") == "n:1 12px");
}
