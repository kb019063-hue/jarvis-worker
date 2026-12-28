// Phase 1504, finding 1504: `min-width` and `min-height` are `auto` in the
// cascade and `0px` in the computed style, for every box but an item of a flex
// or grid container -- where `auto` is the content-based minimum only the
// layout can find (CSS Sizing 3 §4.1). This engine answered the initial `auto`
// on everything, so `getComputedStyle(el).minWidth` was `auto` on a block, a
// float, a table cell and an `<img>`, where Chromium 158 answers `0px`. Every
// reading below was taken through the same script from Chromium 158.0.8127.0,
// which agrees on all 24 (`/tmp/s1504/p{,c}.js`); the page is a 300px block
// with `font: 10px/12px monospace`.
//
// A generated box is an item of the box its originating element made, so the
// `::before` of a flex *container* keeps `auto` while the `::before` of a flex
// *item* is `0px` -- the reverse of the element's own answer, and both
// references agree.
TEST(min_width_and_min_height_compute_auto_to_zero_unless_an_item) {
    using namespace litebird;
    TestPage page;
    page.load(
        "<!doctype html><html><head><style>"
        "#fc::before { content: 'x' } #fi::before { content: 'x' }"
        "#c3::before { content: 'x' }"
        ".mm { min-width: 5px }"
        "</style></head><body style='margin:0;font:10px/12px monospace'>"
        "<div id='wrap' style='width:300px'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    const std::string at =
        "function add(style, tag) { var d = document.createElement(tag || 'div');"
        " document.getElementById('wrap').appendChild(d);"
        " if (style) d.setAttribute('style', style); return d; }"
        " function minOf(label, el, pseudo) { var cs = getComputedStyle(el, pseudo);"
        " return label + '=' + cs.minWidth + '/' + cs.minHeight; }";

    {
        // Every box that is no item of a flex or grid container answers the
        // zero: a block, an explicitly written `auto`, an inline, an
        // inline-block, a float, an absolutely positioned box, a table cell, a
        // replaced element, `display: contents` and a vertical writing mode.
        assert(ask(at + "var sp = document.createElement('span'); sp.textContent = 'x';"
                          " document.getElementById('wrap').appendChild(sp);"
                          " var tb = document.createElement('table');"
                          " tb.innerHTML = '<tr><td id=cell>x</td></tr>';"
                          " document.getElementById('wrap').appendChild(tb);"
                          " var img = document.createElement('img');"
                          " document.getElementById('wrap').appendChild(img);"
                          " return [minOf('block', add('')),"
                          " minOf('explicit', add('min-width: auto; min-height: auto')),"
                          " minOf('inline', sp),"
                          " minOf('inline-block', add('display: inline-block')),"
                          " minOf('float', add('float: left; width: 10px')),"
                          " minOf('absolute', add('position: absolute; top: 0; left: 0')),"
                          " minOf('cell', document.getElementById('cell')),"
                          " minOf('img', img),"
                          " minOf('contents', add('display: contents')),"
                          " minOf('vertical', add('writing-mode: vertical-rl'))].join(' ');") ==
               "block=0px/0px explicit=0px/0px inline=0px/0px inline-block=0px/0px "
               "float=0px/0px absolute=0px/0px cell=0px/0px img=0px/0px "
               "contents=0px/0px vertical=0px/0px");
    }
    {
        // An item keeps `auto`, whichever axis its container runs in and
        // whichever `flex`/`grid` spelling made it one; the container itself is
        // no item and answers the zero.
        assert(ask(at + "function item(container) { var c = add(container);"
                          " var i = document.createElement('div'); c.appendChild(i); return i; }"
                          " return [minOf('flex-item', item('display: flex')),"
                          " minOf('column-item', item('display: flex; flex-direction: column; height: 60px')),"
                          " minOf('grid-item', item('display: grid')),"
                          " minOf('inline-flex-item', item('display: inline-flex')),"
                          " minOf('inline-grid-item', item('display: inline-grid')),"
                          " minOf('vertical-item', item('display: flex; writing-mode: vertical-rl')),"
                          " minOf('flex-container', add('display: flex')),"
                          " minOf('grid-container', add('display: grid'))].join(' ');") ==
               "flex-item=auto/auto column-item=auto/auto grid-item=auto/auto "
               "inline-flex-item=auto/auto inline-grid-item=auto/auto "
               "vertical-item=auto/auto flex-container=0px/0px grid-container=0px/0px");
    }
    {
        // A generated box is an item of the box its originating element made:
        // the `::before` of a flex container is `auto`, and the `::before` of a
        // flex item is the zero.
        assert(ask(at + "var c = add('display: flex'); c.id = 'fc';"
                          " var holder = add('display: flex');"
                          " var i = document.createElement('div'); i.id = 'fi'; holder.appendChild(i);"
                          " return [minOf('container-before', c, '::before'),"
                          " minOf('item-before', i, '::before')].join(' ');") ==
               "container-before=auto/auto item-before=0px/0px");
    }
    {
        // A `display: contents` element generates no box of its own, so it is
        // no item and its min sizes are the zero; its children's boxes stand
        // where its own would have, so they *are* items of the container it
        // sits in and keep `auto`, however many `contents` levels the chain
        // has. The pseudo of a `contents` element stands there too. (Chromium's
        // answers, and Virel's send-back of 27 December 2026, which found the
        // child reading `0px` and the element `auto`.)
        assert(ask(at + "var c = add('display: flex');"
                          " c.innerHTML = '<div id=c1 style=\"display:contents\"><span id=c1s>b</span></div>'"
                          " + '<div id=c2 style=\"display:contents\"><div style=\"display:contents\">'"
                          " + '<span id=c2s>c</span></div></div>'"
                          " + '<div id=c3 style=\"display:contents\">f</div>';"
                          " return [minOf('contents-in-flex', document.getElementById('c1')),"
                          " minOf('contents-child', document.getElementById('c1s')),"
                          " minOf('deep-contents-child', document.getElementById('c2s')),"
                          " minOf('before-of-contents', document.getElementById('c3'), '::before')].join(' ');") ==
               "contents-in-flex=0px/0px contents-child=auto/auto "
               "deep-contents-child=auto/auto before-of-contents=auto/auto");
    }
    {
        // Only the keyword moves: a written length, an intrinsic-size keyword,
        // a value the grammar refuses and an inherited one all answer what they
        // answered before, and a declaration in a rule is read the same way.
        assert(ask(at + "var cl = add(''); cl.className = 'mm';"
                          " return [minOf('min-content', add('min-width: min-content')),"
                          " minOf('invalid', add('min-width: red')),"
                          " minOf('class', cl),"
                          " minOf('inherit', add('min-width: inherit'))].join(' ');") ==
               "min-content=min-content/0px invalid=0px/0px class=5px/0px inherit=0px/0px");
    }
}
