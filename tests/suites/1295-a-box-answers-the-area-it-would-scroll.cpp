// Phase 1295, finding 1295: `scrollWidth` and `scrollHeight` answered the
// padding box, so an overflowing box reported the size it *shows* rather than
// the size it would scroll, and no cascade of the engine could tell the two
// apart. CSSOM View §7.2 makes both the box's *scrolling area*: its scrollable
// overflow (CSS Overflow 3 §2.2) — the union of the padding box with the boxes
// its descendants' contents reach — rounded to the nearest integer.
//
// Every number below was measured in Chromium 158 on the watch, on a page of
// sized `div`s only, so the answers turn on geometry and not on a font's
// metrics — the shapes on 5 December 2026, and every `overflow` pair again on
// 21 December, which is what separated `visible` from a scroll container:
//
//   A box answers its content at any `overflow` value, `visible` included: it
//   is not the scroll *container* that has a scrolling area, it is the box.
//   Floats and absolutely positioned descendants count, because their boxes are
//   content; a descendant that clips its content stops the walk, because what
//   overflows it is reachable by scrolling *it*.
//
//   Content that fits answers the padding box. Content that overflows answers
//   the content, and a *scroll container* answers the content plus its
//   trailing padding: `padding: 5px` around a 200px child is 210 under
//   `overflow: hidden` and 205 under `overflow: visible`, whose box has no
//   scrolling area to hold that padding. The same box holding a child that
//   fits answers 110 either way.
//
//   Only the bottom-right extent counts — content past the top or the left edge
//   is not reachable — and the answer is rounded to the nearest integer, not
//   up: 109.4 is 109 and 109.6 is 110.
//
//   A descendant's border box is what counts, not its margin box: a block wider
//   than its containing block is given a negative used margin, and the browser
//   answers the box (a 200px child in a 100px box is 200).
//
// The scrolling itself was still open when this phase landed: the offsets
// stayed zero whatever was assigned. Phase 1355 made them real, and the last two
// checks now record the clamp the areas above imply. Text that overflows its line box
// is not measured either — a text box is as wide as the line it was set in, not
// as its glyphs — so this page has no text in the boxes it measures.
TEST(a_box_answers_the_area_it_would_scroll) {
    using namespace litebird;
    TestPage page;
    page.js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0');
        var sheet = document.createElement('style');
        sheet.textContent = '.box{width:100px;height:50px}';
        document.documentElement.appendChild(sheet);
        document.body.innerHTML = [
            "<div id=v class=box><div style='height:100px;width:200px'></div></div>",
            "<div id=h class=box style='overflow:hidden'><div style='height:100px;width:200px'></div></div>",
            "<div id=fit class=box style='overflow:hidden'></div>",
            "<div id=f class=box style='overflow:hidden'><div style='float:left;height:70px;width:150px'></div></div>",
            "<div id=ab class=box style='overflow:hidden;position:relative'>",
            "<div style='position:absolute;top:60px;left:140px;height:30px;width:40px'></div></div>",
            "<div id=p5 class=box style='padding:5px'><div style='height:10px;width:200px'></div></div>",
            "<div id=hp5 class=box style='padding:5px;overflow:hidden'><div style='height:10px;width:200px'></div></div>",
            "<div id=pl class=box style='padding-left:5px'><div style='height:10px;width:200px'></div></div>",
            "<div id=pr class=box style='padding-right:5px'><div style='height:10px;width:200px'></div></div>",
            "<div id=hr class=box style='padding-right:5px;overflow:hidden'><div style='height:10px;width:200px'></div></div>",
            "<div id=pf class=box style='padding:5px'></div>",
            "<div id=hpf class=box style='padding:5px;overflow:hidden'></div>",
            "<div id=pt class=box style='padding-top:5px'><div style='height:100px;width:10px'></div></div>",
            "<div id=pb class=box style='padding-bottom:5px'><div style='height:100px;width:10px'></div></div>",
            "<div id=hb class=box style='padding-bottom:5px;overflow:hidden'><div style='height:100px;width:10px'></div></div>",
            "<div id=bd class=box style='overflow:hidden;padding:5px;border:2px solid'>",
            "<div style='height:100px;width:200px'></div></div>",
            "<div id=r4 class=box style='overflow:hidden'><div style='margin-left:99.4px;height:10px;width:10px'></div></div>",
            "<div id=r6 class=box style='overflow:hidden'><div style='margin-left:99.6px;height:10px;width:10px'></div></div>",
            "<div id=r7 class=box style='overflow:hidden'><div style='height:50.4px;width:10px'></div></div>",
            "<div id=neg class=box style='overflow:hidden'><div style='margin-left:-30px;height:10px;width:10px'></div></div>",
            "<div id=nest class=box style='overflow:hidden'>",
            "<div style='width:40px;height:20px;overflow:hidden'><div style='width:300px;height:300px'></div></div></div>",
            "<div id=deep class=box style='overflow:hidden'><div><div><div style='height:80px;width:20px'></div></div></div></div>",
            "<div id=relwrap class=box style='position:relative'>",
            "<div id=statwrapper class=box><div style='position:absolute;left:200px;top:150px;width:40px;height:30px'></div></div></div>",
            "<div id=stathid class=box style='overflow:hidden'><div style='position:absolute;left:200px;top:150px;width:40px;height:30px'></div></div>",
            "<div id=oxpad class=box style='overflow-x:hidden;padding-right:30px'><div style='width:130px;height:20px'></div></div>"
        ].join('');

        var failures = [];
        var checks = 0;
        function check(id, w, h, cw, ch, why) {
            ++checks;
            var e = document.getElementById(id);
            if (!e) { failures.push(id + ': no such element'); return; }
            var got = e.scrollWidth + 'x' + e.scrollHeight + ' ' + e.clientWidth + 'x' + e.clientHeight;
            var want = w + 'x' + h + ' ' + cw + 'x' + ch;
            if (got !== want) failures.push(id + ' (' + why + '): ' + got + ' not ' + want);
        }
        try {
            check('v', 200, 100, 100, 50, 'a visible box answers its content');
            check('h', 200, 100, 100, 50, 'a scroll container answers it too');
            check('fit', 100, 50, 100, 50, 'an empty box is its padding box');
            check('f', 150, 70, 100, 50, 'a float is content');
            check('ab', 180, 90, 100, 50, 'an absolutely positioned box is content');
            check('p5', 205, 60, 110, 60, 'a visible box adds no trailing padding');
            check('hp5', 210, 60, 110, 60, 'a scroll container adds its trailing padding');
            check('pl', 205, 50, 105, 50, 'leading padding is where the extent starts');
            check('pr', 200, 50, 105, 50, 'a visible box answers the content alone');
            check('hr', 205, 50, 105, 50, 'a scroll container answers the content and its padding');
            check('pf', 110, 60, 110, 60, 'padding with nothing overflowing is the padding box');
            check('hpf', 110, 60, 110, 60, 'the floor is the same for a scroll container');
            check('pt', 100, 105, 100, 55, 'a taller child overflows below');
            check('pb', 100, 100, 100, 55, 'a visible box adds no bottom padding');
            check('hb', 100, 105, 100, 55, 'a scroll container does');
            check('bd', 210, 110, 110, 60, 'a border is not part of the extent');
            check('r4', 109, 50, 100, 50, '109.4 rounds to 109');
            check('r6', 110, 50, 100, 50, '109.6 rounds to 110');
            check('r7', 100, 50, 100, 50, '50.4 settles back to the padding box');
            check('neg', 100, 50, 100, 50, 'the top-left extent is not reachable');
            check('nest', 100, 50, 100, 50, 'a clipping descendant stops the walk');
            check('deep', 100, 80, 100, 50, 'a plain one passes its extent up');
            // An out-of-flow box belongs to its containing block, so the static
            // wrapper inside a positioned one takes nothing from it, and the
            // fixed box belongs to the viewport.
            check('statwrapper', 100, 50, 100, 50, 'an absolute box belongs to its positioned ancestor');
            check('stathid', 100, 50, 100, 50, 'clipping changes nothing about that');
            // Overflow is measured against the content box: a 130px child in a
            // `width:100px` box with `padding-right:30px` overflows.
            check('oxpad', 160, 50, 130, 50, 'the content box is what overflows, the padding box the floor');
            // The offsets were 0 when this phase landed; Phase 1355 made them a
            // number the engine scrolls by, and the clamp is what these two
            // areas say it is: 200 wide of content in a 100 box, 100 tall in 50.
            var d = document.getElementById('h');
            d.scrollTop = 1000;
            d.scrollLeft = 1000;
            if (d.scrollTop !== 50) failures.push('scrollTop answers ' + d.scrollTop + ', not 50');
            if (d.scrollLeft !== 100) failures.push('scrollLeft answers ' + d.scrollLeft + ', not 100');
        } catch (err) {
            failures.push('threw: ' + err);
        }
        if (checks !== 25) failures.push('only ' + checks + ' of 18 checks ran');
        window.__failures = failures.join('; ');
    )JS");
    auto failures = page.js.eval("window.__failures").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
