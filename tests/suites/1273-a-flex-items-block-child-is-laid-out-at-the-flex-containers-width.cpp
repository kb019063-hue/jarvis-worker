// Phase 1273, finding 1273: a flex item's block child was laid out at the
// flex container's width, a percentage inside the item resolved against the
// container, and a float in an item was not contained in the item's height
// (docs/tasks/990-a-flex-items-block-child-is-as-wide-as-the-flex-container.md).
//
// The flex algorithm lays every item out once at a probe width -- the
// container's width split across its items -- so that its margins, borders,
// padding and heights are known, and then gives the item its final main size
// by writing that width onto the box. Nothing laid the item's contents out
// again, so a block child of the item kept the container's width it had been
// given then (300px in a 300px row where the item itself was 38.53px), and a
// percentage inside the item resolved against that width too. The item is
// laid out again at its final size now, and the line's cross size reads the
// heights that gives. The flex algorithm's own width stands over the item's
// declared `width` in that second layout: a `width: 150px` item shrunk to
// 100px lays its contents out at 100px, where the declared width would take
// the box back to 150.
//
// And a flex item lays its contents out in an independent formatting context
// (CSS Flexbox 1 section 4): a float inside one is contained by it, and the
// item's auto height grows to the float's bottom, as an `overflow` box's
// does. The engine held that only for a box whose own style made an
// independent context (a float, an out-of-flow box, non-visible overflow, a
// flex or grid container, a table cell, an inline-block), so an item whose
// own line was 20px high over a 25px float was 20px high where Chromium 158
// gives 25.
//
// The oracle is Chromium 158.0.0, measured on 20 December 2026 with the
// install `tools/watch/chrome.sh` uses (`build/reference`). Every expected
// answer below is Chromium's. The page is seven hosts in a body of 800px
// with `font: 16px/20px monospace`, one after the other; each row reads the
// rectangle of one host's flex item and of a box inside it. No answer
// depends on the width of a glyph: every width here is the container's, the
// item's, or one a box declares -- `d1`'s own width is the only glyph-made
// number on the page, and its row reads its height first and leaves the
// width out.
//
// Still open, and not asserted here: a float in a *grid* item is not
// contained either (the same rule, on the row that has grid items), and an
// item that is a table keeps the contents the probe gave it, since a table
// takes its width from its columns. The row's own `justify-content:
// flex-end` case is `e1` below.
TEST(a_flex_items_block_child_is_laid_out_at_the_flex_containers_width) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 16px/20px monospace; }
.h { display: block; margin: 0 0 4px 0; }
.h .fill { width: 100px; }
/* 1: a block child of an item the flex algorithm grew */
#a { display: flex; width: 300px; }
#a > #a1 { flex-grow: 1; }
#ad { padding: 0 10px; height: 10px; }
/* 2: a percentage inside that item */
#b { display: flex; width: 300px; }
#b > #b1 { flex-grow: 1; }
#bd { width: 50%; height: 10px; }
/* 3: `width: 100%` inside it */
#c { display: flex; width: 300px; }
#c > #c1 { flex-grow: 1; }
#cd { width: 100%; height: 10px; }
/* 4: a float in an item */
#d { display: flex; width: 300px; }
#d1 > i { float: left; width: 10px; height: 25px; }
/* 5: an item that is itself a flex container, justified to the end */
#e { display: flex; width: 300px; }
#e > #e1 { display: flex; justify-content: flex-end; }
#eb { width: 40px; height: 10px; }
/* 6: an item whose own `width` the flex algorithm shrinks */
#f { display: flex; width: 200px; }
#f > #f1 { width: 150px; }
#f > #f2 { width: 150px; }
#fd { width: 100%; height: 10px; }
/* 7: control: an item nothing changes the width of */
#g { display: flex; width: 300px; }
#g > #g1 { width: 150px; }
#gd { width: 50%; height: 10px; }
</style>
<div class="h" id="a"><div id="a1"><div id="ad"></div></div><div class="fill"></div></div>
<div class="h" id="b"><div id="b1"><div id="bd"></div></div><div class="fill"></div></div>
<div class="h" id="c"><div id="c1"><div id="cd"></div></div><div class="fill"></div></div>
<div class="h" id="d"><div id="d1"><i></i>host</div></div>
<div class="h" id="e"><div id="e1"><div id="eb"></div></div></div>
<div class="h" id="f"><div id="f1"><div id="fd"></div></div><div id="f2"></div></div>
<div class="h" id="g"><div id="g1"><div id="gd"></div></div></div>
)HTML";

    // `d1` reads its height first: its width is the one number on the page
    // a glyph decides (the `host` beside the float), and a font that is a
    // hundredth out would fail a row that does not ask it.
    const char* const MEASURE = R"JS((function () {
  function rect(id) {
    var el = document.getElementById(id);
    if (!el) return "none";
    var r = el.getBoundingClientRect();
    return "l=" + r.left + ",t=" + r.top + ",w=" + r.width + ",h=" + r.height;
  }
  var d1 = document.getElementById("d1").getBoundingClientRect();
  var out = [];
  out.push("a1:" + rect("a1"));
  out.push("ad:" + rect("ad"));
  out.push("b1:" + rect("b1"));
  out.push("bd:" + rect("bd"));
  out.push("c1:" + rect("c1"));
  out.push("cd:" + rect("cd"));
  out.push("d:" + rect("d"));
  out.push("d1:h=" + d1.height + ",l=" + d1.left + ",t=" + d1.top);
  out.push("e1:" + rect("e1"));
  out.push("eb:" + rect("eb"));
  out.push("f1:" + rect("f1"));
  out.push("fd:" + rect("fd"));
  out.push("g1:" + rect("g1"));
  out.push("gd:" + rect("gd"));
  return out.join("\n");
})())JS";

    const char* const EXPECTED[] = {
        "a1:l=0,t=0,w=200,h=10",
        "ad:l=0,t=0,w=200,h=10",
        "b1:l=0,t=14,w=200,h=10",
        "bd:l=0,t=14,w=100,h=10",
        "c1:l=0,t=28,w=200,h=10",
        "cd:l=0,t=28,w=200,h=10",
        "d:l=0,t=42,w=300,h=25",
        "d1:h=25,l=0,t=42",
        "e1:l=0,t=71,w=40,h=10",
        "eb:l=0,t=71,w=40,h=10",
        "f1:l=0,t=85,w=100,h=10",
        "fd:l=0,t=85,w=100,h=10",
        "g1:l=0,t=99,w=150,h=10",
        "gd:l=0,t=99,w=75,h=10",
    };

    // A document that holds this page and nothing else: the page `TestPage`
    // loads for itself would leave a second `html` element behind, which the
    // layout does not build.
    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    const std::string got = page.js.eval(MEASURE).to_string();

    // The line of `got` that begins `name:`.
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

    int wrong = 0;
    int asked = 0;
    for (const char* expected : EXPECTED) {
        const std::string want(expected);
        const std::string name = want.substr(0, want.find(':'));
        const std::string line = line_of(name);
        ++asked;
        if (line.empty()) {
            std::cerr << "flex item size: " << name << ": the page has no such row\n";
            ++wrong;
            continue;
        }
        // The fields of `want` are a prefix of the fields of `line`: a field
        // `want` leaves out is not asked.
        if (line.size() < want.size() || line.compare(0, want.size(), want) != 0) {
            std::cerr << "flex item size: " << name << ": got " << line.substr(name.size() + 1) << ", want "
                      << want.substr(name.size() + 1) << "\n";
            ++wrong;
        }
    }
    std::cerr << "flex item size: " << (asked - wrong) << " of " << asked << " rows answered as Chromium 158\n";
    assert(wrong == 0);
}
