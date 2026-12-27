// Phase 1462: the sizing keywords. The task row's family
// (`docs/tasks/990-the-widest-word-is-estimated-at-0-55em-a-character.md`,
// the row of finding 1164) said it plainly: "`min-content` and `max-content`
// do not parse here at all (the keyword rows, PR comment)" — the layout
// comment a fixed-layout table carries — while `width: fit-content` was
// already a flag the cascade recorded and the layout resolved through
// `min_content_width` and `max_content_width`. So a block with
// `width: min-content` answered its containing block's width, 800 where
// Chromium 158.0.8127.0 answers the widest word.
//
// The oracle is the probe page this phase measured beside itself
// (tools/watch/chrome.sh): every string below is the engine's answer and the
// Chromium one is the same to the hundredth of a pixel — the font advance's
// hundredth on the min-content widths (50.16 against 50.17, as Phase 1181's
// inline-block cases recorded), the same number on the rest. A keyword is
// the size itself where `fit-content` clamps against the available width
// (CSS Sizing 3 §5.1): `min-content` is the widest word and `max-content`
// one line however wide the containing block is, a keyword `max-width`
// caps a definite width at the content's own size in content-box terms
// whatever `box-sizing` says, a keyword `min-width` raises a 20px box to
// what its content needs, and the keyword answers its used size through the
// computed style on `width` and `height` and itself on `min-width` and
// `max-width`. A keyword `width` is a flex item's base size (§4.1) and is
// not stretched over a grid area (§6.6), a keyword width on an absolutely
// positioned box is the size itself and not a shrink-to-fit against what is
// left over, and a run whose `white-space` gives it no opportunity at its
// spaces is one word as long as its line. A keyword `height` lays a block
// out as `auto` does, as Chromium's own answers say.
TEST(the_sizing_keywords_parse_and_resolve) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document& d) {
        d.set_url("https://example.test/");
    }));
    page.load(R"HTML(
<style>html,body{margin:0;padding:0}body{width:800px;font:16px/19px monospace}</style>
<div id="w1" style="width:min-content;border:1px solid #000">one two three four</div>
<div id="w2" style="width:max-content;border:1px solid #000">one two three four</div>
<div id="w3" style="width:fit-content;border:1px solid #000">one two three four</div>
<div id="w4" style="max-width:min-content;border:1px solid #000">one two three four five six</div>
<div id="w5" style="width:min-content;box-sizing:border-box;padding:10px;border:5px solid #000">one two</div>
<span id="w6" style="display:inline-block;width:min-content;border:1px solid #000">one two three</span>
<div id="w7" style="width:min-content;border:1px solid #000">extraordinary words</div>
<div id="h1" style="width:100px;height:min-content">one two three four five six seven</div>
<div id="h2" style="width:100px;height:max-content">one two three four five six seven</div>
<div id="h3" style="width:100px;height:fit-content">one two three four five six seven</div>
<div id="h4" style="width:100px">one two three four five six seven</div>
<div id="w8" style="min-width:min-content;width:20px;border:1px solid #000">one two three</div>
<div id="w9" style="max-width:max-content;width:800px;border:1px solid #000">one two three four</div>
<div id="w10" style="width:min-content">extraordinary words here now</div>
<div id="f1" style="float:left;width:min-content;border:1px solid #000">one two three</div>
<div id="w11" style="width:min-content">one two three four</div>
<div id="d1" style="max-width:min-content;width:800px;border:1px solid #000">one two three</div>
<div id="d2" style="width:800px;max-width:min-content;border:1px solid #000">one two three</div>
<div id="d3" style="min-width:min-content;width:20px;border:1px solid #000">one two three</div>
<div id="d4" style="width:20px;min-width:min-content;border:1px solid #000">one two three</div>
<div id="d5" style="max-width:min-content">one two three</div>
<div id="c1" style="width:min-content">one two three</div>
<div id="c2" style="width:max-content">one two three</div>
<div id="c3" style="height:min-content;width:100px">one two three four five six</div>
<div id="c4" style="height:max-content;width:100px">one two three four five six</div>
<div id="c5" style="min-width:max-content;width:20px;border:1px solid #000">abc</div>
<div id="c6" style="max-width:min-content;width:800px;border:1px solid #000">one two three</div>
<div style="width:100px"><span id="c7" style="float:left;width:max-content;border:1px solid #000">one two three four five six seven</span></div>
<div style="position:relative;height:60px"><div id="a1" style="position:absolute;width:min-content;border:1px solid #000">one two three</div></div>
<div style="position:relative;height:60px"><div id="a2" style="position:absolute;width:max-content;border:1px solid #000">one two three</div></div>
<div style="display:flex"><div id="fx1" style="width:min-content;border:1px solid #000">one two three</div><div id="fx2">two</div></div>
<div id="gx1" style="display:grid"><div style="width:max-content;border:1px solid #000">one two three</div></div>
<div id="pre1" style="width:min-content;white-space:pre">one two three</div>
<div id="nw1" style="width:min-content;white-space:nowrap">one two three</div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
var store = {};
function M(id){ var e=document.getElementById(id); var r=e.getBoundingClientRect(); return Math.round(r.width*100)/100 + 'x' + Math.round(r.height*100)/100; }
var ids = ['w1','w2','w3','w4','w5','w6','w7','h1','h2','h3','h4','w8','w9','w10','f1','w11','d1','d2','d3','d4','d5','c1','c2','c3','c4','c5','c6','c7','a1','a2','fx1','fx2','pre1','nw1'];
for (var i in ids) store[ids[i]] = M(ids[i]);
var gitem = document.querySelector('#gx1 > div');
var rg = gitem.getBoundingClientRect();
store['gx1'] = Math.round(rg.width*100)/100 + 'x' + Math.round(rg.height*100)/100;
store['cw-w1'] = getComputedStyle(document.getElementById('w1')).width;
store['cw-c2'] = getComputedStyle(document.getElementById('c2')).width;
store['cw-c3'] = getComputedStyle(document.getElementById('c3')).height;
store['cw-c4'] = getComputedStyle(document.getElementById('c4')).height;
store['cw-c5'] = getComputedStyle(document.getElementById('c5')).minWidth;
store['cw-c6'] = getComputedStyle(document.getElementById('c6')).maxWidth;
)JS");
    assert(js.eval("store['w1']").to_string() == "50.16x78");
    assert(js.eval("store['w2']").to_string() == "175.39x21");
    assert(js.eval("store['w3']").to_string() == "175.39x21");
    assert(js.eval("store['w4']").to_string() == "50.16x116");
    assert(js.eval("store['w5']").to_string() == "58.9x68");
    assert(js.eval("store['w6']").to_string() == "50.16x59");
    assert(js.eval("store['w7']").to_string() == "127.23x40");
    assert(js.eval("store['h1']").to_string() == "100x76");
    assert(js.eval("store['h2']").to_string() == "100x76");
    assert(js.eval("store['h3']").to_string() == "100x76");
    assert(js.eval("store['h4']").to_string() == "100x76");
    assert(js.eval("store['w8']").to_string() == "50.16x59");
    assert(js.eval("store['w9']").to_string() == "175.39x21");
    assert(js.eval("store['w10']").to_string() == "125.23x57");
    assert(js.eval("store['f1']").to_string() == "50.16x59");
    assert(js.eval("store['w11']").to_string() == "48.16x135");
    assert(js.eval("store['d1']").to_string() == "50.16x59");
    assert(js.eval("store['d2']").to_string() == "50.16x59");
    assert(js.eval("store['d3']").to_string() == "50.16x59");
    assert(js.eval("store['d4']").to_string() == "50.16x59");
    assert(js.eval("store['d5']").to_string() == "48.16x57");
    assert(js.eval("store['c1']").to_string() == "48.16x57");
    assert(js.eval("store['c2']").to_string() == "125.23x19");
    assert(js.eval("store['c3']").to_string() == "100x57");
    assert(js.eval("store['c4']").to_string() == "100x57");
    assert(js.eval("store['c5']").to_string() == "30.9x21");
    assert(js.eval("store['c6']").to_string() == "50.16x59");
    assert(js.eval("store['c7']").to_string() == "319.88x21");
    assert(js.eval("store['a1']").to_string() == "50.16x59");
    assert(js.eval("store['a2']").to_string() == "127.23x21");
    assert(js.eval("store['fx1']").to_string() == "50.16x59");
    assert(js.eval("store['fx2']").to_string() == "28.9x59");
    assert(js.eval("store['gx1']").to_string() == "127.23x21");
    assert(js.eval("store['pre1']").to_string() == "125.23x19");
    assert(js.eval("store['nw1']").to_string() == "125.23x19");
    assert(js.eval("store['cw-w1']").to_string() == "48.1641px");
    assert(js.eval("store['cw-c2']").to_string() == "125.227px");
    assert(js.eval("store['cw-c3']").to_string() == "57px");
    assert(js.eval("store['cw-c4']").to_string() == "57px");
    assert(js.eval("store['cw-c5']").to_string() == "max-content");
    assert(js.eval("store['cw-c6']").to_string() == "min-content");
}
