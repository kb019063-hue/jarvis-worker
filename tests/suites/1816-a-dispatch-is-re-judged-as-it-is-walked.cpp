// Phase 1816, finding 1816: Phase 1803 asked whether a dispatch's target
// belonged to a detached realm once, before the first listener. A listener can
// make that answer change while the dispatch runs, and Chromium 158.0.0 asks
// again at every listener: the one that removes the frame takes the listeners
// after it with it, on the same target and on the rest of the path.
//
// Measured against the browser's own tests in the vendored suite
// (tests/wpt/dom/events/event-listener-not-fully-active-*.html); the table is in
// docs/findings/1816-*.md.
TEST(a_dispatch_is_re_judged_as_it_is_walked) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    page.load("<!DOCTYPE html><body><iframe id=\"one\"></iframe><iframe id=\"two\"></iframe>"
              "<iframe id=\"three\"></iframe></body>");
    js.eval(R"js(
        var report = [];
        function note(k) { try { report.push(k); } catch (e) { } }

        // One: a plain target of the frame's realm. The first listener removes
        // the frame, so the second must not run.
        var one = document.getElementById('one');
        var w1 = one.contentWindow;
        var target = new w1.EventTarget();
        target.addEventListener('x', function () { note('one-first'); one.remove(); });
        target.addEventListener('x', function () { note('one-second'); });
        target.dispatchEvent(new Event('x'));

        // Two: an element of the frame's document, removed by a capture
        // listener on that document. Neither the target nor the bubble listener
        // runs afterwards.
        var two = document.getElementById('two');
        var doc2 = two.contentDocument;
        var el2 = doc2.createElement('div');
        doc2.body.append(el2);
        doc2.addEventListener('x', function () { note('two-capture'); two.remove(); }, true);
        el2.addEventListener('x', function () { note('two-target'); });
        doc2.addEventListener('x', function () { note('two-bubble'); });
        el2.dispatchEvent(new Event('x', { bubbles: true }));

        // Three, the control: the same three listeners on a frame that stays,
        // all of which run.
        var three = document.getElementById('three');
        var doc3 = three.contentDocument;
        var el3 = doc3.createElement('div');
        doc3.body.append(el3);
        doc3.addEventListener('x', function () { note('three-capture'); }, true);
        el3.addEventListener('x', function () { note('three-target'); });
        doc3.addEventListener('x', function () { note('three-bubble'); });
        el3.dispatchEvent(new Event('x', { bubbles: true }));

        window.__report = '';
        setTimeout(function () { window.__report = report.slice().sort().join('|'); }, 50);
    )js");
    // One turn at a time; nothing here moves the clock. Not `run_until_idle`,
    // which charges the loop for the time it skips (Phase 1688's page says what
    // that costs the suites after it).
    EventLoop& loop = EventLoop::default_loop();
    std::string out;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline) {
        loop.tick(loop.now() + std::chrono::milliseconds(10));
        out = js.eval("window.__report").to_string();
        if (!out.empty()) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    // The listener that removed the frame ran; the one after it on the same
    // target did not; the capture listener that removed the second frame ran and
    // took the target and bubble listeners with it; and the frame that stayed
    // ran all three.
    assert(out == "one-first"
                  "|three-bubble"
                  "|three-capture"
                  "|three-target"
                  "|two-capture");
}
