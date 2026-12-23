// Phase 1355, finding 1355: `scrollTop` and `scrollLeft` answered 0 and stored
// nothing, so a page could not scroll a box at all — and the two checks that
// closed Phase 1295's suite recorded that as the state of the engine.
//
// CSSOM View §7 makes the offset a number of CSS pixels the box keeps, clamped
// to what it can scroll — `scrollWidth`/`scrollHeight` minus
// `clientWidth`/`clientHeight` — and §6.1 has every `getBoundingClientRect`
// answer in viewport coordinates, which is where the offset is *applied*: the
// layout does not move, the descendants answer shifted.
//
// Every number below was measured in Chromium 158.0.8127.0 on 22 December 2026,
// on a page of sized `div`s only, so the answers turn on geometry rather than a
// font's metrics, and the engine's answers agree line for line:
//
//   A box that is not a scroll container keeps 0: `overflow: visible` is not
//   one, and neither is a box whose content fits. `overflow: hidden` scrolls
//   programmatically.
//
//   The clamp is the scrolling area minus the client box: 300px of content in a
//   100px box stops at 200, and an assignment below 0 or one that is not a
//   number is 0.
//
//   `scrollTo({top: 40})` does not move `scrollLeft` — a member the caller left
//   out is not a member — and `scrollTo(5)` moves nothing at all, because one
//   number is converted to `ScrollOptions` with no members in it.
//
//   `scrollBy` adds to where the box is, and one `scroll` event fires at the
//   element for each change, as a task: not for an assignment that changes
//   nothing.
//
// `behavior: "smooth"` arrives at once here, where Chromium spreads it over
// frames (`Still open` in the phase), so no check asks for it.
TEST(a_scroll_offset_moves_what_the_box_holds) {
    using namespace litebird;
    TestPage page;
    page.js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0');
        var sheet = document.createElement('style');
        sheet.textContent = '.box{width:100px;height:100px;overflow:hidden}';
        document.documentElement.appendChild(sheet);
        document.body.innerHTML = [
            "<div id=c1 class=box><div id=k1 style='width:100px;height:300px'></div></div>",
            "<div id=c2 class=box style='overflow:visible'><div style='width:100px;height:300px'></div></div>",
            "<div id=c3 class=box><div style='width:100px;height:20px'></div></div>",
            "<div id=c4 class=box><div id=k4 style='width:300px;height:300px'></div></div>",
            "<div id=c5 class=box><div id=inner class=box><div id=k5 style='width:100px;height:400px'></div></div></div>"
        ].join('');
        var failures = [];
        var checks = 0;
        function ok(name, got, want, why) {
            checks++;
            if (got !== want) failures.push(name + ': ' + got + ' not ' + want + ' (' + why + ')');
        }
        function rectTop(id) { var r = document.getElementById(id).getBoundingClientRect(); return r.y; }
        function rectLeft(id) { var r = document.getElementById(id).getBoundingClientRect(); return r.x; }
        try {
            var c1 = document.getElementById('c1');
            ok('before', c1.scrollTop, 0, 'an unscrolled box answers 0');
            ok('k1 before', rectTop('k1'), 0, 'and its child is where the flow put it');
            c1.scrollTop = 50;
            ok('set', c1.scrollTop, 50, 'the offset is kept');
            ok('k1 moved', rectTop('k1'), -50, 'the child answers viewport coordinates');
            c1.scrollTop = 5000;
            ok('clamp', c1.scrollTop, 200, '300 of content in a 100 box stops at 200');
            c1.scrollTop = -30;
            ok('negative', c1.scrollTop, 0, 'a negative offset is 0');
            c1.scrollTop = NaN;
            ok('nan', c1.scrollTop, 0, 'and so is one that is not a number');
            c1.scrollLeft = 1000;
            ok('no-sideways', c1.scrollLeft, 0, 'a 100px child leaves nothing to scroll sideways');
            document.getElementById('c2').scrollTop = 50;
            ok('visible', document.getElementById('c2').scrollTop, 0,
               'overflow: visible is not a scroll container');
            document.getElementById('c3').scrollTop = 50;
            ok('fits', document.getElementById('c3').scrollTop, 0, 'content that fits does not scroll');
            var c4 = document.getElementById('c4');
            c4.scrollLeft = 120;
            ok('left', c4.scrollLeft, 120, 'a 300px child in a 100 box scrolls to 200');
            ok('k4 moved', rectLeft('k4'), -120, 'and the child answers it');
            c4.scrollTo({top: 40});
            ok('dict left', c4.scrollLeft, 120, 'a member left out does not move the box');
            ok('dict top', c4.scrollTop, 40, 'the member that is there does');
            c4.scrollTo(5);
            ok('one number', c4.scrollTop, 40, 'one number is an empty ScrollOptions');
            c4.scrollBy(10, 10);
            ok('by left', c4.scrollLeft, 130, 'scrollBy adds');
            ok('by top', c4.scrollTop, 50, 'both axes');
            c4.scrollTo(5, 15);
            ok('two numbers', c4.scrollLeft + 'x' + c4.scrollTop, '5x15', 'a pair is absolute');
            c4.scroll(0, 0);
            ok('scroll', c4.scrollLeft + 'x' + c4.scrollTop, '0x0', 'scroll is scrollTo');
            var c5 = document.getElementById('c5'), inner = document.getElementById('inner');
            c5.scrollTop = 30;
            ok('outer fits', c5.scrollTop, 0, 'the inner box is 100px in a 100px box');
            inner.scrollTop = 60;
            ok('inner', inner.scrollTop, 60, 'the inner box scrolls');
            ok('k5 moved', rectTop('k5'), 340, 'a descendant answers its container\'s offset');
        } catch (err) {
            failures.push('threw: ' + err);
        }
        if (checks !== 22) failures.push('only ' + checks + ' of 22 checks ran');
        window.__failures = failures.join('; ');
    )JS");
    // The events of the assignments above are queued as tasks; let them run
    // before a listener of this test's own is added, so what it counts is only
    // what it caused (Chromium fires at the next rendering step the same way).
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    page.js.eval(R"JS(
        window.__events = 0; window.__seen = null;
        window.__target = document.getElementById('c1');
        window.__target.addEventListener('scroll', function (e) {
            window.__events++; window.__seen = e.target.id;
        });
        window.__target.scrollTop = 85;
        window.__target.scrollTop = 85;
        window.__target.scrollTop = 95;
    )JS");
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    const std::string events =
        page.js.eval("window.__events + ':' + window.__seen").to_string();
    if (events != "2:c1") std::fprintf(stderr, "FAILURES: scroll events: %s not 2:c1\n", events.c_str());
    auto failures = page.js.eval("window.__failures").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty() && events == "2:c1");
}
