// Phase 1688, finding 1688: a document removed from the window's tree stops
// its tasks, so an `AbortSignal.timeout()` made in a frame that is then
// removed never aborts.
//
// The oracle is the vendored copy of web-platform-tests,
// `dom/abort/abort-signal-timeout.html` ("Signal returned by
// AbortSignal.timeout() is not aborted after frame detach"), which this
// suite pins at the engine's own level: the frame's signal stays un-aborted,
// no `abort` event reaches it, and the two signals beside it -- one made in a
// frame that is still in the tree, one made in the page itself -- abort as
// they did, so the guard is the frame's detachment and not the timer.
TEST(a_detached_frames_timeout_does_not_abort) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    page.load("<!DOCTYPE html><body><iframe id=\"gone\"></iframe><iframe id=\"stays\"></iframe></body>");
    js.eval(R"js(
        var goneFrame = document.getElementById('gone');
        var staysFrame = document.getElementById('stays');
        var gone = goneFrame.contentWindow.AbortSignal.timeout(1);
        var stays = staysFrame.contentWindow.AbortSignal.timeout(1);
        var top = AbortSignal.timeout(1);
        var events = [];
        gone.addEventListener('abort', function () { events.push('gone'); });
        stays.addEventListener('abort', function () { events.push('stays'); });
        top.addEventListener('abort', function () { events.push('top'); });
        // The frame goes after its signal exists, which is the order the
        // browser's own test uses: the timer is made, then the frame is out
        // of the tree, and the 1 ms it was given is longer than the rest.
        goneFrame.remove();
        window.__timeoutOut = '';
        setTimeout(function () {
            window.__timeoutOut = [gone.aborted, stays.aborted, top.aborted,
                                   gone.reason === undefined, events.slice().sort().join(',')].join('|');
        }, 50);
    )js");
    // Nothing here is about how long the timers took: the loop runs until no
    // work is left, and the last callback asks the questions.
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));
    const std::string out = js.eval("window.__timeoutOut").to_string();
    // The detached frame's signal answers the browser: not aborted, no reason,
    // no event; the two that kept their documents abort and fire, in the order
    // their 1 ms timers were asked for.
    assert(out == "false|true|true|true|stays,top");
}
