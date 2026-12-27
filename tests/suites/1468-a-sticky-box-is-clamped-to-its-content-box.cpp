// Phase 1468, finding 1468: a sticky box is clamped to its containing block's
// content box. The clamp read the parent's padding box, so a `padding-top` on
// the parent was travel for the box, and a `padding-bottom` was too at the far
// edge: a box with `bottom: 0` in a 400px parent with `padding-top: 120px`
// moved 60px up at scroll 0, where Chromium keeps it at 120px.
//
// CSS Position 3 §3.4 clamps a sticky box to its containing block, which is the
// content box of its parent. A `border` was always right, and stays right.
//
// Every number below was measured in Chromium 158.0.8127.0 on the page this
// suite builds: three 100px scrollers over 400px content, each holding one 40px
// sticky box in flow at the top of the content.
TEST(a_sticky_box_is_clamped_to_its_content_box) {
    using namespace litebird;
    TestPage page;
    page.js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0');
        document.body.innerHTML = [
            "<div id=a style='height:100px;overflow:auto;position:relative'>",
            "<div style='position:relative;height:400px;padding-top:120px;box-sizing:border-box'>",
            "<div id=sa style='position:sticky;bottom:0;height:40px'></div></div></div>",
            "<div id=b style='height:100px;overflow:auto;position:relative'>",
            "<div style='position:relative;height:400px;padding-bottom:100px;box-sizing:border-box'>",
            "<div id=sb style='position:sticky;top:0;height:40px'></div></div></div>",
            "<div id=c style='height:100px;overflow:auto;position:relative'>",
            "<div style='position:relative;height:400px;border-top:120px solid transparent;box-sizing:border-box'>",
            "<div id=sc style='position:sticky;bottom:0;height:40px'></div></div></div>"
        ].join('');
        var failures = [];
        var checks = 0;
        function ok(name, got, want, why) {
            checks++;
            if (got !== want) failures.push(name + ': ' + got + ' not ' + want + ' (' + why + ')');
        }
        function offsetIn(scrollerId, boxId) {
            var s = document.getElementById(scrollerId);
            return document.getElementById(boxId).getBoundingClientRect().y - s.getBoundingClientRect().y;
        }
        try {
            var a = document.getElementById('a');
            a.scrollTop = 0;
            ok('padding-top at rest', offsetIn('a', 'sa'), 120, 'the content box starts at 120, so the box does not move up');
            a.scrollTop = 20;
            ok('padding-top at 20', offsetIn('a', 'sa'), 100, 'it stays in its content box until the bottom edge pulls it');
            a.scrollTop = 60;
            ok('padding-top at 60', offsetIn('a', 'sa'), 60, 'the bottom edge holds it at 60');
            var b = document.getElementById('b');
            b.scrollTop = 280;
            ok('padding-bottom at 280', offsetIn('b', 'sb'), -20, 'its content box ends at 300, so the header is released there');
            b.scrollTop = 330;
            ok('padding-bottom at the end', offsetIn('b', 'sb'), -40, 'the scroller ends at 300');
            var c = document.getElementById('c');
            c.scrollTop = 0;
            ok('border at rest', offsetIn('c', 'sc'), 120, 'a border is not padding, and was already right');
            c.scrollTop = 20;
            ok('border at 20', offsetIn('c', 'sc'), 100, 'a border clamps as it did');
            c.scrollTop = 60;
            ok('border at 60', offsetIn('c', 'sc'), 60, 'a border clamps as it did');
        } catch (err) {
            failures.push('threw: ' + err);
        }
        if (checks !== 8) failures.push('only ' + checks + ' of 8 checks ran');
        window.__failures = failures.join('; ');
    )JS");
    auto failures = page.js.eval("window.__failures").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
