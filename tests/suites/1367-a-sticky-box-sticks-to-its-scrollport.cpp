// Phase 1367, finding 1367: `position: sticky` was a keyword the parser took
// and nothing else knew. There was no `Position::Sticky`, so the cascade left
// the box `static` and it scrolled away like any other box.
//
// CSS Position 3 §3.4: a sticky box stays in flow and is shifted towards its
// scrollport's *sticky view rectangle* — the scrollport's padding box inset by
// the box's own `top`/`right`/`bottom`/`left` — by the smallest offset that
// brings it inside, and never so far that it leaves its containing block.
//
// Every number below was measured in Chromium 158.0.8127.0 on 22 December 2026
// on a page of sized `div`s (no text, so no font's metrics enter them). The
// first page is a 100x100 `overflow: hidden` port holding 300px of content with
// `top: 10px` on a 20px box:
//
//   scrollTop 0 sticks it at 10 at once — the inset moves the box even before
//   anything scrolls; 50 and 150 leave it at 10; 280 is where the containing
//   block's end catches it, so it answers 0, then -10 and -40 as the port
//   scrolls past that.
//
// The rest of the page covers `bottom`, `left`, a `top` larger than the port, a
// sticky box with no scrollport ancestor (it does not move) and a sticky box
// with a child of its own (the child moves with it).
TEST(a_sticky_box_sticks_to_its_scrollport) {
    using namespace litebird;
    TestPage page;
    page.js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0');
        var sheet = document.createElement('style');
        sheet.textContent = 'div{box-sizing:border-box}';
        document.documentElement.appendChild(sheet);
        document.body.innerHTML = [
            "<div id=s style='width:100px;height:100px;overflow:hidden;position:relative'>",
            "<div id=cb style='height:300px'>",
            "<div id=stick style='position:sticky;top:10px;height:20px;width:100px'></div>",
            "<div style='height:400px;width:10px'></div></div></div>",
            "<div id=a style='width:100px;height:100px;overflow:hidden'>",
            "<div style='height:50px;width:10px'></div>",
            "<div id=bot style='position:sticky;bottom:10px;height:20px;width:100px'></div>",
            "<div style='height:400px;width:10px'></div></div>",
            "<div id=b style='width:100px;height:100px;overflow:hidden;white-space:nowrap'>",
            "<div id=lef style='position:sticky;left:15px;height:20px;width:40px;display:inline-block'></div>",
            "<div style='display:inline-block;width:400px;height:10px'></div></div>",
            "<div id=c style='width:100px;height:100px;overflow:hidden'>",
            "<div id=big style='position:sticky;top:200px;height:20px;width:100px'></div>",
            "<div style='height:300px;width:10px'></div></div>",
            "<div id=d style='position:sticky;top:10px;height:20px;width:100px'></div>",
            "<div style='height:200px'></div>",
            "<div id=e style='width:100px;height:100px;overflow:hidden'>",
            "<div id=wrap style='position:sticky;top:5px;height:30px;width:100px'>",
            "<div id=kid style='height:10px;width:10px'></div></div>",
            "<div style='height:300px;width:10px'></div></div>"
        ].join('');
        var failures = [];
        var checks = 0;
        function ok(name, got, want, why) {
            checks++;
            if (got !== want) failures.push(name + ': ' + got + ' not ' + want + ' (' + why + ')');
        }
        function rectTop(id) { return document.getElementById(id).getBoundingClientRect().y; }
        function rectLeft(id) { return document.getElementById(id).getBoundingClientRect().x; }
        try {
            ok('computed', getComputedStyle(document.getElementById('stick')).position, 'sticky',
               'the cascade keeps the keyword');
            var s = document.getElementById('s');
            var tops = [0, 50, 150, 280, 290, 320];
            var wants = [10, 10, 10, 0, -10, -40];
            for (var i = 0; i < tops.length; i++) {
                s.scrollTop = tops[i];
                ok('top@' + tops[i], rectTop('stick'), wants[i],
                   'stuck inside the sticky view rectangle, then released at the containing block');
            }
            var a = document.getElementById('a');
            ok('bottom@0', rectTop('bot'), 150, 'the flow put it there');
            a.scrollTop = 40;
            ok('bottom@40', rectTop('bot'), 110, 'bottom:10px holds it to the port`s far edge');
            var b = document.getElementById('b');
            b.scrollLeft = 200;
            ok('left@200', rectLeft('lef'), 15, 'left:15px holds it, in the line`s own width');
            var c = document.getElementById('c');
            c.scrollTop = 0;
            ok('big@0', rectTop('big'), 500, 'a top larger than the port travels its content');
            c.scrollTop = 250;
            ok('big@250', rectTop('big'), 380, 'and stops at the containing block`s end');
            ok('noport', rectTop('d'), 400, 'with no scrollport ancestor it does not move');
            var e = document.getElementById('e');
            e.scrollTop = 120;
            ok('nested', rectTop('wrap'), 625, 'the port`s content is the room it has');
            ok('nested child', rectTop('kid'), 625, 'a child of a sticky box moves with it');
        } catch (err) {
            failures.push('threw: ' + err);
        }
        if (checks !== 15) failures.push('only ' + checks + ' of 15 checks ran');
        window.__failures = failures.join('; ');
    )JS");
    auto failures = page.js.eval("window.__failures").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
