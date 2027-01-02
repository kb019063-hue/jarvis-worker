// Phase 1803, finding 1803: Phase 1498 skipped the listeners of a detached
// frame's element, document and window; this is the piece it left unmeasured --
// a plain `EventTarget` of that realm, and the objects built on one, run no
// listener either, and Chromium 158.0.0 answers the same.
//
// Measured from the page after the frame is removed, against the browser (the
// table is in docs/findings/1803-*.md):
//
//   target.dispatchEvent(new Event('ping')) on the frame's own EventTarget
//       -> accepted, no listener runs, whichever realm made the listener;
//   controller.abort() on the frame's AbortSignal
//       -> accepted, no listener runs;
//   the page's own EventTarget, and a frame that stays in the tree
//       -> their listeners run, so the guard is the detachment.
TEST(a_plain_eventtarget_of_a_detached_realm_runs_no_listener) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    page.load("<!DOCTYPE html><body><iframe id=\"gone\"></iframe><iframe id=\"stays\"></iframe></body>");
    js.eval(R"js(
        var report = [];
        function note(k) { try { report.push(k); } catch (e) { } }

        var frame = document.getElementById('gone');
        var staysFrame = document.getElementById('stays');
        var gone = frame.contentWindow;
        var stays = staysFrame.contentWindow;

        // The frame's own target, with a listener made in the frame's realm.
        var target = new gone.EventTarget();
        target.addEventListener('ping', function () { note('gone-listener'); });
        // And one made in the page's realm, on the frame's target: the browser
        // runs neither, so the guard is the target's realm and not the
        // listener's.
        target.addEventListener('ping2', function () { note('gone-page-listener'); });

        // The frame's AbortSignal and its listener.
        var controller = new gone.AbortController();
        controller.signal.addEventListener('abort', function () { note('gone-abort-listener'); });

        // The controls: a target of a frame that stays, and the page's own.
        var staysTarget = new stays.EventTarget();
        staysTarget.addEventListener('ping', function () { note('stays-listener'); });
        var pageTarget = new EventTarget();
        pageTarget.addEventListener('ping', function () { note('page-listener'); });

        frame.remove();

        // An event made in the page, dispatched at the frame's target: accepted,
        // and nothing runs.
        var accepted = true;
        try { accepted = target.dispatchEvent(new Event('ping')); } catch (e) { note('dispatch-threw:' + e.name); accepted = false; }
        note('gone-dispatch:' + (accepted ? 'ok' : 'threw'));
        try { target.dispatchEvent(new Event('ping2')); note('gone-dispatch2:ok'); } catch (e) { note('dispatch2-threw:' + e.name); }
        try { controller.abort(); note('abort:ok'); } catch (e) { note('abort-threw:' + e.name); }

        staysTarget.dispatchEvent(new Event('ping'));
        try { pageTarget.dispatchEvent(new Event('ping')); note('page-dispatch:ok'); }
        catch (e) { note('page-dispatch-threw:' + e.name); }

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
    // The frame's target takes the dispatch and runs nothing -- not the
    // listener the frame made, not the one the page made -- and its signal's
    // abort runs nothing; the page's target and the staying frame's run theirs.
    assert(out == "abort:ok"
                  "|gone-dispatch2:ok"
                  "|gone-dispatch:ok"
                  "|page-dispatch:ok"
                  "|page-listener"
                  "|stays-listener");
}
