// Phase 1522: a `border-image` shorthand reads back in full. The task row
// (`docs/tasks/963-a-layered-background-and-a-border-image-keep-their-text.md`)
// measured it on a style attribute: `border-image: url(img.png) 30 round`
// had an empty declared value here where Chromium 158.0.8127.0 answers
// `url("img.png") 30 / 1 / 0 round`, the computed value was
// `url("...") 30 round` where Chromium writes `url("...") 30 / 1 / 0 round`,
// and longhands alone computed nothing where Chromium composes. The row's
// background half was already on main and says so in the task file below.
//
// The engine now parses the whole grammar — `<'border-image-source'> ||
// <'border-image-slice'> [/ <'border-image-width'> [/ <'border-image-outset'>]]
// || <'border-image-repeat'>`, every part optional and in any order (CSS
// Backgrounds 3 §5.1) — on both doors the value can enter: the style
// attribute's table path and the cascade's `expand_shorthand`. Chromium's
// own serializer is the oracle for what reads back: the declared shorthand
// opens its slash group iff any of slice, width, outset or repeat is not its
// default and then writes everything explicit — the default width and outset
// included (`30% / 1 / 0 stretch`) — and collapses to the source alone when
// all four are default (`url(img.png)` reads back `url("img.png")`); the
// computed value is always the full form, the gradient's colours computed
// (`linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))`, as `background-image`
// computes its own), and `none` when everything is default or the value
// does not parse. Chromium refuses a width with no slice before it
// (`url(img.png) / 5px`), a `fill` with no slice number, and a colour as
// the source (`red 30 round`); the engine refuses the same three.
//
// The url() computed answers are read at the page's own address
// (`https://example.test/`, as TestPage sets it): the engine resolves a
// computed `url()` against it, as Chromium resolves against the document's
// base (Phase 963). The declared answers keep the text as written, which is
// what both references read back. Every string below was read beside
// Chromium 158.0.8127.0 through tools/watch/chrome.sh, on the two matrix
// pages this phase measured and on the page of this suite.
TEST(a_border_image_shorthand_reads_back_in_full) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document& d) {
        d.set_url("https://example.test/dir/index.html");
    }));
    page.load(R"HTML(
<style>
#b1 { border-image: linear-gradient(red, blue) 30 round; }
#b2 { border-image-source: linear-gradient(red, blue); border-image-slice: 30; border-image-repeat: round; }
#b4 { border-image: initial; }
</style>
<div id="p"></div>
<div id="b1"></div>
<div id="b2"></div>
<div id="b3"></div>
<div id="b4"></div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
var store = {};
var p = document.getElementById('p');
var cases = [
 ['a1', 'border-image: url(img.png) 30 round'],
 ['a2', 'border-image: url(img.png) 30'],
 ['a3', 'border-image: url(img.png)'],
 ['a4', 'border-image: url(img.png) round'],
 ['a5', 'border-image: url(img.png) 30 fill round'],
 ['a6', 'border-image: url(img.png) 27 30 round'],
 ['a7', 'border-image: url(img.png) 30% stretch'],
 ['a8', 'border-image: url(img.png) 30 / 5px round'],
 ['a9', 'border-image: url(img.png) 30 / 5px / 3px round'],
 ['a10', 'border-image: url(img.png) 30 round space'],
 ['a11', 'border-image: none'],
 ['a12', 'border-image: initial'],
 ['a13', 'border-image: url(img.png) / 5px'],
 ['a14', 'border-image: url(img.png) fill'],
 ['a15', 'border-image: red 30 round'],
 ['a16', 'border-image: url(img.png) 30 40 / 10 / 5 round'],
 ['a17', 'border-image: linear-gradient(red, blue) 30 round'],
 ['a18', 'border-image: url(img.png) 0 round']
];
for (var i in cases) {
  p.setAttribute('style', cases[i][1]);
  store[cases[i][0] + '-d'] = p.style.getPropertyValue('border-image');
  store[cases[i][0] + '-c'] = getComputedStyle(p).getPropertyValue('border-image');
}
p.setAttribute('style', 'border-image: url(img.png) 30 round; color: red');
store['cssText'] = p.style.cssText;
store['slice'] = p.style.getPropertyValue('border-image-slice');
store['width'] = p.style.getPropertyValue('border-image-width');
store['outset'] = p.style.getPropertyValue('border-image-outset');
store['repeat'] = p.style.getPropertyValue('border-image-repeat');
store['b1'] = getComputedStyle(document.getElementById('b1')).getPropertyValue('border-image');
store['b2'] = getComputedStyle(document.getElementById('b2')).getPropertyValue('border-image');
store['b3'] = getComputedStyle(document.getElementById('b3')).getPropertyValue('border-image');
store['b4'] = getComputedStyle(document.getElementById('b4')).getPropertyValue('border-image');
store['b1src'] = getComputedStyle(document.getElementById('b1')).getPropertyValue('border-image-source');
store['b1slice'] = getComputedStyle(document.getElementById('b1')).getPropertyValue('border-image-slice');
)JS");
    assert(js.eval("store['a1-d']").to_string() == "url(\"img.png\") 30 / 1 / 0 round");
    assert(js.eval("store['a1-c']").to_string() == "url(\"https://example.test/dir/img.png\") 30 / 1 / 0 round");
    assert(js.eval("store['a2-d']").to_string() == "url(\"img.png\") 30 / 1 / 0 stretch");
    assert(js.eval("store['a3-d']").to_string() == "url(\"img.png\")");
    assert(js.eval("store['a4-d']").to_string() == "url(\"img.png\") 100% / 1 / 0 round");
    assert(js.eval("store['a5-d']").to_string() == "url(\"img.png\") 30 fill / 1 / 0 round");
    assert(js.eval("store['a6-d']").to_string() == "url(\"img.png\") 27 30 / 1 / 0 round");
    assert(js.eval("store['a7-d']").to_string() == "url(\"img.png\") 30% / 1 / 0 stretch");
    assert(js.eval("store['a8-d']").to_string() == "url(\"img.png\") 30 / 5px / 0 round");
    assert(js.eval("store['a9-d']").to_string() == "url(\"img.png\") 30 / 5px / 3px round");
    assert(js.eval("store['a10-d']").to_string() == "url(\"img.png\") 30 / 1 / 0 round space");
    assert(js.eval("store['a11-d']").to_string() == "none");
    assert(js.eval("store['a12-d']").to_string() == "initial");
    assert(js.eval("store['a13-d']").to_string() == "");
    assert(js.eval("store['a13-c']").to_string() == "none");
    assert(js.eval("store['a14-d']").to_string() == "");
    assert(js.eval("store['a14-c']").to_string() == "none");
    assert(js.eval("store['a15-d']").to_string() == "");
    assert(js.eval("store['a15-c']").to_string() == "none");
    assert(js.eval("store['a16-d']").to_string() == "url(\"img.png\") 30 40 / 10 / 5 round");
    assert(js.eval("store['a17-d']").to_string() == "linear-gradient(red, blue) 30 / 1 / 0 round");
    assert(js.eval("store['a17-c']").to_string() == "linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255)) 30 / 1 / 0 round");
    assert(js.eval("store['a18-d']").to_string() == "url(\"img.png\") 0 / 1 / 0 round");
    assert(js.eval("store['cssText']").to_string() ==
           "border-image: url(\"img.png\") 30 / 1 / 0 round; color: red;");
    assert(js.eval("store['slice']").to_string() == "30");
    assert(js.eval("store['width']").to_string() == "1");
    assert(js.eval("store['outset']").to_string() == "0");
    assert(js.eval("store['repeat']").to_string() == "round");
    assert(js.eval("store['b1']").to_string() ==
           "linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255)) 30 / 1 / 0 round");
    assert(js.eval("store['b2']").to_string() ==
           "linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255)) 30 / 1 / 0 round");
    assert(js.eval("store['b3']").to_string() == "none");
    assert(js.eval("store['b4']").to_string() == "none");
    assert(js.eval("store['b1src']").to_string() == "linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))");
    assert(js.eval("store['b1slice']").to_string() == "30");
}
