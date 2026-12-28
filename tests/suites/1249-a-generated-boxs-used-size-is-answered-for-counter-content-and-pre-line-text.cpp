// Phase 1249, finding 1249: `getComputedStyle(el, "::before").width` and
// `.height` answered `auto` for a block-level generated box whose `content`
// is `counter(c)`, `counters(c, ".")`, `open-quote`, `"a" counter(c) "b"` or
// `var(--x)`, and `12px` for `content: "a\A b"; white-space: pre-line` where
// the browser answers `24px`
// (docs/tasks/990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md).
//
// The reader worked the size out from the box's computed style, and read only
// strings and `attr()` out of `content`: anything else it gave up on, and the
// computed value stood. A counter is evaluated against the counter state of
// the place the box stands in, a quote keyword against the quote depth, and a
// `var()` against the pseudo-element's custom properties -- all of which the
// layout has when it makes the box, and none of which the reader has. So the
// layout now keeps the text it put in each of an element's two generated
// boxes, and the reader reads it back for a list that holds one of those
// three. It does so only when every component of the list is a text
// component: a list with an unknown ident or function, a `url()`, an
// alternative text or a `var()` that was not substituted is still not one
// this code can stand behind, and the computed value stands.
//
// And a preserved newline ends a line whatever the width (CSS Text 3 §4.1):
// the line count wrapped at the spaces and read a newline as a space, so
// `pre-line` and `pre-wrap` text was one line short for every newline in it.
// The newline that ends the text ends the last line and opens none, which
// `pre` counted as a line of its own.
//
// The oracle is Chromium 158.0.0, measured on 19 December 2026 with the
// install `tools/watch/chrome.sh` uses (`build/reference`). Every expected
// answer below is Chromium's. The page is 52 hosts 300px wide with
// `font: 16px/12px monospace`; `bw` and `bh` are the used `width` and `height`
// of the host's `::before`, `aw` and `ah` those of its `::after`, and `wh` the
// host's own height. No answer depends on the width of a glyph: a width is
// either the containing block's or one the box declares.
//
// Still open, and not asserted here: a `counters()` that names no counter
// makes no text, and the engine's layout gives the box no line where Chromium
// gives one (`b2` of the task's page with the counter left out); a
// `close-quote` with no `open-quote` before it is painted by the engine and
// not by Chromium, and the reader answers what the engine laid out; a list
// that holds a `url()` or an alternative text is not answered; and the
// computed `content` of a list with a `var()` in it is still not read.
TEST(a_generated_boxs_used_size_is_answered_for_counter_content_and_pre_line_text) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 16px/12px monospace; counter-reset: c }
.h { width: 300px; counter-increment: c }
.h::before { display: block }
.h::after { display: block }
/* the task row's own cases */
#a1::before { content: counter(c) }
#a2::before { content: counters(c, ".") }
#a3::before { content: open-quote }
#a4::before { content: "a" counter(c) "b" }
#a5::before { content: var(--x) }
#a6::before { content: counter(c); width: 50px }
#a7::before { content: "a\A b"; white-space: pre-line }
/* the same rule, read out */
#a8::before { content: counter(c, upper-roman) }
#a9::before { content: "a" counters(c, ".") "b" }
#a10::before { content: var(--x) }
#a11::before { content: var(--x) }
#a12::before { content: "a" var(--x) "b" }
#a13::before { content: var(--y) }
#a14::before { content: counter(c) hello }
#a15::before { content: counter(c); display: inline-block; width: 50px }
#a16::before { content: counter(c) }
#a16::after { content: counters(c, ".") }
#a17::before { content: no-open-quote counter(c) }
#a18::before { content: var(--x); width: 50px }
/* a preserved newline: pre-line */
#b1::before { content: "a\A b"; white-space: pre-line }
#b2::before { content: "a\A b\A"; white-space: pre-line }
#b3::before { content: "a\A\A b"; white-space: pre-line }
#b4::before { content: "\A a"; white-space: pre-line }
#b5::before { content: "\A"; white-space: pre-line }
#b6::before { content: "a\A"; white-space: pre-line }
#b7::before { content: "a\A\A"; white-space: pre-line }
#b8::before { content: "  a  \A  b  "; white-space: pre-line }
#b9::before { content: "a b c\A d e"; white-space: pre-line; width: 150px }
#b10::before { content: "a\A b"; white-space: pre-wrap }
#b11::before { content: "a\A b\A"; white-space: pre-wrap }
#b12::before { content: "a\A\A b"; white-space: pre-wrap }
#b13::before { content: "\A"; white-space: pre-wrap }
#b14::before { content: "a b c\A d e"; white-space: pre-wrap; width: 150px }
#b15::before { content: "a\A b" }
#b16::before { content: "a b c d e f\A g"; white-space: pre-line }
#b17::before { content: "a\A b"; white-space: pre-line; width: 50px }
/* a preserved newline: pre, and break-spaces */
#c1::before { content: "a\A b\A"; white-space: pre }
#c2::before { content: "\A"; white-space: pre }
#c3::before { content: "a\A"; white-space: pre }
#c4::before { content: "\A\A"; white-space: pre }
#c5::before { content: "a\A\A b"; white-space: pre }
#c6::before { content: "\A a"; white-space: pre }
#c7::before { content: "a\A b\A"; white-space: break-spaces }
#c8::before { content: "a b\A c"; white-space: pre-line }
#c9::before { content: "a b\A c"; white-space: pre-wrap }
#c10::before { content: "a b\A c"; white-space: pre }
#c11::before { content: "x\A y"; white-space: pre-line; width: 50px }
#c12::before { content: counter(c) "x\A y"; white-space: pre-line }
#c13::before { content: "a b c d e f g h"; white-space: pre-line; width: 50px }
</style>
<div class="h" id="a1"></div><div class="h" id="a2"></div><div class="h" id="a3"></div>
<div class="h" id="a4"></div><div class="h" id="a5" style='--x: "hi"'></div>
<div class="h" id="a6"></div><div class="h" id="a7"></div><div class="h" id="a8"></div>
<div class="h" id="a9"></div><div class="h" id="a10" style='--x: counter(c)'></div>
<div class="h" id="a11" style='--x: hello'></div><div class="h" id="a12" style='--x: mid'></div>
<div class="h" id="a13"></div><div class="h" id="a14"></div><div class="h" id="a15"></div>
<div class="h" id="a16"></div><div class="h" id="a17"></div>
<div class="h" id="a18" style='--x: "hi"'></div>
<div class="h" id="b1"></div><div class="h" id="b2"></div><div class="h" id="b3"></div>
<div class="h" id="b4"></div><div class="h" id="b5"></div><div class="h" id="b6"></div>
<div class="h" id="b7"></div><div class="h" id="b8"></div><div class="h" id="b9"></div>
<div class="h" id="b10"></div><div class="h" id="b11"></div><div class="h" id="b12"></div>
<div class="h" id="b13"></div><div class="h" id="b14"></div><div class="h" id="b15"></div>
<div class="h" id="b16"></div><div class="h" id="b17"></div>
<div class="h" id="c1"></div><div class="h" id="c2"></div><div class="h" id="c3"></div>
<div class="h" id="c4"></div><div class="h" id="c5"></div><div class="h" id="c6"></div>
<div class="h" id="c7"></div><div class="h" id="c8"></div><div class="h" id="c9"></div>
<div class="h" id="c10"></div><div class="h" id="c11"></div><div class="h" id="c12"></div>
<div class="h" id="c13"></div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var ids = ['a1', 'a2', 'a3', 'a4', 'a5', 'a6', 'a7', 'a8', 'a9', 'a10', 'a11', 'a12', 'a13', 'a14',
             'a15', 'a16', 'a17', 'a18',
             'b1', 'b2', 'b3', 'b4', 'b5', 'b6', 'b7', 'b8', 'b9', 'b10', 'b11', 'b12', 'b13', 'b14',
             'b15', 'b16', 'b17',
             'c1', 'c2', 'c3', 'c4', 'c5', 'c6', 'c7', 'c8', 'c9', 'c10', 'c11', 'c12', 'c13'];
  var out = [];
  for (var i = 0; i < ids.length; i++) {
    var id = ids[i];
    var el = document.getElementById(id);
    var b = getComputedStyle(el, '::before');
    var a = getComputedStyle(el, '::after');
    out.push(id + ':bw=' + b.width + ',bh=' + b.height + ',aw=' + a.width + ',ah=' + a.height +
      ',wh=' + el.getBoundingClientRect().height);
  }
  return out.join('\n');
})())JS";

    // Chromium 158.0.0, 19 December 2026. `wh` is left out where the engine's
    // own layout gives the host a different height from Chromium's: `a12`,
    // where the substituted list is not a content list and the engine paints
    // its strings.
    const char* const EXPECTED[] = {
        "a1:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "a2:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "a3:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "a4:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "a5:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "a6:bw=50px,bh=12px,aw=auto,ah=auto,wh=12",
        "a7:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "a8:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "a9:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "a10:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "a11:bw=auto,bh=auto,aw=auto,ah=auto,wh=0",
        "a12:bw=auto,bh=auto,aw=auto,ah=auto",
        "a13:bw=auto,bh=auto,aw=auto,ah=auto,wh=0",
        "a14:bw=auto,bh=auto,aw=auto,ah=auto",
        "a15:bw=50px,bh=12px,aw=auto,ah=auto,wh=12",
        "a16:bw=300px,bh=12px,aw=300px,ah=12px,wh=24",
        "a17:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "a18:bw=50px,bh=12px,aw=auto,ah=auto,wh=12",
        "b1:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "b2:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "b3:bw=300px,bh=36px,aw=auto,ah=auto,wh=36",
        "b4:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "b5:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "b6:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "b7:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "b8:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "b9:bw=150px,bh=24px,aw=auto,ah=auto,wh=24",
        "b10:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "b11:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "b12:bw=300px,bh=36px,aw=auto,ah=auto,wh=36",
        "b13:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "b14:bw=150px,bh=24px,aw=auto,ah=auto,wh=24",
        "b15:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "b16:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "b17:bw=50px,bh=24px,aw=auto,ah=auto,wh=24",
        "c1:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "c2:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "c3:bw=300px,bh=12px,aw=auto,ah=auto,wh=12",
        "c4:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "c5:bw=300px,bh=36px,aw=auto,ah=auto,wh=36",
        "c6:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "c7:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "c8:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "c9:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "c10:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "c11:bw=50px,bh=24px,aw=auto,ah=auto,wh=24",
        "c12:bw=300px,bh=24px,aw=auto,ah=auto,wh=24",
        "c13:bw=50px,bh=36px,aw=auto,ah=auto,wh=36",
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
            std::cerr << "generated size: " << name << ": the page has no such row\n";
            ++wrong;
            continue;
        }
        // The fields of `want` are a prefix of the fields of `line`: a field
        // `want` leaves out is not asked.
        if (line.size() < want.size() || line.compare(0, want.size(), want) != 0) {
            std::cerr << "generated size: " << name << ": got " << line.substr(name.size() + 1) << ", want "
                      << want.substr(name.size() + 1) << "\n";
            ++wrong;
        }
    }
    std::cerr << "generated size: " << (asked - wrong) << " of " << asked << " rows answered as Chromium 158\n";
    assert(wrong == 0);
}
