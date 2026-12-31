// Phase 1525, finding 1525: an event handler written on a `<body>` or a
// `<frameset>` element is the Window's handler, and the element it was written on
// is the attribute it comes from — not `document.body`.
//
// HTML puts the `on…` content attributes of a body or frameset element on that
// element and the handler itself on the Window. The engine knew the second half and
// not the first: `handler_target` forwarded a body element's `onblur` to the window,
// but the window's handler was then read from `document.body`'s attribute. For
// `document.createElement("body")` — which is what `Body-FrameSet-Event-Handlers.html`
// measures, and what a page assembles before adopting it — those are different
// elements, so writing the attribute installed nothing and both `body.onblur` and
// `window.onblur` stayed null. That is 24 rows of `dom/events`, six attributes
// (`blur`, `error`, `focus`, `load`, `resize`, `scroll`) across `HTMLBodyElement` and
// `HTMLFrameSetElement`, listed as `body-handler-own-attribute`.
//
// What ships is the element remembered: the window's `ListenerStore` records which
// body-like element last had one of these attributes written (`attribute_owner`, a
// weak reference per handler type), and `get_event_handler` reads the text from that
// element while it stands. The compile stays lazy, so a handler whose program does not
// parse reports at the read that asked for it rather than at the write; a removal takes
// the record back, which returns the document's own body as the source; and an
// attribute written before any realm existed needs no record at all, which is why the
// parsing case is untouched.
//
// The other half of the same condition is that a body element of *another* document is
// nobody's body: it is not forwarded to this realm's window, and keeps its own
// attribute as its own source. Before this phase its write cleared the window's
// handler instead, and its read answered null.
//
// `document.body` is left as it was found: an element out of the tree in a live
// document keeps its listeners, and `document.implementation.createHTMLDocument`'s
// document has no window for a handler to belong to.

TEST(an_event_handler_written_on_a_body_element_is_the_windows_handler) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body><div id="d"></div>
        <script>
        window.__r = [];
        function record(label, value) { window.__r.push(label + '=' + value); }
        // `ask` takes a thunk when the read itself may throw and a plain value
        // otherwise, so one helper holds every line below.
        function ask(label, x) {
            try { record(label, String(typeof x === 'function' ? x() : x)); }
            catch (e) { record(label, 'throw ' + e.name); }
        }
        var six = ['blur', 'error', 'focus', 'load', 'resize', 'scroll'];

        // --- a body element that is not the document's ------------------------
        var b = document.createElement('body');
        ask('detachedInitial', function () { return [typeof b.onblur, typeof window.onblur, String(b.onblur)].join('|'); });
        b.setAttribute('onblur', 'return 1');
        ask('detachedWritten', function () {
            return [typeof b.onblur, typeof window.onblur, b.onblur === window.onblur,
                    b.getAttribute('onblur')].join('|');
        });
        b.removeAttribute('onblur');
        ask('detachedRemoved', function () { return [String(b.onblur), String(window.onblur)].join('|'); });

        // One handler, two spellings, in either direction.
        var fn = function () { return 'fn'; };
        b.onfocus = fn;
        ask('idlFromElement', [window.onfocus === fn, typeof b.onfocus].join('|'));
        window.onfocus = null;
        ask('idlCleared', [String(b.onfocus), String(window.onfocus)].join('|'));
        var g = function () { return 'g'; };
        window.onerror = g;
        ask('idlFromWindow', [b.onerror === g, typeof b.onerror].join('|'));
        window.onerror = null;

        // --- all six attributes, on both interfaces ---------------------------
        var each = [];
        for (var i = 0; i < six.length; ++i) {
            var name = 'on' + six[i];
            var onBody = document.createElement('body');
            onBody.setAttribute(name, 'return 1');
            var onFrameSet = document.createElement('frameset');
            onFrameSet.setAttribute(name, 'return 2');
            each.push(six[i] + ':' + [typeof onBody[name], onBody[name] === window[name],
                                      typeof onFrameSet[name], onFrameSet[name] === window[name]].join(','));
            window[name] = null;
        }
        ask('six', each.join(' '));

        // --- what the rule is not ---------------------------------------------
        // A `div`'s attribute is its own handler and never the window's.
        var div = document.getElementById('d');
        div.setAttribute('onblur', 'return 3');
        ask('div', [typeof div.onblur, String(window.onblur)].join('|'));
        // The document's own body still works, and is still a source.
        document.body.setAttribute('onscroll', 'return 4');
        ask('realBody', [typeof window.onscroll, typeof document.body.onscroll,
                         window.onscroll === document.body.onscroll].join('|'));
        document.body.removeAttribute('onscroll'); window.onscroll = null;
        // An attribute on a body element of another document stays there.
        var foreign = document.implementation.createHTMLDocument('x');
        var fb = foreign.createElement('body');
        foreign.body.appendChild(fb);
        fb.setAttribute('onresize', 'window.__foreign = 1');
        ask('foreign', [typeof fb.onresize, String(window.onresize)].join('|'));
        window.__foreign = 0;
        fb.dispatchEvent(new Event('resize'));
        ask('foreignDispatch', [window.__foreign, String(window.onresize)].join('|'));
        window.onresize = null;

        // --- which element the window reads -----------------------------------
        // The element written last is the source, over the document's own body as
        // well, and back to the body when that element's attribute is taken away.
        var p = document.createElement('body'), q = document.createElement('body');
        p.setAttribute('onload', 'return "p"');
        ask('firstElement', window.onload());
        q.setAttribute('onload', 'return "q"');
        ask('secondElement', window.onload());
        document.body.setAttribute('onload', 'return "body"');
        ask('bodyWrittenToo', window.onload());        // the body is a body element too
        q.removeAttribute('onload');
        ask('afterDetachedRemove', window.onload());   // another element's removal is not its business
        document.body.removeAttribute('onload');
        ask('afterBodyRemove', String(window.onload));
        // One handler, three doors: assigning to it is seen from the element that
        // supplied the attribute, and writing that attribute installs it again.
        window.onload = function () { return "assigned"; };
        ask('assigned', [p.onload(), q.onload(), window.onload()].join(','));
        q.setAttribute('onload', 'return "q2"');
        ask('rewritten', window.onload());
        window.onload = null;

        // --- the handler runs where it is the window's ------------------------
        window.__fired = 0;
        // Written and never read: the attribute installs the handler by itself, so
        // the window's dispatch runs it. This is the case the old code could not
        // reach at all, since nothing was remembered about the element.
        var unread = document.createElement('body');
        unread.setAttribute('onfocus', 'window.__fired++;');
        window.dispatchEvent(new Event('focus'));
        ask('firesUnread', window.__fired);
        var live = document.createElement('body');
        live.setAttribute('onblur', 'window.__fired++;');
        void live.onblur;                        // read first, as any page does sooner or later
        window.dispatchEvent(new Event('blur'));
        ask('fires', window.__fired);
        live.removeAttribute('onblur');
        window.dispatchEvent(new Event('blur'));
        ask('afterRemove', [window.__fired, String(window.onblur)].join('|'));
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

    // The detached element's attribute was invisible to both objects before this
    // phase: it installed nothing, because `document.body` was asked instead.
    assert(find("detachedInitial") == "object|object|null");
    assert(find("detachedWritten") == "function|function|true|return 1");
    assert(find("detachedRemoved") == "null|null");
    // One handler, read and written from either side.
    assert(find("idlFromElement") == "true|function");
    assert(find("idlCleared") == "null|null");
    assert(find("idlFromWindow") == "true|function");
    // All six, on both interfaces: a function on the element, and the window reads
    // the same one.
    assert(find("six") == "blur:function,true,function,true error:function,true,function,true "
                          "focus:function,true,function,true load:function,true,function,true "
                          "resize:function,true,function,true scroll:function,true,function,true");
    // The rule is about body and frameset elements, and about this document's window.
    assert(find("div") == "function|null");
    assert(find("realBody") == "function|function|true");
    // A body element of another document keeps its attribute for itself: its read
    // answers a function, its own dispatch runs it, and this window hears nothing.
    assert(find("foreign") == "function|null");
    assert(find("foreignDispatch") == "1|null");
    // The element written last is the source, and the document's own body answers
    // again once that element's attribute is gone.
    assert(find("firstElement") == "p");
    assert(find("secondElement") == "q");
    assert(find("bodyWrittenToo") == "body");
    assert(find("afterDetachedRemove") == "body");
    assert(find("afterBodyRemove") == "null");
    // One handler behind three doors, and the attribute installs it again.
    assert(find("assigned") == "assigned,assigned,assigned");
    assert(find("rewritten") == "q2");
    // And a handler that is the window's runs when the window is dispatched at,
    // until the attribute that made it goes away.
    assert(find("firesUnread") == "1");
    assert(find("fires") == "2");
    // The handler of a body element is installed on the window by the write, not by a
    // read: `fires` counted the unread dispatch and this one. Taking the attribute away
    // leaves the installed handler doing nothing, which is what a browser leaves too.
    assert(find("afterRemove") == "2|null");
}
