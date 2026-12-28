// Phase 1496: `overflow-wrap: break-word` breaks the emergency word. The
// task row's paragraph kept the value unstored — "the computed style keeps
// neither `normal` nor `break-word`" — so a 50px block holding `abcdefghij`
// under `break-word` answered one 20px line where Chromium 158.0.8127.0
// breaks the word abcde|fghij and answers 40. The value is the same
// emergency Phase 1216 gave `anywhere` (CSS Text 4 §5.5): the word that is
// first on a line and still does not fit becomes one item per character
// unit, and the break the emergency made is a soft wrap opportunity of its
// own, so the word breaks again on the next line — `abcd efgh` in a
// 19.28px box is ab|cd|ef|gh, four lines, as Chromium paints it. What the
// value is not is a part of the min-content sizing: a zero-width float
// holding `host` under `break-word` is 38.53x20, the whole word on its own
// line, where `anywhere` gives the 9.64-wide character and 80px of lines
// (that half the row asked for is already on main). A `word-break:
// break-word` maps to the eager `break-all` split here and answers the
// same heights as Chromium on these cases; the alias `word-wrap` parses to
// the same place, and a span whose own value is `normal` keeps its word
// whole while its parent's breaks.
//
// The oracle is the page this phase measured beside itself
// (tools/watch/chrome.sh); every string below is the engine's answer and
// the Chromium one is the same to the hundredth of a pixel — the font
// advance's hundredth on the 19.28, 96.4 and 48.17 widths, the same number
// on the rest.
TEST(overflow_wrap_break_word_breaks_the_emergency_word) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document& d) {
        d.set_url("https://example.test/");
    }));
    page.load(R"HTML(
<style>html,body{margin:0;padding:0}</style>
<div id="w1" style="width:50px;overflow-wrap:break-word;font:16px/20px monospace">abcdefghij</div>
<div id="w2" style="width:50px;overflow-wrap:break-word;font:16px/20px monospace">hi abcdefghij</div>
<div id="w3" style="width:19.28px;overflow-wrap:break-word;font:16px/20px monospace">abcd efgh</div>
<div id="w4" style="width:40px;overflow-wrap:break-word;word-break:break-all;font:16px/20px monospace">abcd</div>
<div id="w5" style="width:50px;overflow-wrap:break-word;font:16px/20px monospace">abcdefghij klmno</div>
<div id="w6" style="width:50px;overflow-wrap:break-word;font:16px/20px monospace">ab cd ef gh ij kl mn op qr st uv</div>
<div id="w7" style="width:96.4px;overflow-wrap:break-word;font:16px/20px monospace">abcdefghij</div>
<div id="w8" style="width:30px;overflow-wrap:break-word;font:16px/20px monospace">parent <span style="overflow-wrap:normal">nospan</span></div>
<div style="width:0;height:100px"><div id="f2" style="float:left;overflow-wrap:break-word;font:16px/20px monospace">host</div></div>
<div id="w9" style="width:50px;overflow-wrap:anywhere;font:16px/20px monospace">hi abcdefghij</div>
<div id="w10" style="width:50px;word-break:break-word;font:16px/20px monospace">abcdefghij</div>
<div id="w11" style="width:50px;word-wrap:break-word;font:16px/20px monospace">abcdefghij</div>
<div id="w12" style="width:50px;overflow-wrap:break-word;font:16px/20px monospace"><span id="w13">abcdefghij</span></div>
<div id="w14" style="width:29px;overflow-wrap:break-word;font:16px/20px monospace">ab cd</div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
var store = {};
function M(id){ var e=document.getElementById(id); var r=e.getBoundingClientRect(); return Math.round(r.width*100)/100 + 'x' + Math.round(r.height*100)/100; }
var ids = ['w1','w2','w3','w4','w5','w6','w7','w8','f2','w9','w10','w11','w12','w13','w14'];
for (var i in ids) store[ids[i]] = M(ids[i]);
store['cs1'] = getComputedStyle(document.getElementById('w1')).overflowWrap;
store['cs10'] = getComputedStyle(document.getElementById('w10')).wordBreak;
store['cs11'] = getComputedStyle(document.getElementById('w11')).overflowWrap;
)JS");
    assert(js.eval("store['w1']").to_string() == "50x40");
    assert(js.eval("store['w2']").to_string() == "50x60");
    assert(js.eval("store['w3']").to_string() == "19.28x80");
    assert(js.eval("store['w4']").to_string() == "40x20");
    assert(js.eval("store['w5']").to_string() == "50x60");
    assert(js.eval("store['w6']").to_string() == "50x120");
    assert(js.eval("store['w7']").to_string() == "96.4x20");
    assert(js.eval("store['w8']").to_string() == "30x60");
    assert(js.eval("store['f2']").to_string() == "38.53x20");
    assert(js.eval("store['w9']").to_string() == "50x60");
    assert(js.eval("store['w10']").to_string() == "50x40");
    assert(js.eval("store['w11']").to_string() == "50x40");
    assert(js.eval("store['w12']").to_string() == "50x40");
    assert(js.eval("store['w13']").to_string() == "48.16x39");
    assert(js.eval("store['w14']").to_string() == "29x40");
    assert(js.eval("store['cs1']").to_string() == "break-word");
    assert(js.eval("store['cs10']").to_string() == "break-word");
    assert(js.eval("store['cs11']").to_string() == "break-word");
}
