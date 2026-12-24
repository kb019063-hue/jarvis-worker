// Phase 1408, finding 1408: the viewport was not a scrollport. `window.scroll`,
// `scrollTo` and `scrollBy` were no-argument stubs, so a page could not scroll
// itself, and a `position: sticky` box with no clipping ancestor sat where the
// flow put it and scrolled away — which is the one shape every real page uses
// for a header.
//
// CSSOM View §7 gives the viewport the same offsets and clamp an element has —
// the root's scroll area minus the viewport — and CSS Position 3 §3.4 makes the
// viewport the scrollport of a box that has none nearer, its sticky view
// rectangle being the viewport in page coordinates, with the box's own
// containing block still ending its travel.
//
// Every number below was measured in Chromium 158.0.8127.0 on 23 December 2026
// on the page this suite builds: a 300px section holding a `top: 10px` header,
// 1200px under it, a 3000px-wide row, a `left: 20px` box and 1200px more.
TEST(a_sticky_box_sticks_to_the_pages_own_scrollport) {
    using namespace litebird;
    TestPage page;
    page.js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0;width:3000px');
        document.body.innerHTML = [
            "<div id=sec style='height:300px;position:relative'>",
            "<div id=sh style='position:sticky;top:10px;height:20px;width:100px'></div>",
            "<div style='height:280px;width:10px'></div></div>",
            "<div style='height:1200px;width:10px'></div>",
            "<div style='width:3000px;height:10px'></div>",
            "<div id=lh style='position:sticky;left:20px;height:10px;width:50px'></div>",
            "<div style='height:1200px;width:10px'></div>"
        ].join('');
        var failures = [];
        var checks = 0;
        function ok(name, got, want, why) {
            checks++;
            if (got !== want) failures.push(name + ': ' + got + ' not ' + want + ' (' + why + ')');
        }
        function rectY(id) { return document.getElementById(id).getBoundingClientRect().y; }
        function rectX(id) { return document.getElementById(id).getBoundingClientRect().x; }
        try {
            window.scrollTo(0, 0);
            ok('at rest', rectY('sh'), 10, 'the inset moves the header before anything scrolls');
            window.scrollTo(0, 100);
            ok('scrolled', rectY('sh'), 10, 'the viewport is its scrollport');
            window.scrollTo(0, 400);
            ok('released', rectY('sh'), -120, 'its containing block still ends the travel');
            ok('scrolled y', window.scrollY, 400, 'the page moved with it');
            window.scrollTo({top: 250});
            ok('dictionary', window.scrollY, 250, 'one member moves one axis');
            window.scrollBy(0, 50);
            ok('by', window.scrollY, 300, 'scrollBy adds');
            window.scrollTo(5);
            ok('one number', window.scrollY, 300, 'one number is an empty ScrollOptions');
            // The viewport a suite runs in is its own, so the clamp is asked of
            // the document rather than written down: it is the root's scroll
            // area minus what it shows (Chromium 158 answers 2120 in a 600px
            // viewport, which is 2720 - 600).
            var root = document.scrollingElement;
            window.scrollTo(0, 1000000);
            ok('clamp', window.scrollY, root.scrollHeight - root.clientHeight,
               'the root`s area minus the viewport');
            document.documentElement.scrollTop = 200;
            ok('roots own accessor', window.scrollY, 200, 'the element path still works');
            window.scrollTo(500, 200);
            ok('sideways', rectX('lh'), 20, 'left:20px holds it against the page`s x scroll');
            ok('scrolled x', window.scrollX, 500, 'and the page moved sideways');
        } catch (err) {
            failures.push('threw: ' + err);
        }
        if (checks !== 11) failures.push('only ' + checks + ' of 11 checks ran');
        window.__failures = failures.join('; ');
    )JS");
    auto failures = page.js.eval("window.__failures").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
