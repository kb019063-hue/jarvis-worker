// Phase 1495, finding 1495: the page's scroll height dropped the root element's
// bottom padding once the page overflowed. The root is the viewport and scrolls
// on its block axis, so its block-end padding joins the overflow as a scroll
// container's does, while it clips nothing: `html { padding-top: 50px;
// padding-bottom: 200px }` over a 600px body answered `scrollHeight` 650 and a
// scroll clamp of 50, where Chromium 158 answers 850 and 250.
//
// The inline-end padding stays out, as Chromium answers it: a root with
// `padding-right: 100px` over a 1000px body is `scrollWidth` 1020 in both. A
// plain `overflow: auto` box keeps both edges, as it always did.
//
// Every number below was measured in Chromium 158.0.8127.0 on the page this
// suite builds.
TEST(the_page_keeps_the_root_s_bottom_padding_in_its_scroll_height) {
    using namespace litebird;
    TestPage page;
    page.js.eval(R"JS(
        document.documentElement.setAttribute('style', 'padding-top:50px;padding-bottom:200px');
        document.body.setAttribute('style', 'margin:0;height:600px');
        document.body.innerHTML = "<div id=d style='height:10px'></div>";
        var failures = [];
        var checks = 0;
        function ok(name, got, want, why) {
            checks++;
            if (got !== want) failures.push(name + ': ' + got + ' not ' + want + ' (' + why + ')');
        }
        try {
            var root = document.documentElement;
            ok('root height', root.scrollHeight, 850, 'the padding on both edges joins a 650px overflow');
            window.scrollTo(0, 1000000);
            ok('clamp', window.scrollY, 850 - root.clientHeight, 'the page scrolls to its scroll area less the viewport');
            ok('root accessor', root.scrollTop, 850 - root.clientHeight, 'the root answers the same clamp');

            // Inline-end padding stays out of the root's width.
            document.documentElement.setAttribute('style', 'padding-right:100px;padding-left:20px');
            document.body.setAttribute('style', 'margin:0;width:1000px;height:100px');
            ok('root width', root.scrollWidth, Math.max(root.clientWidth, 1020), 'left padding is inside the overflow, right padding is not; the viewport floors it (Phase 1518)');

            // A plain scroller keeps both edges, as Phase 1295 measured.
            document.documentElement.setAttribute('style', '');
            document.body.setAttribute('style', 'margin:0');
            document.body.innerHTML = "<div id=s style='width:100px;height:100px;overflow:auto;padding:0 50px 50px 0'><div style='width:300px;height:300px'></div></div>";
            var s = document.getElementById('s');
            ok('box width', s.scrollWidth, 350, 'a scroll container adds its right padding');
            ok('box height', s.scrollHeight, 350, 'and its bottom padding');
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
