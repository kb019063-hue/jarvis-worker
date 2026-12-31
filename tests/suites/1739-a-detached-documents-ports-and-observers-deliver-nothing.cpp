// Phase 1739, finding 1739: a document removed from the window's tree runs
// none of its tasks, and the two deliveries this engine still made for it --
// a `MessagePort` message and a `MutationObserver`'s callback -- stop with it.
//
// The oracle is the reference browser, Chromium 158.0.0, through the same page
// and script this suite holds (docs/findings/1739-*.md has the probe): after
// the frame is removed, the only thing of its that still ran was a microtask
// it had queued, because a microtask belongs to the agent and not to the
// document. This suite pins the three answers at the engine's own level: the
// detached frame's port delivers nothing, its observer delivers nothing, and
// the microtask it queued still runs -- so what was stopped is the document's
// tasks, not the agent's microtask queue. Two controls in the page itself
// deliver as they did, so the guard is the frame's detachment.
TEST(a_detached_documents_ports_and_observers_deliver_nothing) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    page.load("<!DOCTYPE html><body><iframe id=\"gone\"></iframe></body>");
    js.eval(R"js(
        var log = [];
        function note(k) { try { log.push(k); } catch (e) { log.push(k + '!threw'); } }

        var frame = document.getElementById('gone');
        var gone = frame.contentWindow;
        gone.__note = note;

        // The frame's own channel: one message queued before the frame goes,
        // one after, and the port is never closed by anybody.
        var channel = new gone.MessageChannel();
        channel.port1.onmessage = function (e) { note('gone-port:' + e.data); };
        channel.port2.postMessage('before');

        // The frame's own observer: one mutation before the frame goes, one
        // after. `observe` is given the frame's body, so the records are the
        // frame's document's.
        var observer = new gone.MutationObserver(function () { note('gone-observer'); });
        observer.observe(gone.document.body, { childList: true });
        gone.document.body.appendChild(gone.document.createElement('i'));

        // A microtask belongs to the agent, not to the document: the browser
        // runs this one after the frame is gone, and so does this engine.
        gone.queueMicrotask(function () { note('gone-microtask'); });

        // Controls: the page's own channel and observer, of the same kinds,
        // deliver as they always did.
        var topChannel = new MessageChannel();
        topChannel.port1.onmessage = function (e) { note('top-port:' + e.data); };
        topChannel.port2.postMessage('page');
        var topObserver = new MutationObserver(function () { note('top-observer'); });
        topObserver.observe(document.body, { childList: true });
        document.body.appendChild(document.createElement('u'));

        frame.remove();
        // After the removal, in the order a page can make them: another message
        // for the frame's port, another mutation of its tree.
        channel.port2.postMessage('after');
        gone.document.body.appendChild(gone.document.createElement('b'));

        window.__out = '';
        setTimeout(function () { window.__out = log.slice().sort().join(','); }, 50);
    )js");
    // One turn, at a time every timer here is due. Not `run_until_idle`: it
    // charges the loop for the time it skips, and a suite that leaves the clock
    // ahead of the wall breaks `event_loop_and_timers` (Phase 1688's page says
    // why at length).
    EventLoop& loop = EventLoop::default_loop();
    loop.tick(loop.now() + std::chrono::milliseconds(60));
    const std::string out = js.eval("window.__out").to_string();
    // The frame's port and observer answer the browser: nothing of either. The
    // page's own two deliver, and the frame's microtask still runs.
    assert(out == "gone-microtask,top-observer,top-port:page");
}
