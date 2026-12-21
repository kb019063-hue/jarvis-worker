// Phase 1276: an inline element that is a child of a flex or grid container
// is an item, and an item is blockified (CSS Display 3 §2.7, CSS Flexbox 1
// §4, CSS Grid 1 §4). It used to be left the inline box it is in the tree,
// which no item layout ever positions: its rectangle was `0 0 0 0`,
// `offsetWidth` 0, `getClientRects()` empty, and the computed `display`
// stayed `inline`, where Chromium 158 (measured on this exact markup with
// tools/watch/chrome.sh, page and script beside this file's numbers) gives a
// real rectangle, one client rect, `display: block`, and the item standing
// beside the container's other items. The text widths below are the
// engine's, which are Chromium's to a tenth on this markup; the heights are
// 19 on both sides now -- the engine's content area stands in its
// half-leading (Phase 1253), so the 19-vs-20 line-height fault this row
// carried in #1160 is gone, and the grid item's stretch answers the
// browser's 800 exactly. The tree is built by script, as suite 994 builds
// its: a `TestPage` that loads a whole page never re-runs its layout for a
// tree it already laid out empty; appending to `document.body` does.
TEST(an_inline_element_that_is_a_flex_item_has_a_rectangle) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0');
        function el(tag, style, text, id) {
            var e = document.createElement(tag);
            if (style) e.setAttribute('style', style);
            if (id) e.setAttribute('id', id);
            if (text !== undefined) e.textContent = text;
            return e;
        }
        var nav1 = el('div', 'display:flex', undefined, 'nav1');
        nav1.appendChild(el('span', undefined, 'logo', 's1'));
        document.body.appendChild(nav1);
        var nav5 = el('div', 'display:inline-flex', undefined, 'nav5');
        nav5.appendChild(el('span', undefined, 'inline', 's5'));
        document.body.appendChild(nav5);
        var g1 = el('div', 'display:grid', undefined, 'g1');
        g1.appendChild(el('span', undefined, 'gridspan', 'gs'));
        document.body.appendChild(g1);
        var nav3 = el('div', 'display:flex', undefined, 'nav3');
        nav3.appendChild(el('a', undefined, 'one', 'a1'));
        nav3.appendChild(el('a', undefined, 'two', 'a2'));
        var wrap3 = el('div', 'display:flex');
        wrap3.appendChild(nav3);
        document.body.appendChild(wrap3);
        var nav4 = el('div', 'display:flex', undefined, 'nav4');
        nav4.appendChild(el('b', undefined, 'bold', 'b1'));
        nav4.appendChild(el('i', undefined, 'it', 'i1'));
        nav4.appendChild(el('em', undefined, 'em', 'e1'));
        var wrap4 = el('div', 'display:flex');
        wrap4.appendChild(nav4);
        document.body.appendChild(wrap4);
        var c1 = el('div', 'display:flex');
        c1.appendChild(el('div', undefined, 'divitem', 'divitem'));
        c1.appendChild(el('span', 'display:block', 'blkspan', 'blk'));
        document.body.appendChild(c1);
        var c2 = el('div', 'display:flex');
        var bi = el('div', undefined, undefined, 'blockitem');
        bi.appendChild(el('span', undefined, 'inner', 'inner'));
        c2.appendChild(bi);
        document.body.appendChild(c2);
        var c3 = el('div');
        c3.appendChild(el('span', undefined, 'plain', 'plainspan'));
        document.body.appendChild(c3);
        var c6 = el('div', 'display:flex');
        c6.appendChild(el('span', 'display:inline-block', 'ib', 'ib'));
        document.body.appendChild(c6);
        var c7 = el('div', 'display:flex');
        c7.appendChild(el('span', undefined, 'x', 'sib1'));
        c7.appendChild(el('span', undefined, 'y', 'sib2'));
        document.body.appendChild(c7);
        // The watch's return of 16 December asked the two elements that are
        // no items at all: a `br` and a `wbr` stand in the run of text
        // around them (Chromium 158 keeps `a<br>b` of a flex column one
        // anonymous item of two lines, the container 40px high, where the
        // `br` as an item is a 400x20 box that makes it 60).
        var brcol = el('div', 'display:flex;flex-direction:column', undefined, 'brcol');
        brcol.appendChild(document.createTextNode('a'));
        brcol.appendChild(el('br', undefined, undefined, 'thebr'));
        brcol.appendChild(document.createTextNode('b'));
        document.body.appendChild(brcol);
        var wbgrid = el('div', 'display:grid', undefined, 'wbgrid');
        wbgrid.appendChild(document.createTextNode('a'));
        wbgrid.appendChild(el('wbr', undefined, undefined, 'thewbr'));
        wbgrid.appendChild(document.createTextNode('b'));
        document.body.appendChild(wbgrid);
        // And the element's padding on the item once: the inner inline box
        // sheds the box model it passes to the item.
        var prow = el('div', 'display:flex', undefined, 'prow');
        prow.appendChild(el('span', 'padding:5px', 'xy', 'padded'));
        prow.appendChild(el('span', undefined, 'xy', 'plainxy'));
        document.body.appendChild(prow);
        function rect(id) {
            var b = document.getElementById(id).getBoundingClientRect();
            return [b.left, b.top, b.width, b.height];
        }
        function width(id) { return Math.round(rect(id)[2] * 10) / 10; }
        function height(id) { return Math.round(rect(id)[3] * 10) / 10; }
        function leftOf(id) { return Math.round(rect(id)[0] * 10) / 10; }
        function topOf(id) { return Math.round(rect(id)[1] * 10) / 10; }
        function disp(id) { return getComputedStyle(document.getElementById(id)).display; }
        function rects(id) { return document.getElementById(id).getClientRects().length; }
        function offs(id) { var e = document.getElementById(id);
            return e.offsetWidth + 'x' + e.offsetHeight + '+' + e.offsetLeft + '+' + e.offsetTop; }
    )JS");
    // The row's first question, Chromium 158's shape: the span of
    // `nav { display: flex }` has a rectangle, not the empty one.
    assert(js.eval("rect('s1').every(function (v) { return isFinite(v); })").to_string() == "true");
    assert(js.eval("width('s1') > 0 && height('s1') > 0").to_string() == "true");
    // Chromium 158 measures the text at 34.2; the engine's text is the
    // browser's to a tenth, and its 19px height is the browser's (the
    // content area stands in its half-leading, Phase 1253).
    assert(js.eval("width('s1')").to_string() == "34.2");
    assert(js.eval("height('s1')").to_string() == "19");
    // The item stands inside its container.
    assert(js.eval("rect('s1')[0] >= rect('nav1')[0] && rect('s1')[2] + rect('s1')[0] <= rect('nav1')[0] + rect('nav1')[2]")
               .to_string() == "true");
    assert(js.eval("rect('s1')[1] >= rect('nav1')[1] && rect('s1')[3] + rect('s1')[1] <= rect('nav1')[1] + rect('nav1')[3]")
               .to_string() == "true");
    // The offsets answer, not `0x0+0+0`.
    assert(js.eval("offs('s1')").to_string() == "34x19+0+0");
    // The computed `display` is the blockified one, and the client rects
    // list is the one rect the browser gives.
    assert(js.eval("disp('s1')").to_string() == "block");
    assert(js.eval("rects('s1')").to_string() == "1");
    // An inline-flex container's inline child: the same item.
    assert(js.eval("width('s5')").to_string() == "43.5");
    assert(js.eval("disp('s5')").to_string() == "block");
    assert(js.eval("rects('s5')").to_string() == "1");
    // A grid container's inline child, the row's "likely the same": it is.
    // Chromium 158 answers the container's full width (800 on this markup,
    // where the engine's shell page says 800 too); the item stretches to it,
    // so the relation is the answer either way. (This suite's TestPage is
    // 784 wide, where a shell page is 800.)
    assert(js.eval("width('gs') === Math.round(document.getElementById('g1').getBoundingClientRect().width * 10) / 10")
               .to_string() == "true");
    assert(js.eval("width('gs') > 0").to_string() == "true");
    assert(js.eval("disp('gs')").to_string() == "block");
    // Two links of a navigation bar stand beside each other, in order.
    assert(js.eval("width('a1')").to_string() == "29.8");
    assert(js.eval("width('a2')").to_string() == "29.1");
    assert(js.eval("leftOf('a2') >= leftOf('a1') + width('a1')").to_string() == "true");
    assert(js.eval("topOf('a2') === topOf('a1')").to_string() == "true");
    // Three inline elements of three kinds, each an item, in a row.
    assert(js.eval("width('b1')").to_string() == "39.4");
    assert(js.eval("width('i1')").to_string() == "10.7");
    assert(js.eval("width('e1')").to_string() == "25.4");
    assert(js.eval("leftOf('i1') >= leftOf('b1') + width('b1') && leftOf('e1') >= leftOf('i1') + width('i1')")
               .to_string() == "true");
    // The controls `main` has right are what they were.
    assert(js.eval("disp('divitem')").to_string() == "block");
    assert(js.eval("width('divitem')").to_string() == "60.2");
    assert(js.eval("disp('blk')").to_string() == "block");
    assert(js.eval("width('blk')").to_string() == "62.3");
    // A `span` in a block that is itself the flex item is not a flex item:
    // it stays inline, laid out in its block's line.
    assert(js.eval("disp('inner')").to_string() == "inline");
    // Chromium 158 measures the text at 41.2; the engine rounds to 41.1
    // here (its own sub-pixel, on `main` too).
    assert(js.eval("width('inner')").to_string() == "41.1");
    // A `span` in a plain block is not a flex item either.
    assert(js.eval("disp('plainspan')").to_string() == "inline");
    assert(js.eval("width('plainspan')").to_string() == "39");
    // An `inline-block` child of a flex container is blockified to a block
    // item: Chromium 158 answers `block`, 14.6 wide.
    assert(js.eval("disp('ib')").to_string() == "block");
    assert(js.eval("width('ib')").to_string() == "14.6");
    // Two inline items of one container: the second stands beside the
    // first, not under it.
    assert(js.eval("width('sib1')").to_string() == "9.5");
    assert(js.eval("leftOf('sib2') >= leftOf('sib1') + width('sib1')").to_string() == "true");
    // The computed `display` blockifies an `inline-block` item through the
    // read path too: a nested ask through `cssText`-independent doors.
    assert(js.eval("getComputedStyle(document.getElementById('s1')).getPropertyValue('display')")
               .to_string() == "block");
    // A `br` of a flex column stays in the run of text it stands in and is
    // no item: the container is two 19px lines, 38, as the browser's
    // (normal line-height on this markup; the watch's fx page carried
    // line-height:20px and measured 40), where the `br` as an item of its
    // own made it 60. Its rectangle is the engine's own
    // fault, on `main` too -- the browser gives it a 0-wide 19px one at the
    // end of the first line, and the engine gives no element's `br` a
    // rectangle anywhere, in a plain block as well. Its computed `display`
    // still blockifies, as the browser reads it.
    assert(js.eval("height('brcol')").to_string() == "38");
    assert(js.eval("offs('thebr').split('+')[0]").to_string() == "0x0");
    assert(js.eval("rects('thebr')").to_string() == "0");
    assert(js.eval("disp('thebr')").to_string() == "block");
    // A `wbr` likewise: no rectangle, no box, `display: block`. The grid
    // here is 38px high where the browser has 19: the engine makes two
    // anonymous items of the text around it where the browser keeps one
    // line, `main`'s own road, on `main` too.
    assert(js.eval("offs('thewbr').split('+')[0]").to_string() == "0x0");
    assert(js.eval("rects('thewbr')").to_string() == "0");
    assert(js.eval("disp('thewbr')").to_string() == "block");
    assert(js.eval("height('wbgrid')").to_string() == "38");
    // The element's padding is on the item once: the padded span is its
    // plain neighbour plus the 10px of padding, 28.9 with 18.9 at this
    // page's font, where both boxes carrying the style measured 38.9
    // (Chromium 158 measures the pair 29.27 and 19.27 at its monospace and
    // answers the item's offsets 29 and 30, as the engine does). The plain
    // neighbour is stretched to the padded item's 30px: `align-items`
    // stretch, as the browser lays the row.
    assert(js.eval("width('padded') === width('plainxy') + 10").to_string() == "true");
    assert(js.eval("width('padded')").to_string() == "28.9");
    assert(js.eval("offs('padded').split('+')[0]").to_string() == "29x29");
    assert(js.eval("offs('plainxy').split('+')[0]").to_string() == "19x29");
    // The container's own answers did not move.
    assert(js.eval("disp('nav1')").to_string() == "flex");
    assert(js.eval("disp('g1')").to_string() == "grid");
    assert(js.eval("disp('nav5')").to_string() == "inline-flex");
}
