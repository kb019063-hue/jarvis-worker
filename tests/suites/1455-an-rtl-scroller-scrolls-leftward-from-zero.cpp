// Phase 1455, finding 1455: every scroller moved rightward from zero. A
// right-to-left box had no leftward side at all — `scrollLeft = -100` came back
// `0` and `scrollLeft = 100` came back `100`, where Chromium puts the offsets
// on the negative side of zero and refuses the positive one — and the page was
// fixed on the same side whatever its direction said.
//
// CSSOM View §7 gives a scrolling box an origin, and the origin of the
// horizontal axis is the box's inline start: a scroller whose own computed
// `direction` is `rtl` runs from the right edge leftward, so its offsets are
// negative and its furthest is minus the scrollable width. The page's side is
// the **body's** direction, not the root element's.
//
// Every number below was measured in Chromium 158.0.8127.0 on 27 December 2026
// on the page this suite builds: a 200px `dir="rtl"` port holding 500px of
// content, a 200px LTR port, a `direction: rtl` box with no attribute, a box
// inheriting its parent's `dir="rtl"`, and a page whose body is `dir="rtl"`
// while its root is `dir="ltr"` under 3000px of content.
TEST(an_rtl_scroller_scrolls_leftward_from_zero) {
    using namespace litebird;
    TestPage page;
    page.js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0');
        document.body.innerHTML = [
            "<div id=a dir='rtl' style='width:200px;height:60px;overflow:auto'>",
            "<div style='width:500px;height:200px'>wide</div></div>",
            "<div id=d dir='ltr' style='width:200px;height:60px;overflow:auto'>",
            "<div style='width:500px;height:10px'>wide</div></div>",
            "<div id=c style='width:200px;height:60px;overflow:auto;direction:rtl'>",
            "<div style='width:500px;height:10px'>wide</div></div>",
            "<div dir='rtl' style='width:400px'><div id=b style='width:200px;height:60px;overflow:auto'>",
            "<div style='width:500px;height:10px'>wide</div></div></div>",
            "<div id=wide style='width:3000px;height:10px'>page</div>"
        ].join('');
        var failures = [];
        var checks = 0;
        function ok(name, got, want, why) {
            checks++;
            if (got !== want) failures.push(name + ': ' + got + ' not ' + want + ' (' + why + ')');
        }
        try {
            // The page is right to left because its body says so, and its root
            // says the opposite: the body is the one that decides.
            document.body.dir = 'rtl';
            var a = document.getElementById('a'), b = document.getElementById('b');
            var c = document.getElementById('c'), d = document.getElementById('d');
            ok('at rest', a.scrollLeft, 0, 'an RTL box starts at its right edge');
            ok('reach', a.scrollWidth - a.clientWidth, 300, 'the same scrollable width an LTR box has');
            a.scrollLeft = 100;
            ok('positive', a.scrollLeft, 0, 'nothing is to the right of the origin');
            a.scrollLeft = -100;
            ok('leftward', a.scrollLeft, -100, 'the offsets live on the negative side');
            a.scrollLeft = -1000;
            ok('clamp', a.scrollLeft, -300, 'minus the scrollable width is the furthest');
            a.scrollLeft = 0;
            a.scrollTo({ left: -70 });
            ok('scrollTo', a.scrollLeft, -70, 'a negative member is where it can go');
            a.scrollLeft = 0;
            a.scrollBy(-30, 0);
            ok('scrollBy', a.scrollLeft, -30, 'scrollBy adds, on the same side');
            a.scrollTop = 60;
            ok('vertical', a.scrollTop, 60, 'the vertical axis did not move house');
            c.scrollLeft = -60;
            ok('declaration', c.scrollLeft, -60, 'direction:rtl on the box answers the same');
            b.scrollLeft = -100;
            ok('inherited', b.scrollLeft, -100, 'an inherited rtl is the box`s own direction');
            d.scrollLeft = 60;
            ok('ltr box', d.scrollLeft, 60, 'a left-to-right box in an RTL page still moves right');
            // The page itself: `window.scrollTo` follows the body's direction,
            // and `documentElement.scrollLeft` is the same offset the element
            // path reads and writes.
            window.scrollTo(150, 0);
            ok('page positive', window.scrollX, 0, 'the page scrolls leftward, not rightward');
            window.scrollTo(-150, 0);
            ok('page leftward', window.scrollX, -150, 'and its offsets are negative');
            var root = document.scrollingElement;
            window.scrollTo(-1000000, 0);
            ok('page clamp', window.scrollX, -(root.scrollWidth - root.clientWidth),
               'minus the root`s scrollable width');
            document.documentElement.scrollLeft = -200;
            ok('root accessor', window.scrollX, -200, 'the element path writes the page`s offset');
            ok('root reads back', document.documentElement.scrollLeft, -200, 'and reads it back');
        } catch (err) {
            failures.push('threw: ' + err);
        }
        if (checks !== 16) failures.push('only ' + checks + ' of 16 checks ran');
        window.__failures = failures.join('; ');
    )JS");
    auto failures = page.js.eval("window.__failures").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
