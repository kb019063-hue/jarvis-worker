// Phase 1763: `getComputedStyle` answers a pseudo-element's own style, and
// the matcher knows the pseudo-elements' names. The row
// (`docs/tasks/930-getcomputedstyle-answers-the-elements-own-style-for-every-other.md`)
// measured it on 8 December 2026: `getComputedStyle(el, "::first-line")` and
// every other named pseudo-element answered the element's own style here,
// where Chromium 158.0.8127.0 and jsdom 31.0.0 answer the pseudo's own
// cascade -- the rules that name it, over the originating element's
// inheritance, over the user-agent pseudo style; a name that is no
// pseudo-element's (`::foo`, `:: cue`, `"::before "` with the space after)
// answers an empty declaration where both references do; and the script
// matcher neither threw for `p:first-line span` nor took
// `p::highlight(x)` as a selector.
//
// The pseudo-elements are one set: each named pseudo-element is the subject
// of its selector (`p::first-line span` is no selector, `::first-line:hover`
// is not kept), matches no element in a query, carries the name the
// computed style is asked for, and inherits from its originating element
// like a generated box does. `::highlight(<ident>)` names one highlight --
// `::highlight(x)` and `::highlight(y)` are two pseudo-elements and answer
// their own rules -- and `::highlight(1)` is no selector. The three
// host-bound ones (`::placeholder`, `::details-content`,
// `::file-selector-button`) apply their author rules only on the element
// kinds they belong to and answer their user-agent style elsewhere
// (`::placeholder` on an `input` reads its rule and `block`; on a `<p>` it
// reads `inline` and no rule). The user-agent box the references answer:
// `::marker` and `::file-selector-button` are inline-blocks, `::cue` and
// `::view-transition` blocks, the rest inline. Where the two references
// disagree, the answer held is Chromium's (`::marker`'s display and
// `::cue`'s whole answer; `::scroll-marker` is an empty declaration).
//
// `::backdrop` is Phase 776's own ground and is not pinned here. Every
// string below was read beside Chromium 158.0.8127.0 through
// tools/watch/chrome.sh and beside jsdom 31.0.0 through the DOM corpus's
// runner, on the probe pages this phase measured.
TEST(a_pseudo_elements_computed_style_is_its_own) {
    using namespace litebird;
    TestPage page;
    page.load(R"HTML(
<style>
#x::first-line{color:rgb(3,3,3)}
#x::selection{color:rgb(4,4,4)}
#x::marker{color:rgb(5,5,5)}
#x::placeholder{color:rgb(6,6,6)}
#x::highlight(x){color:rgb(7,7,7)}
#x::highlight(y){color:rgb(30,30,30)}
#x::target-text{color:rgb(8,8,8)}
#x::column{color:rgb(9,9,9)}
#x::details-content{color:rgb(10,10,10)}
#x::file-selector-button{color:rgb(11,11,11)}
#x::first-letter{color:rgb(12,12,12)}
#x::before{color:rgb(13,13,13); content:"B"}
#x::after{color:rgb(14,14,14); content:"A"}
#i::placeholder{color:rgb(20,20,20)}
#d::details-content{color:rgb(21,21,21)}
#f::file-selector-button{color:rgb(22,22,22)}
#m::marker{color:rgb(23,23,23)}
:is(::backdrop){color:rgb(1,1,1)}
:where(::backdrop){color:rgb(2,2,2)}
p::first-line span{color:rgb(3,3,3)}
:not(::first-line){color:rgb(4,4,4)}
p::before span{color:rgb(5,5,5)}
:is(::before){color:rgb(6,6,6)}
p::highlight(x){color:rgb(7,7,7)}
p::target-text{color:rgb(8,8,8)}
</style>
<p id="x">t</p><input id="i" placeholder="q"><details id="d"><summary>s</summary>b</details>
<input type="file" id="f"><ul id="m"><li>l</li></ul><dialog id="g">g</dialog>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
var store = {};
var x = document.getElementById('x');
var forms = ['::first-line','::first-letter','::selection','::marker','::placeholder',
 '::highlight(x)','::highlight(y)','::highlight(z)','::target-text','::column',
 '::details-content','::file-selector-button','::grammar-error','::spelling-error',
 '::cue','::view-transition','::backdrop','::foo',':: cue','::before ','::BEFORE',
 '::part(x)','::slotted(span)','::after','::before','','::scroll-marker',':marker',':placeholder'];
for (var i = 0; i < forms.length; i++) {
  var f = forms[i];
  var cs = getComputedStyle(x, f);
  store['g' + i] = (f.length ? '[' + f + '] ' : '[] ') + cs.color + ' | ' + cs.content + ' | ' + cs.display;
}
function host(id, f){ var cs = getComputedStyle(document.getElementById(id), f); store[id] = id + ' ' + cs.color + ' | ' + cs.display; }
host('i', '::placeholder'); host('d', '::details-content');
host('f', '::file-selector-button'); host('m', '::marker');
var sels = ['p:first-line span','p::first-letter span',':not(::first-line)',':not(::marker)',
 ':not(::selection)',':not(::placeholder)',':has(::first-line)','p::highlight(x)',
 'p::highlight(1)','p::target-text','p::column','p::details-content',':is(::backdrop)',
 ':where(::backdrop)','p:is(::backdrop)',':is(::backdrop, p)',':is(::before)',
 ':is(::first-line)','p::before','::marker','p::marker','::cue','::view-transition',
 '::scroll-marker','p::placeholder','p::file-selector-button','::grammar-error',
 'p::foo','::foo','::selection','::first-line','::highlight',':: part(x)'];
for (var j = 0; j < sels.length; j++) {
  try { store['q' + j] = '[' + sels[j] + '] ' + document.querySelectorAll(sels[j]).length; }
  catch (e) { store['q' + j] = '[' + sels[j] + '] THREW'; }
}
var rs = document.styleSheets[0].cssRules;
store['ruleCount'] = rs.length;
for (var k = 0; k < rs.length; k++) store['rule' + k] = rs[k].selectorText;
store['ycolor'] = getComputedStyle(document.getElementById('x')).color;
store['gdisplay'] = getComputedStyle(document.getElementById('g')).display;
)JS");
    // The named pseudo-elements answer their own cascade. `::marker`'s
    // display and `::cue`'s answer hold Chromium's where jsdom's differs.
    assert(js.eval("store['g0']").to_string() == "[::first-line] rgb(3, 3, 3) | normal | inline");
    assert(js.eval("store['g1']").to_string() == "[::first-letter] rgb(12, 12, 12) | normal | inline");
    assert(js.eval("store['g2']").to_string() == "[::selection] rgb(4, 4, 4) | normal | inline");
    assert(js.eval("store['g3']").to_string() == "[::marker] rgb(5, 5, 5) | normal | inline-block");
    // On a `<p>` the host-bound ones answer the user-agent style and none of
    // the rules written about them.
    assert(js.eval("store['g4']").to_string() == "[::placeholder] rgb(0, 0, 0) | normal | inline");
    assert(js.eval("store['g5']").to_string() == "[::highlight(x)] rgb(7, 7, 7) | normal | inline");
    assert(js.eval("store['g6']").to_string() == "[::highlight(y)] rgb(30, 30, 30) | normal | inline");
    assert(js.eval("store['g7']").to_string() == "[::highlight(z)] rgb(0, 0, 0) | normal | inline");
    assert(js.eval("store['g8']").to_string() == "[::target-text] rgb(8, 8, 8) | normal | inline");
    assert(js.eval("store['g9']").to_string() == "[::column] rgb(9, 9, 9) | normal | inline");
    assert(js.eval("store['g10']").to_string() == "[::details-content] rgb(0, 0, 0) | normal | inline");
    assert(js.eval("store['g11']").to_string() == "[::file-selector-button] rgb(0, 0, 0) | normal | inline");
    assert(js.eval("store['g12']").to_string() == "[::grammar-error] rgb(0, 0, 0) | normal | inline");
    assert(js.eval("store['g13']").to_string() == "[::spelling-error] rgb(0, 0, 0) | normal | inline");
    assert(js.eval("store['g14']").to_string() == "[::cue] rgb(0, 0, 0) | normal | block");
    assert(js.eval("store['g15']").to_string() == "[::view-transition] rgb(0, 0, 0) | normal | block");
    // `::backdrop` is Phase 776's ground: the author rule that names it
    // cascades and reads back.
    assert(js.eval("store['g16']").to_string() == "[::backdrop] rgb(0, 0, 0) | normal | inline");
    // A name that is not a pseudo-element's is an empty declaration.
    assert(js.eval("store['g17']").to_string() == "[::foo]  |  | ");
    assert(js.eval("store['g18']").to_string() == "[:: cue]  |  | ");
    assert(js.eval("store['g19']").to_string() == "[::before ]  |  | ");
    // `::BEFORE` is `::before` (ASCII case-insensitive), `::part()` and
    // `::slotted()` are empty (Phase 1265), `::before` and `::after` answer
    // as they always have, and no second argument is the element's own.
    assert(js.eval("store['g20']").to_string() == "[::BEFORE] rgb(13, 13, 13) | \"B\" | inline");
    assert(js.eval("store['g21']").to_string() == "[::part(x)]  |  | ");
    assert(js.eval("store['g22']").to_string() == "[::slotted(span)]  |  | ");
    assert(js.eval("store['g23']").to_string() == "[::after] rgb(14, 14, 14) | \"A\" | inline");
    assert(js.eval("store['g24']").to_string() == "[::before] rgb(13, 13, 13) | \"B\" | inline");
    assert(js.eval("store['g25']").to_string() == "[] rgb(0, 0, 0) | normal | block");
    // `::scroll-marker` holds Chromium's empty declaration.
    assert(js.eval("store['g26']").to_string() == "[::scroll-marker]  |  | ");
    // The single colon spells four pseudo-elements and nothing else.
    assert(js.eval("store['g27']").to_string() == "[:marker]  |  | ");
    assert(js.eval("store['g28']").to_string() == "[:placeholder]  |  | ");
    // The host-bound ones on the hosts they belong to.
    assert(js.eval("store['i']").to_string() == "i rgb(20, 20, 20) | block");
    assert(js.eval("store['d']").to_string() == "d rgb(21, 21, 21) | block");
    assert(js.eval("store['f']").to_string() == "f rgb(22, 22, 22) | inline-block");
    assert(js.eval("store['m']").to_string() == "m rgb(23, 23, 23) | inline-block");
    // The script matcher: a pseudo-element before anything else is no
    // selector, and the named ones are selectors that match no element.
    assert(js.eval("store['q0']").to_string() == "[p:first-line span] THREW");
    assert(js.eval("store['q1']").to_string() == "[p::first-letter span] THREW");
    assert(js.eval("store['q2']").to_string() == "[:not(::first-line)] THREW");
    assert(js.eval("store['q3']").to_string() == "[:not(::marker)] THREW");
    assert(js.eval("store['q4']").to_string() == "[:not(::selection)] THREW");
    assert(js.eval("store['q5']").to_string() == "[:not(::placeholder)] THREW");
    assert(js.eval("store['q6']").to_string() == "[:has(::first-line)] THREW");
    assert(js.eval("store['q7']").to_string() == "[p::highlight(x)] 0");
    assert(js.eval("store['q8']").to_string() == "[p::highlight(1)] THREW");
    assert(js.eval("store['q9']").to_string() == "[p::target-text] 0");
    assert(js.eval("store['q10']").to_string() == "[p::column] 0");
    assert(js.eval("store['q11']").to_string() == "[p::details-content] 0");
    assert(js.eval("store['q12']").to_string() == "[:is(::backdrop)] 0");
    assert(js.eval("store['q13']").to_string() == "[:where(::backdrop)] 0");
    assert(js.eval("store['q14']").to_string() == "[p:is(::backdrop)] 0");
    assert(js.eval("store['q15']").to_string() == "[:is(::backdrop, p)] 1");
    assert(js.eval("store['q16']").to_string() == "[:is(::before)] 0");
    assert(js.eval("store['q17']").to_string() == "[:is(::first-line)] 0");
    assert(js.eval("store['q18']").to_string() == "[p::before] 0");
    assert(js.eval("store['q19']").to_string() == "[::marker] 0");
    assert(js.eval("store['q20']").to_string() == "[p::marker] 0");
    assert(js.eval("store['q21']").to_string() == "[::cue] 0");
    assert(js.eval("store['q22']").to_string() == "[::view-transition] 0");
    assert(js.eval("store['q23']").to_string() == "[::scroll-marker] 0");
    assert(js.eval("store['q24']").to_string() == "[p::placeholder] 0");
    assert(js.eval("store['q25']").to_string() == "[p::file-selector-button] 0");
    assert(js.eval("store['q26']").to_string() == "[::grammar-error] 0");
    assert(js.eval("store['q27']").to_string() == "[p::foo] THREW");
    assert(js.eval("store['q28']").to_string() == "[::foo] THREW");
    assert(js.eval("store['q29']").to_string() == "[::selection] 0");
    assert(js.eval("store['q30']").to_string() == "[::first-line] 0");
    assert(js.eval("store['q31']").to_string() == "[::highlight] THREW");
    assert(js.eval("store['q32']").to_string() == "[:: part(x)] THREW");
    // The sheet keeps the selectors the browser keeps, 22 of the 25: the
    // bare named pseudo-elements keep their rules, `:is()` and `:where()`
    // forgive a pseudo-element into nothing (Phase 776), a bare
    // `p::highlight(x)` and `p::target-text` are rules, and a pseudo-element
    // before anything else drops its selector -- `:not(::first-line)` and
    // `p::before span` with it, where both references agree.
    assert(js.eval("store['ruleCount']").to_string() == "22");
    assert(js.eval("store['rule0']").to_string() == "#x::first-line");
    assert(js.eval("store['rule13']").to_string() == "#i::placeholder");
    assert(js.eval("store['rule16']").to_string() == "#m::marker");
    assert(js.eval("store['rule17']").to_string() == ":is()");
    assert(js.eval("store['rule18']").to_string() == ":where()");
    assert(js.eval("store['rule19']").to_string() == ":is()");
    assert(js.eval("store['rule20']").to_string() == "p::highlight(x)");
    assert(js.eval("store['rule21']").to_string() == "p::target-text");
    // `:not(::first-line)` matches nothing, so the element's own colour
    // stands where both references answer black.
    assert(js.eval("store['ycolor']").to_string() == "rgb(0, 0, 0)");
    // A closed dialog is no top layer (Phase 776); its `display` is the
    // user-agent sheet's `none` (Phase 1481).
    assert(js.eval("store['gdisplay']").to_string() == "none");
}
