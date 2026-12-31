// Phase 1751, finding 1751: a close-quote at quote depth 0 paints
// nothing, and the quotes property is read. CSS Generated Content 3
// section 2.4: open-quote inserts the opening string of the pair for
// the current depth and deepens it, close-quote shallows it and inserts
// that pair's closing string (at depth 0 it inserts nothing),
// no-open-quote/no-close-quote move the depth only, and `quotes: none`
// inserts nothing while the depth still moves. The depth is the
// document's, in the order generated boxes are laid out — it is not
// scoped per element.
//
// Here every quote keyword evaluated to a straight `"` (or nothing):
// `content: close-quote` alone gave its block a 12px line where
// Chromium 158.0.0.0 gives none, and a page's `quotes` strings were
// never inserted at all. All expectations below are Chromium 158's on
// this page (`tools/watch/chrome.sh`), in document order, so the depth
// each case starts at is the depth the cases before it left:
//
//   a close-quote            depth 0: nothing          -> 0px host
//   b open-quote             depth 0 -> 1              -> 12px host
//   c close-quote            closes b's                -> 12px host
//   d close-quote            depth 0 again: nothing    -> 0px host
//   e quotes AA/B CCC/D, open open                     -> 5 glyphs, depth 2
//   f close close (auto)                               -> 2 glyphs, depth 0
//   g quotes AA/BB, open open open                     -> 6 glyphs (past the
//      last pair the last pair is used again), depth 3
//   h quotes none, open close                          -> 0 glyphs, depth 3
//   i close x4 (auto)                                  -> 3 glyphs, depth 0
//      (only 3: h's depth still moved under `none`)
//   j quotes on the ::before itself, open              -> 4 glyphs
//   k1 quotes inherited from its parent, open          -> 3 glyphs
//
// Inline-block widths are asserted in glyphs (the used width over a
// one-glyph reference box's), so no font metric is copied into the
// expectations.
TEST(a_close_quote_at_depth_zero_paints_and_quotes_is_read) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 16px/12px monospace }
.h { width: 300px }
#a::before { display: block; content: close-quote }
#b::before { display: block; content: open-quote }
#c::before { display: block; content: close-quote }
#d::before { display: block; content: close-quote }
.ib::before { display: inline-block }
#e { quotes: "AA" "B" "CCC" "D" }
#e::before { content: open-quote open-quote }
#f::before { content: close-quote close-quote }
#g { quotes: "AA" "BB" }
#g::before { content: open-quote open-quote open-quote }
#h { quotes: none }
#h::before { content: open-quote close-quote }
#i::before { content: close-quote close-quote close-quote close-quote }
#j::before { quotes: "AAAA" "B"; content: open-quote }
#k { quotes: "AAA" "B" }
#k1::before { content: open-quote }
#ref::before { content: "x" }
</style>
<div class="h" id="a"></div><div class="h" id="b"></div><div class="h" id="c"></div><div class="h" id="d"></div>
<div class="h ib" id="e"></div><div class="h ib" id="f"></div><div class="h ib" id="g"></div><div class="h ib" id="h"></div><div class="h ib" id="i"></div><div class="h ib" id="j"></div>
<div class="h" id="k"><span class="ib" id="k1"></span></div>
<div class="ib" id="ref"></div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var out = [];
  var u = parseFloat(getComputedStyle(document.getElementById('ref'), '::before').width);
  ['a','b','c','d'].forEach(function (id) {
    var el = document.getElementById(id);
    var cs = getComputedStyle(el, '::before');
    out.push(id + ':' + el.getBoundingClientRect().height + ' ' + cs.width + ' ' + cs.height);
  });
  ['e','f','g','h','i','j','k1'].forEach(function (id) {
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

    // A close-quote at depth 0 inserts nothing; an open-quote before it
    // is closed across elements, the depth being the document's.
    assert(line("a") == "a:0 300px 0px");
    assert(line("b") == "b:12 300px 12px");
    assert(line("c") == "c:12 300px 12px");
    assert(line("d") == "d:0 300px 0px");

    // The quotes property's pairs, the last pair reused past its depth,
    // and `none` inserting nothing while the depth still moves.
    assert(line("e") == "e:5 12px");
    assert(line("f") == "f:2 12px");
    assert(line("g") == "g:6 12px");
    assert(line("h") == "h:0 0px");
    assert(line("i") == "i:3 12px");

    // `quotes` on the pseudo-element itself, and inherited by it.
    assert(line("j") == "j:4 12px");
    assert(line("k1") == "k1:3 12px");
}
