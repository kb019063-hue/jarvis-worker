// Phase 1518, finding 1518: the page's scroll area was the root element's padding
// box, so a short page answered a `scrollHeight` of its own height, and an
// `html` narrower than the viewport answered its own width. Chromium 158 floors
// the root's `scrollWidth` and `scrollHeight` at the viewport on both axes: a
// 100px body in a 600px viewport is `scrollHeight` 600, and `html { width: 300px }`
// in an 800px one is `scrollWidth` 800.
//
// The checks are written against the root's own `clientHeight` and
// `clientWidth`, so they hold in any viewport the suite runs in. A page taller
// than the viewport keeps its own height, as it did.
//
// Every relation below was measured in Chromium 158.0.8127.0 on the page this
// suite builds.
TEST(the_page_s_scroll_area_is_never_smaller_than_the_viewport) {
    using namespace litebird;
    TestPage page;
    page.js.eval(R"JS(
        document.documentElement.setAttribute('style', '');
        document.body.setAttribute('style', 'margin:0;height:100px');
        document.body.innerHTML = "<div style='height:10px'></div>";
        var failures = [];
        var checks = 0;
        function ok(name, got, want, why) {
            checks++;
            if (got !== want) failures.push(name + ': ' + got + ' not ' + want + ' (' + why + ')');
        }
        try {
            var root = document.documentElement;
            ok('short height', root.scrollHeight, root.clientHeight, 'a short page is as tall as the viewport');

            window.scrollTo(0, 100000);
            ok('short clamp', window.scrollY, 0, 'a page no taller than its viewport has nothing to scroll');

            document.documentElement.setAttribute('style', 'width:300px');
            ok('narrow width', root.scrollWidth, root.clientWidth, 'an html narrower than the viewport still scrolls to its width');

            document.documentElement.setAttribute('style', 'height:100px');
            ok('short html height', root.scrollHeight, root.clientHeight, 'an html shorter than the viewport floors at it');

            document.documentElement.setAttribute('style', '');
            document.body.setAttribute('style', 'margin:0;height:' + (root.clientHeight + 100) + 'px');
            ok('tall height', root.scrollHeight, root.clientHeight + 100, 'a page taller than its viewport keeps its own height');

            document.documentElement.setAttribute('style', 'padding-top:50px;padding-bottom:200px');
            document.body.setAttribute('style', 'margin:0;height:600px');
            ok('padded height', root.scrollHeight, Math.max(root.clientHeight, 850), 'the bottom padding still joins an overflow of the page');
        } catch (err) {
            failures.push('threw: ' + err);
        }
        if (checks !== 6) failures.push('only ' + checks + ' of 6 checks ran');
        window.__failures = failures.join('; ');
    )JS");
    auto failures = page.js.eval("window.__failures").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
