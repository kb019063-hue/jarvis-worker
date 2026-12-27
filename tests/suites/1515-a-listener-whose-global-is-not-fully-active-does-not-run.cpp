// Phase 1515, finding 1515: DOM's "inner invoke" looks at the event target's
// relevant global object before it runs a listener, and returns when that global
// is a Window whose associated Document is not fully active
// (dom.spec.whatwg.org/#concept-event-listener-inner-invoke). `dom/events` asks
// this twelve ways — the file `event-listener-not-fully-active-target.html` among
// them — and every one of them is a line of `tests/wpt/expected-failures.txt`
// until this source. The rule is per object on the event path and per listener at
// the moment it would run, which is what makes a frame removed *during* a
// dispatch stop the rest of it.
//
// What the engine's answer was before: Phase 1498 asked the question of the one
// object `dispatchEvent` was called on and skipped the whole dispatch, so a frame
// removed partway through was seen by nobody, and an object that is no node — a
// bare `EventTarget`, an `AbortSignal` — was not seen at all.
//
// The navigation half of the WPT files is not here: `n.src = url` commits on the
// frame's `load`, which the in-process suite cannot wait for (the same limit
// finding 1182 records for its `navigate` section). It is held by
// `event-listener-not-fully-active-navigated.html`, and by the probe this phase
// was measured with.

TEST(a_listener_whose_global_is_not_fully_active_does_not_run) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body><div id="d"></div>
        <script>
        window.__r = [];
        function record(label, value) { window.__r.push(label + '=' + value); }

        // --- a frame with a document, an element, a window and no node --------
        var f = document.createElement('iframe');
        document.body.append(f);
        var fd = f.contentDocument, fw = f.contentWindow;
        var fe = fd.createElement('div');
        fd.body.append(fe);
        var target = fw.eval('new EventTarget()');
        var n = {doc: 0, el: 0, win: 0, target: 0};
        fd.addEventListener('x', function () { n.doc++; });
        fe.addEventListener('x', function () { n.el++; });
        fw.addEventListener('x', function () { n.win++; });
        target.addEventListener('x', function () { n.target++; });
        function fireAll() {
            fd.dispatchEvent(new Event('x'));
            fe.dispatchEvent(new Event('x'));
            fw.dispatchEvent(new Event('x'));
            target.dispatchEvent(new Event('x'));
        }
        fireAll();
        record('before', [n.doc, n.el, n.win, n.target].join(','));

        // What a dispatch to a not-fully-active target still does: the event is
        // dispatched, its target is the object, and it ends as if unrun.
        var ev = new Event('x', {cancelable: true});
        target.addEventListener('x', function (e) { e.preventDefault(); });
        f.remove();
        var returned = target.dispatchEvent(ev);
        record('after', [n.doc, n.el, n.win, n.target].join(','));
        record('shape', [returned, ev.defaultPrevented, ev.target === target,
                         String(ev.currentTarget), ev.eventPhase].join('/'));

        // A listener added once the frame is gone is as skipped as one added
        // before, and an object listener is not even looked at.
        var later = 0;
        target.addEventListener('x', function () { later++; });
        fe.addEventListener('x', function () { later++; });
        target.dispatchEvent(new Event('x'));
        fe.dispatchEvent(new Event('x'));
        record('addedAfter', later);
        var lookedUp = false;
        target.addEventListener('x', { get handleEvent() { lookedUp = true; return function () {}; } });
        target.dispatchEvent(new Event('x'));
        record('handleGet', lookedUp);

        // --- removed by a listener, partway through the dispatch ---------------
        var f2 = document.createElement('iframe');
        document.body.append(f2);
        var f2d = f2.contentDocument, f2e = f2d.createElement('div');
        f2d.body.append(f2e);
        var order = [];
        f2e.addEventListener('x', function () { order.push('first'); f2.remove(); });
        f2e.addEventListener('x', function () { order.push('second'); });
        f2e.dispatchEvent(new Event('x'));
        record('sameTarget', order.join(','));

        var f3 = document.createElement('iframe');
        document.body.append(f3);
        var f3d = f3.contentDocument, f3e = f3d.createElement('div');
        f3d.body.append(f3e);
        var walk = [];
        f3d.addEventListener('x', function () { walk.push('capture'); f3.remove(); }, true);
        f3e.addEventListener('x', function () { walk.push('target'); });
        f3d.addEventListener('x', function () { walk.push('bubble'); });
        f3e.dispatchEvent(new Event('x', {bubbles: true}));
        record('capturePath', walk.join(','));

        // --- an AbortController made in the frame's realm ---------------------
        var f4 = document.createElement('iframe');
        document.body.append(f4);
        var f4w = f4.contentWindow;
        var controller = f4w.eval('new AbortController()');
        var aborted = 0;
        controller.signal.addEventListener('abort', function () { aborted++; });
        f4.remove();
        controller.abort();
        record('abort', [controller.signal.aborted, aborted].join('/'));

        // --- which document decides: the node's, not the realm's --------------
        // An element made in a frame's realm and adopted into this document keeps
        // its listeners when the frame goes: its node document is this one.
        var f5 = document.createElement('iframe');
        document.body.append(f5);
        var adoptedOut = f5.contentDocument.createElement('div');
        document.body.append(adoptedOut);
        var outRan = 0;
        adoptedOut.addEventListener('x', function () { outRan++; });
        f5.remove();
        adoptedOut.dispatchEvent(new Event('x'));
        record('adoptedOut', outRan);

        // The same element the other way round: an element of this document,
        // adopted into the frame's, loses its listeners with that document.
        var f6 = document.createElement('iframe');
        document.body.append(f6);
        var adoptedIn = document.createElement('div');
        f6.contentDocument.body.append(adoptedIn);
        var inRan = 0;
        adoptedIn.addEventListener('x', function () { inRan++; });
        f6.remove();
        adoptedIn.dispatchEvent(new Event('x'));
        record('adoptedIn', inRan);

        // --- what is not affected --------------------------------------------
        // An element of this document that is simply not in the tree, and a
        // document no window ever showed (finding 1182), both keep their
        // listeners: neither has a Document that stopped being fully active.
        var loose = document.createElement('div');
        var looseRan = 0;
        loose.addEventListener('x', function () { looseRan++; });
        loose.dispatchEvent(new Event('x'));
        record('detachedElement', looseRan);

        var parsed = new DOMParser().parseFromString('<root><leaf/></root>', 'text/xml');
        var leaf = parsed.documentElement.firstChild;
        var parsedRan = 0;
        leaf.addEventListener('x', function () { parsedRan++; });
        parsed.documentElement.addEventListener('x', function () { parsedRan++; });
        leaf.dispatchEvent(new Event('x', {bubbles: true}));
        record('windowless', parsedRan);
        </script>
    </body></html>)html");

    const std::string log = js.eval("window.__r.join('\\n')").to_string();
    auto find = [&](const std::string& label) {
        const std::string head = label + "=";
        size_t at = log.find(head);
        assert(at != std::string::npos);
        size_t end = log.find('\n', at);
        return log.substr(at + head.size(), (end == std::string::npos ? log.size() : end) - at - head.size());
    };

    // The frame's document, element, window and bare EventTarget each ran their
    // listener while the frame stood, and none of them runs once it is removed.
    assert(find("before") == "1,1,1,1");
    assert(find("after") == "1,1,1,1");
    // The dispatch itself is not refused: `dispatchEvent` answers true, the
    // listener that would have cancelled it never runs, and the event is left as
    // an unrun dispatch leaves it — DOM's `currentTarget` null and `NONE` phase.
    assert(find("shape") == "true/false/true/null/0");
    // Nor is the object inspected on the way: a listener added after the removal
    // does not run and a `handleEvent` getter is never read.
    assert(find("addedAfter") == "0");
    assert(find("handleGet") == "false");
    // Per listener, and per object on the path: this is not a decision the
    // dispatch takes once, at the target it was handed.
    assert(find("sameTarget") == "first");
    assert(find("capturePath") == "capture");
    // `abort()` still happens — its state changes and the event is dispatched —
    // with no listener of a document that is gone.
    assert(find("abort") == "true/0");
    // The node document decides, not the realm that made the object, so the two
    // directions of adoption answer differently.
    assert(find("adoptedOut") == "1");
    assert(find("adoptedIn") == "0");
    // And the rule stops there: an element out of the tree in a live document and
    // a document no window has ever showed both still run their listeners.
    assert(find("detachedElement") == "1");
    assert(find("windowless") == "2");
}
