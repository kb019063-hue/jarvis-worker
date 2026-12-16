// Phase 990, finding 990: a `::before` or `::after` box whose computed
// `display` is not `inline` is a box of its own, laid out as that display
// says: a block-level box in its originating element's flow, before the
// element's children for `::before` and after them for `::after` (CSS 2.1
// §9.2.1, §9.4.1, §10.6.3), and an atomic inline for `inline-block` (§9.2.2.1).
// The element's height counts it, which both `getComputedStyle(el).height`
// and `getBoundingClientRect().height` read.
//
// The oracle is Chromium 158.0.8127.0, measured on 9 December 2026 with the
// install `make diff-selectors` uses (`build/reference`), and again on 10
// December for the `v` and `w` rows, and on 11 December for the `x` rows. The
// page is 99 elements in blocks 300px wide with `font: 10px/12px monospace`; a
// row is `t`, `l`, `w`, `h`, the element's rectangle against its parent's,
// `wh`, the parent's height, `cs`, the element's computed height, the computed
// `display` and used `width`/`height` of its `::before` (`bd`, `bw`, `bh`)
// and of its `::after` (`ad`, `aw`, `ah`), and `text` and `kids`, the
// element's `textContent` and child count, which no box of the layout touches.
//
// Every expected answer is Chromium's. `*` stands where the engine's answer
// is a text measure (`6.02051px` against `6.03125px`) or a number the layout
// of every element gets wrong, and `>12` where the engine's number is such a
// one: a grid container's raw text is 12.5px high where Chromium has 12px
// (`u2`, `u7`), and an inline box that holds a block is a line-height tall
// where Chromium has the font's own height (`u5`, `w7`).
//
// The `v` rows are the hosts a landing check asked for on 10 December 2026.
// Each was wrong before this pull request's second change: a generated box
// that floats inside an `inline-block` host (`v1`, `v2`), a generated box in
// a host that has padding and a border of its own (`v5` to `v8`, `v14`), a
// table cell (`v9` to `v12`, `v17`), a floated host (`v13`) and a grid item
// (`v15`, `v16`). `w` is `*` on `v1`, `v2` and `v13` for the measure of the
// text: the float's width is counted in the shrink-to-fit width of the host,
// and `one` beside the `x` of the float is 24.082px here where Chromium has
// 24.094px.
//
// The `w` rows are the hosts and the rules of the 33 cases a landing check
// lost on 10 December 2026, on a page of 4,368 hosts. Each was wrong at the
// pull request's head `0fce365`, and where `main` is wrong as well it is
// given in brackets: a flex generated box at `line-height: 30px` in a table
// cell (`w1`) and in a block (`w8`; `main` 30px, Chromium 42px), an
// inline-block generated box in a block that has a float (`w2`, `w3`;
// `main` 24px, Chromium 40px), a flex and a block generated box in an empty
// inline-block (`w4`, `w5`), a percentage width in the intrinsic width of a
// flex item (`w6`; `main` 18.062px, Chromium 20px), a lifted block in an
// inline host (`w7`; `main` 24.082px wide, Chromium 290px), an inline-block
// generated box that holds six words (`w9`; `main` 24px, Chromium 36px), and
// a float between the words of a host (`r1`; `main` 24px, Chromium 12px).
//
// The `x` rows are the hosts and the rules of the 9 readings a landing check
// lost on 11 December 2026 on a page of 440 hosts, and of the readings beside
// them: a flex host (`x1`) and an inline-flex host (`x2`) whose `::after` is
// `display: inline` with padding and a border (the host `24.5px` high at
// `main`, Chromium 24px), an inline `::before` with a `height` (`x3`) and
// with a `line-height` (`x4`) in a flex host, a floated block `::before` in a
// grid host (`x5`) and in a column flex host (`x6`) that is a flex item, an
// `inline-block` `::before` in a grid host that is a flex item (`x7`), and
// the same float in a row flex host (`x10`); each was wrong at the pull
// request's head `88f5ed5`. `x8` and `x9` are plain elements in the place of
// the generated box, the controls: a `span` with padding and a border in a
// flex host was `24.5px` high at `main`, where Chromium has 24px — an inline
// element that is a flex item is blockified since Phase 1160, and the two
// hosts are the browser's exact 24px and 61px (measured on this markup, 16
// December 2026); `main`'s width fault on `x9`'s neighbour is not this
// phase's (the span of 27px against Chromium's 42px was `main`'s before and
// is `main`'s still, behind the `w=*` of `x8`'s own pin). `x11` and `x12` are a grid host whose inline
// `::before` has a `line-height` and a `height`: `main` lays the box out as
// bare text and the host is `62.5px` high, where Chromium has `83px` and
// `53px`. `x13` is a grid host whose inline `::before` has an empty `content`
// and a `height`: the box is generated with no text in it, and `main` has no
// box at all (`44px` against `53px`). `x5`, `x7`, `x11`, `x12` and `x13`
// were `>` on the height for the grid's raw text, as `u7` still is; since
// the raw text of a grid container is laid out at the container's own
// `line-height` they are exact (54, 60, 83, 53 and 53), and `x8`
// and `x9` are exact too since Phase 1160 blockified their span items.
TEST(a_block_level_generated_box_is_in_the_elements_flow) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 10px/12px monospace; }
.c { width: 300px; }
.p { width: 300px; height: 100px; position: relative; }
#s1::before { content: "x"; display: block }
#s2::after { content: "x"; display: block }
#s3::before { content: "x"; display: block; height: 30px }
#s4::before { content: "x"; display: block; margin: 5px }
#s5::before { content: ""; display: block }
#s6::before { content: ""; display: block; height: 30px }
#s7::before { content: "x"; display: inline-block }
#s8::before { content: "x"; display: inline-block; width: 40px; height: 8px }
#s9::after { content: ""; display: block; clear: both }
#s9 > i { float: left; width: 50px; height: 50px; background: blue }
#s10::before { content: "x"; display: block; width: 50% }
#s11::before { content: "x"; display: block; padding: 5px; background: red }
#s12::before { content: "x"; display: block; float: left }
#s13::before { content: "x"; display: block; position: absolute; top: 5px; left: 10px }
#s14::before { content: "a\A b"; display: block; white-space: pre }
#s15::before { content: "x"; display: block; text-align: center }
#s16::before { content: "x"; display: block; border: 5px solid }
#s17::before { content: "x"; display: block; width: 100px; margin: 0 auto }
#s18::before { content: "x"; display: block; box-sizing: border-box; width: 50%; padding: 10px }
#s19::before { content: "x"; display: block }
#s19::after { content: "y"; display: block }
#s20::before { content: "aaa bbb ccc"; display: block; width: 30px }
#s21::before { content: "x"; display: block; height: 100% }
#s22::before { content: "x"; display: block; background: red; color: blue }
#s23::before { content: "x" }
#s24::before { display: block }
#s25::before { content: "x"; display: none }
#s26::before { content: "" }
#s28::before { content: "x"; display: block; margin: 5px; height: 30px }
#s30::before { content: "x"; display: block; width: 300px; margin-left: -10px }
#s31::before { content: "x"; display: block; position: absolute; top: 5px; left: 10px; width: 50px; height: 20px }
#s32::before { content: "x"; display: block; float: left; width: 50px; height: 20px }
#t2::before { content: ""; display: inline-block }
#t4::before { content: "x"; display: table-row }
#t5::before { content: "x"; display: table-cell }
#t6::before { content: "x"; display: table-row-group }
#t7::before { content: "x"; display: table-caption }
#t8::before { content: "x"; display: table-column }
#t9::before { content: "x"; display: table-column-group }
#t10::before { content: "x"; display: block; vertical-align: top }
#t11::before { content: " "; display: block }
#t12::before { content: "x"; display: block; height: 30px; box-sizing: border-box }
#t13::before { content: "x"; display: block; position: relative; top: 3px; left: 4px }
#t15::after { content: "y"; display: block }
#t18::before { content: "x"; display: block }
#t19::before { content: attr(data-x); display: block }
#t23::before { content: "x"; display: block; margin-top: 10px }
#t24::before { content: "x"; display: block; margin-bottom: 10px }
#t25::before { content: "x"; display: block; display: inline-block; width: 50px }
#t26::before { content: "x"; display: block; clear: both }
#t27::before { content: "x"; display: block; font-size: 20px; line-height: 30px }
#t28::before { content: "x"; display: block; text-indent: 20px }
#t30::before { content: "x"; display: block; overflow: hidden; height: 5px }
#s33::after { content: "x"; display: block; margin-bottom: 10px }
#u1::before { content: "x"; display: flex }
#u2::before { content: "x"; display: grid }
#u3::before { content: "x"; display: table }
#u4::before { content: "x"; display: list-item }
#u5::before { content: "x"; display: block }
#u6::before { content: "x"; display: block }
#u7::before { content: "x"; display: block }
#u8::before { content: "x"; display: block }
#u9::before { content: "x"; display: contents }
#v1::after { content: ""; display: block; float: left; height: 10px }
#v2::after { content: "x"; display: block; float: left }
#v5::before { content: ""; display: inline-block; height: 6px }
#v6::before { content: "x"; display: block; height: 10px }
#v7::before { content: "x"; display: inline-block }
#v8::before { content: "x"; display: block; width: 50% }
#v9::before { content: ""; display: inline-block; height: 6px }
#v10::before { content: ""; display: inline-block; padding: 1px; border: 1px solid }
#v12::before { content: ""; display: block; height: 10px }
#v13::after { content: "x"; display: block; float: left; height: 10px }
#v14::before { content: "x"; display: block; position: relative; top: 3px }
#v15::before { content: ""; display: block; height: 10px }
#v16::before { content: ""; display: inline-block; height: 6px }
#v17::before { content: "x"; display: block; position: relative; top: 3px }
#w1::before { content: "x"; display: flex; line-height: 30px }
#w2::before { content: ""; display: inline-block; height: 6px }
#w3::before { content: "x"; display: inline-block; vertical-align: top; height: 30px; margin: 5px 0 }
#w4::before { content: "x"; display: flex }
#w5::before { content: "x"; display: block; position: relative; top: 5px }
#w6::before { content: ""; display: block; width: 50%; padding: 0 10px }
#w7::before { content: "x"; display: block; position: relative; top: 5px }
#w8::before { content: "x"; display: flex; line-height: 30px }
#w9::before { content: "xxxxxxxx xxxxxxxx xxxxxxxx xxxxxxxx xxxxxxxx xxxxxxxx"; display: inline-block; vertical-align: top }
#r1::before { content: ""; display: inline-block; width: 5px; height: 6px }
.xh { padding: 2px; border: 1px solid }
.xc { display: block; width: 17px; height: 9px; margin: 2px }
#x1::after { content: "X"; display: inline; padding: 2px; border: 1px solid }
#x2::after { content: "X"; display: inline; padding: 2px; border: 1px solid }
#x3::before { content: "X"; display: inline; height: 10px }
#x4::before { content: "X"; display: inline; line-height: 40px }
#x5::before { content: "X"; display: block; float: left; width: 40px; height: 11px }
#x6::before { content: "X"; display: block; float: left; width: 40px; height: 11px }
#x7::before { content: "X"; display: inline-block; width: 18px; height: 11px; margin: 3px }
#x10::before { content: "X"; display: block; float: left; width: 40px; height: 11px }
#x11::before { content: "X"; display: inline; line-height: 40px }
#x12::before { content: "X"; display: inline; height: 10px }
#x13::before { content: ""; display: inline; height: 10px }
</style>
<div class="c"><div id="s1">one</div></div>
<div class="c"><div id="s2">one</div></div>
<div class="c"><div id="s3">one</div></div>
<div class="c"><div id="s4">one</div></div>
<div class="c"><div id="s5">one</div></div>
<div class="c"><div id="s6">one</div></div>
<div class="c"><div id="s7">one</div></div>
<div class="c"><div id="s8">one</div></div>
<div class="c"><div id="s9"><i></i>one</div></div>
<div class="c"><div id="s10">one</div></div>
<div class="c"><div id="s11">one</div></div>
<div class="c"><div id="s12">one</div></div>
<div class="p"><div id="s13">one</div></div>
<div class="c"><div id="s14">one</div></div>
<div class="c"><div id="s15">one</div></div>
<div class="c"><div id="s16">one</div></div>
<div class="c"><div id="s17">one</div></div>
<div class="c"><div id="s18">one</div></div>
<div class="c"><div id="s19">one</div></div>
<div class="c"><div id="s20">one</div></div>
<div class="c" style="height:40px"><div id="s21">one</div></div>
<div class="c"><div id="s22">one</div></div>
<div class="c"><div id="s23">one</div></div>
<div class="c"><div id="s24">one</div></div>
<div class="c"><div id="s25">one</div></div>
<div class="c"><div id="s26">one</div></div>
<div class="c"><div id="s28">one</div></div>
<div class="c"><div id="s30">one</div></div>
<div class="p"><div id="s31">one</div></div>
<div class="c"><div id="s32">one</div></div>
<div class="c"><div id="t2">one</div></div>
<div class="c"><div id="t4">one</div></div>
<div class="c"><div id="t5">one</div></div>
<div class="c"><div id="t6">one</div></div>
<div class="c"><div id="t7">one</div></div>
<div class="c"><div id="t8">one</div></div>
<div class="c"><div id="t9">one</div></div>
<div class="c"><div id="t10">one</div></div>
<div class="c"><div id="t11">one</div></div>
<div class="c"><div id="t12">one</div></div>
<div class="c"><div id="t13">one</div></div>
<div class="c">a <span id="t15">one</span> b</div>
<div class="c"><div id="t18" style="display:list-item">one</div></div>
<div class="c"><div id="t19" data-x="attr">one</div></div>
<div class="c"><div id="t23">one</div></div>
<div class="c"><div id="t24">one</div></div>
<div class="c"><div id="t25">one</div></div>
<div class="c"><div id="t26"><i style="float:left;width:40px;height:40px"></i>one</div></div>
<div class="c"><div id="t27">one</div></div>
<div class="c"><div id="t28">one</div></div>
<div class="c"><div id="t30">one</div></div>
<div class="c"><div id="s33">one</div></div>
<div class="c"><div id="u1">one</div></div>
<div class="c"><div id="u2">one</div></div>
<div class="c"><div id="u3">one</div></div>
<div class="c"><div id="u4">one</div></div>
<div class="c">a <span id="u5">one</span> b</div>
<div class="c"><div id="u6" style="display:flex">one</div></div>
<div class="c"><div id="u7" style="display:grid">one</div></div>
<div class="c"><div id="u8" style="display:inline-block">one</div></div>
<div class="c"><div id="u9">one</div></div>
<div class="c"><div id="v1" style="display:inline-block">one</div></div>
<div class="c"><div id="v2" style="display:inline-block">one</div></div>
<div class="c"><div id="v5" style="padding:3px;border:2px solid">one</div></div>
<div class="c"><div id="v6" style="padding:3px;border:2px solid">one</div></div>
<div class="c"><div id="v7" style="padding:3px;border:2px solid">one</div></div>
<div class="c"><div id="v8" style="padding:3px;border:2px solid">one</div></div>
<div class="c"><table><tr><td id="v9" style="padding:3px;border:2px solid">one</td></tr></table></div>
<div class="c"><table><tr><td id="v10" style="padding:3px;border:2px solid">one</td></tr></table></div>
<div class="c"><table><tr><td id="v11" style="padding:0;border:0">aaa bbb</td></tr></table></div>
<div class="c"><table><tr><td id="v12" style="padding:0;border:0">one</td></tr></table></div>
<div class="c"><div id="v13" style="float:left">one</div></div>
<div class="c"><div id="v14" style="padding:3px;border:2px solid">one</div></div>
<div class="c"><div style="display:grid"><div id="v15">one</div></div></div>
<div class="c"><div style="display:grid"><div id="v16">one</div></div></div>
<div class="c"><table><tr><td id="v17" style="padding:3px;border:2px solid">one</td></tr></table></div>
<div class="c"><table><tr><td id="w1" style="padding:0;border:0">one</td></tr></table></div>
<div class="c"><div id="w2"><i style="float:left;width:10px;height:25px"></i>one</div></div>
<div class="c"><div id="w3"><i style="float:left;width:10px;height:25px"></i>one</div></div>
<div class="c"><div id="w4" style="display:inline-block"></div></div>
<div class="c"><div id="w5" style="display:inline-block"></div></div>
<div class="c"><div style="display:flex"><div id="w6">one</div></div></div>
<div class="c"><div style="padding:5px"><span id="w7">one</span></div></div>
<div class="c"><div id="w8">one</div></div>
<div class="c"><div id="w9">one</div></div>
<div class="c"><div id="r1">a<i style="float:left;width:10px;height:25px"></i>b</div></div>
<div class="c"><div style="display:flex"><div id="x1" class="xh" style="display:flex">a<span class="xc"></span>b</div></div></div>
<div class="c"><div style="display:inline-flex"><div id="x2" class="xh" style="display:inline-flex">a<span class="xc"></span>b</div></div></div>
<div class="c"><div style="display:flex"><div id="x3" class="xh" style="display:flex">a<span class="xc"></span>b</div></div></div>
<div class="c"><div style="display:flex"><div id="x4" class="xh" style="display:flex">a<span class="xc"></span>b</div></div></div>
<div class="c"><div style="display:flex"><div id="x5" class="xh" style="display:grid">a<span class="xc"></span>b</div></div></div>
<div class="c"><div style="display:flex"><div id="x6" class="xh" style="display:flex;flex-direction:column">a<span class="xc"></span>b</div></div></div>
<div class="c"><div style="display:flex"><div id="x7" class="xh" style="display:grid">a<span class="xc"></span>b</div></div></div>
<div class="c"><div style="display:flex"><div id="x8" class="xh" style="display:flex">a<span class="xc"></span>b<span style="padding:2px;border:1px solid">X</span></div></div></div>
<div class="c"><div style="display:flex"><div id="x9" class="xh" style="display:flex;flex-direction:column">a<span class="xc"></span>b<span style="display:inline;padding:2px;border:1px solid;width:30px">X</span></div></div></div>
<div class="c"><div style="display:flex"><div id="x10" class="xh" style="display:flex">a<span class="xc"></span>b</div></div></div>
<div class="c"><div id="x11" class="xh" style="display:grid">a<span class="xc"></span>b</div></div>
<div class="c"><div id="x12" class="xh" style="display:grid">a<span class="xc"></span>b</div></div>
<div class="c"><div id="x13" class="xh" style="display:grid">a<span class="xc"></span>b</div></div>
)HTML";
    const char* const MEASURE = R"JS((function () {
  var ids = ['s1', 's2', 's3', 's4', 's5', 's6', 's7', 's8', 's9', 's10', 's11', 's12', 's13', 's14', 's15', 's16', 's17', 's18', 's19', 's20', 's21', 's22', 's23', 's24', 's25', 's26', 's28', 's30', 's31', 's32', 't2', 't4', 't5', 't6', 't7', 't8', 't9', 't10', 't11', 't12', 't13', 't15', 't18', 't19', 't23', 't24', 't25', 't26', 't27', 't28', 't30', 'u1', 'u2', 'u3', 'u4', 'u5', 'u6', 'u7', 'u8', 'u9', 's33', 'v1', 'v2', 'v5', 'v6', 'v7', 'v8', 'v9', 'v10', 'v11', 'v12', 'v13', 'v14', 'v15', 'v16', 'v17', 'w1', 'w2', 'w3', 'w4', 'w5', 'w6', 'w7', 'w8', 'w9', 'r1', 'x1', 'x2', 'x3', 'x4', 'x5', 'x6', 'x7', 'x8', 'x9', 'x10', 'x11', 'x12', 'x13'];
  var out = [];
  function n(v) { return String(Math.round(v * 1000) / 1000); }
  for (var i = 0; i < ids.length; i++) {
    var id = ids[i];
    var el = document.getElementById(id);
    var c = el.parentNode;
    var r = el.getBoundingClientRect();
    var cr = c.getBoundingClientRect();
    var cs = getComputedStyle(el);
    var b = getComputedStyle(el, '::before');
    var a = getComputedStyle(el, '::after');
    out.push(id + ':t=' + n(r.top - cr.top) + ',l=' + n(r.left - cr.left) + ',w=' + n(r.width) +
      ',h=' + n(r.height) + ',wh=' + n(cr.height) + ',cs=' + cs.height +
      ',bd=' + b.display + ',bw=' + b.width + ',bh=' + b.height +
      ',ad=' + a.display + ',aw=' + a.width + ',ah=' + a.height +
      ',text=' + el.textContent + ',kids=' + el.childNodes.length);
  }
  return out.join('\n');
})())JS";
    // Chromium 158.0.8127.0, 9 December 2026.
    const char* const EXPECTED[] = {
        "s1:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s2:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=inline,bw=auto,bh=auto,ad=block,aw=300px,ah=12px,text=one,kids=1",
        "s3:t=0,l=0,w=300,h=42,wh=42,cs=42px,bd=block,bw=300px,bh=30px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s4:t=0,l=0,w=300,h=29,wh=29,cs=29px,bd=block,bw=290px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s5:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=block,bw=300px,bh=0px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s6:t=0,l=0,w=300,h=42,wh=42,cs=42px,bd=block,bw=300px,bh=30px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s7:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=inline-block,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s8:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=inline-block,bw=40px,bh=8px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s9:t=0,l=0,w=300,h=50,wh=50,cs=50px,bd=inline,bw=auto,bh=auto,ad=block,aw=300px,ah=0px,text=one,kids=2",
        "s10:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=150px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s11:t=0,l=0,w=300,h=34,wh=34,cs=34px,bd=block,bw=290px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s12:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=block,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s13:t=0,l=0,w=300,h=12,wh=100,cs=12px,bd=block,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s14:t=0,l=0,w=300,h=36,wh=36,cs=36px,bd=block,bw=300px,bh=24px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s15:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s16:t=0,l=0,w=300,h=34,wh=34,cs=34px,bd=block,bw=290px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s17:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=100px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s18:t=0,l=0,w=300,h=44,wh=44,cs=44px,bd=block,bw=150px,bh=32px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s19:t=0,l=0,w=300,h=36,wh=36,cs=36px,bd=block,bw=300px,bh=12px,ad=block,aw=300px,ah=12px,text=one,kids=1",
        "s20:t=0,l=0,w=300,h=48,wh=48,cs=48px,bd=block,bw=30px,bh=36px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s21:t=0,l=0,w=300,h=24,wh=40,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s22:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s23:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=inline,bw=auto,bh=auto,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s24:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=block,bw=auto,bh=auto,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s25:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=none,bw=auto,bh=auto,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s26:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=inline,bw=auto,bh=auto,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s28:t=0,l=0,w=300,h=47,wh=47,cs=47px,bd=block,bw=290px,bh=30px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s30:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s31:t=0,l=0,w=300,h=12,wh=100,cs=12px,bd=block,bw=50px,bh=20px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s32:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=block,bw=50px,bh=20px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t2:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=inline-block,bw=0px,bh=0px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t4:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=table-row,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t5:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=table-cell,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t6:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=table-row-group,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t7:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=table-caption,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t8:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=table-column,bw=0px,bh=0px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t9:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=table-column-group,bw=0px,bh=0px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t10:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t11:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=block,bw=300px,bh=0px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t12:t=0,l=0,w=300,h=42,wh=42,cs=42px,bd=block,bw=300px,bh=30px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t13:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t15:t=0,l=0,w=300,h=24,wh=36,cs=auto,bd=inline,bw=auto,bh=auto,ad=block,aw=300px,ah=12px,text=one,kids=1",
        "t18:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t19:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t23:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t24:t=0,l=0,w=300,h=34,wh=34,cs=34px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t25:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=inline-block,bw=50px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t26:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=2",
        "t27:t=0,l=0,w=300,h=42,wh=42,cs=42px,bd=block,bw=300px,bh=30px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t28:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "t30:t=0,l=0,w=300,h=17,wh=17,cs=17px,bd=block,bw=300px,bh=5px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "u1:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=flex,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "u2:t=0,l=0,w=300,h=>12,wh=*,cs=*,bd=grid,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "u3:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=table,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "u4:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=list-item,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "u5:t=12,l=0,w=300,h=>12,wh=36,cs=auto,bd=block,bw=300px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "u6:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=block,bw=*,bh=12px,ad=block,aw=auto,ah=auto,text=one,kids=1",
        "u7:t=0,l=0,w=300,h=>12,wh=*,cs=*,bd=block,bw=300px,bh=12px,ad=block,aw=auto,ah=auto,text=one,kids=1",
        "u8:t=0,l=0,w=*,h=24,wh=24,cs=24px,bd=block,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "u9:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=contents,bw=auto,bh=auto,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "s33:t=0,l=0,w=300,h=24,wh=24,cs=24px,bd=inline,bw=auto,bh=auto,ad=block,aw=300px,ah=12px,text=one,kids=1",
        "v1:t=0,l=0,w=*,h=12,wh=12,cs=12px,bd=inline,bw=auto,bh=auto,ad=block,aw=0px,ah=10px,text=one,kids=1",
        "v2:t=0,l=0,w=*,h=12,wh=12,cs=12px,bd=inline,bw=auto,bh=auto,ad=block,aw=*,ah=12px,text=one,kids=1",
        "v5:t=0,l=0,w=300,h=22,wh=22,cs=12px,bd=inline-block,bw=0px,bh=6px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "v6:t=0,l=0,w=300,h=32,wh=32,cs=22px,bd=block,bw=290px,bh=10px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "v7:t=0,l=0,w=300,h=22,wh=22,cs=12px,bd=inline-block,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "v8:t=0,l=0,w=300,h=34,wh=34,cs=24px,bd=block,bw=145px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "v9:t=0,l=0,w=*,h=22,wh=22,cs=12px,bd=inline-block,bw=0px,bh=6px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "v10:t=0,l=0,w=*,h=22,wh=22,cs=12px,bd=inline-block,bw=0px,bh=0px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "v11:t=0,l=0,w=*,h=12,wh=12,cs=12px,bd=inline,bw=auto,bh=auto,ad=inline,aw=auto,ah=auto,text=aaa bbb,kids=1",
        "v12:t=0,l=0,w=*,h=22,wh=22,cs=22px,bd=block,bw=*,bh=10px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "v13:t=0,l=0,w=*,h=12,wh=0,cs=12px,bd=inline,bw=auto,bh=auto,ad=block,aw=*,ah=10px,text=one,kids=1",
        "v14:t=0,l=0,w=300,h=34,wh=34,cs=24px,bd=block,bw=290px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "v15:t=0,l=0,w=300,h=22,wh=22,cs=22px,bd=block,bw=300px,bh=10px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "v16:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=inline-block,bw=0px,bh=6px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "v17:t=0,l=0,w=*,h=34,wh=34,cs=24px,bd=block,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "w1:t=0,l=0,w=*,h=42,wh=42,cs=42px,bd=flex,bw=*,bh=30px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "w2:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=inline-block,bw=0px,bh=6px,ad=inline,aw=auto,ah=auto,text=one,kids=2",
        "w3:t=0,l=0,w=300,h=40,wh=40,cs=40px,bd=inline-block,bw=*,bh=30px,ad=inline,aw=auto,ah=auto,text=one,kids=2",
        "w4:t=0,l=0,w=*,h=12,wh=12,cs=12px,bd=flex,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=,kids=0",
        "w5:t=0,l=0,w=*,h=12,wh=12,cs=12px,bd=block,bw=*,bh=12px,ad=inline,aw=auto,ah=auto,text=,kids=0",
        "w6:t=0,l=0,w=20,h=12,wh=12,cs=12px,bd=block,bw=10px,bh=0px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "w7:t=5,l=5,w=290,h=>12,wh=34,cs=auto,bd=block,bw=290px,bh=12px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "w8:t=0,l=0,w=300,h=42,wh=42,cs=42px,bd=flex,bw=300px,bh=30px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "w9:t=0,l=0,w=300,h=36,wh=36,cs=36px,bd=inline-block,bw=300px,bh=24px,ad=inline,aw=auto,ah=auto,text=one,kids=1",
        "r1:t=0,l=0,w=300,h=12,wh=12,cs=12px,bd=inline-block,bw=5px,bh=6px,ad=inline,aw=auto,ah=auto,text=ab,kids=3",
        "x1:t=0,l=0,w=*,h=24,wh=24,cs=18px,bd=block,bw=auto,bh=auto,ad=block,aw=*,ah=12px,text=ab,kids=3",
        "x2:t=0,l=0,w=*,h=24,wh=24,cs=18px,bd=block,bw=auto,bh=auto,ad=block,aw=*,ah=12px,text=ab,kids=3",
        "x3:t=0,l=0,w=*,h=19,wh=19,cs=13px,bd=block,bw=*,bh=10px,ad=block,aw=auto,ah=auto,text=ab,kids=3",
        "x4:t=0,l=0,w=*,h=46,wh=46,cs=40px,bd=block,bw=*,bh=40px,ad=block,aw=auto,ah=auto,text=ab,kids=3",
        "x5:t=0,l=0,w=46,h=54,wh=54,cs=*,bd=block,bw=40px,bh=11px,ad=block,aw=auto,ah=auto,text=ab,kids=3",
        "x6:t=0,l=0,w=46,h=54,wh=54,cs=48px,bd=block,bw=40px,bh=11px,ad=block,aw=auto,ah=auto,text=ab,kids=3",
        "x7:t=0,l=0,w=30,h=60,wh=60,cs=*,bd=block,bw=18px,bh=11px,ad=block,aw=auto,ah=auto,text=ab,kids=3",
        "x8:t=0,l=0,w=*,h=24,wh=24,cs=*,bd=block,bw=auto,bh=auto,ad=block,aw=auto,ah=auto,text=abX,kids=4",
        "x9:t=0,l=0,w=42,h=61,wh=61,cs=*,bd=block,bw=auto,bh=auto,ad=block,aw=auto,ah=auto,text=abX,kids=4",
        "x10:t=0,l=0,w=*,h=19,wh=19,cs=13px,bd=block,bw=40px,bh=11px,ad=block,aw=auto,ah=auto,text=ab,kids=3",
        "x11:t=0,l=0,w=300,h=83,wh=83,cs=*,bd=block,bw=294px,bh=40px,ad=block,aw=auto,ah=auto,text=ab,kids=3",
        "x12:t=0,l=0,w=300,h=53,wh=53,cs=*,bd=block,bw=294px,bh=10px,ad=block,aw=auto,ah=auto,text=ab,kids=3",
        "x13:t=0,l=0,w=300,h=53,wh=53,cs=*,bd=block,bw=294px,bh=10px,ad=block,aw=auto,ah=auto,text=ab,kids=3",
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
    // The value of `key` in a row.
    const auto value_of = [](const std::string& line, const std::string& key) {
        const std::string token = key + "=";
        std::size_t at = line.find(':');
        if (at == std::string::npos) return std::string();
        ++at;
        while (at < line.size()) {
            const std::size_t comma = line.find(',', at);
            const std::string field = line.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
            if (field.compare(0, token.size(), token) == 0) return field.substr(token.size());
            if (comma == std::string::npos) break;
            at = comma + 1;
        }
        return std::string();
    };

    int wrong = 0;
    int asked = 0;
    int whole = 0;
    for (const char* expected : EXPECTED) {
        const std::string want(expected);
        const std::string name = want.substr(0, want.find(':'));
        const std::string line = line_of(name);
        if (line.empty()) {
            std::cerr << "generated box: " << name << ": the page has no such row\n";
            ++wrong;
            continue;
        }
        bool exact = true;
        const int wrong_before = wrong;
        std::size_t at = want.find(':') + 1;
        while (at <= want.size()) {
            const std::size_t comma = want.find(',', at);
            const std::string field = want.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
            const std::size_t eq = field.find('=');
            const std::string key = field.substr(0, eq);
            const std::string value = field.substr(eq + 1);
            const std::string answer = value_of(line, key);
            ++asked;
            bool agrees = true;
            if (value == "*") {
                agrees = !answer.empty();
                exact = false;
            } else if (!value.empty() && (value[0] == '>' || value[0] == '<')) {
                agrees = !answer.empty() && (value[0] == '>' ? std::stod(answer) > std::stod(value.substr(1))
                                                            : std::stod(answer) < std::stod(value.substr(1)));
                exact = false;
            } else {
                agrees = answer == value;
            }
            if (!agrees) {
                std::cerr << "generated box: " << name << " " << key << ": got " << answer << ", want " << value << "\n";
                ++wrong;
            }
            if (comma == std::string::npos) break;
            at = comma + 1;
        }
        if (exact && wrong == wrong_before) ++whole;
    }

    assert(wrong == 0);
    std::printf("      [990] %d answers on %zu generated boxes agree with Chromium 158; %d boxes are its whole row\n",
                asked, sizeof(EXPECTED) / sizeof(EXPECTED[0]), whole);
}
