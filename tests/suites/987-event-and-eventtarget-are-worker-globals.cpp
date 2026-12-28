// Phase 987, finding 987: Event and EventTarget are worker globals.
//
// A window realm finds every DOM interface by its name through the Window
// exotic's fallback (dom::attach_window), so `Event` and `EventTarget` were
// always globals there. A realm with no window — a worker's, or a script run
// on its own (`JsInterpreter(nullptr)`) — had no such fallback, and the
// `!m_document` branch of init_builtins installed URL, Blob, File,
// OffscreenCanvas, Path2D and ImageData but not the two event interfaces. A
// worker that constructed an Event, or asked `ws instanceof EventTarget`, had
// no global to name. This suite pins the two constructors in a no-document
// realm and in real classic and module workers, and that the window realm is
// unaffected.

TEST(event_and_eventtarget_are_globals_of_a_realm_with_no_window_and_of_a_worker) {
    using namespace litebird;

    // 1. A realm with no window (a worker's, or a script run on its own).
    //    The two names are globals that name real, constructible interfaces:
    //    `new Event('ping')` builds an Event that answers its type, `new
    //    EventTarget()` builds a target whose dispatchEvent calls a listener,
    //    and `new Event()` refuses what the IDL refuses.
    {
        JsInterpreter js(nullptr);
        const std::string result = js.eval(R"JS(
            (function () {
                var checks = 0, failures = [];
                function check(name, ok) {
                    checks++;
                    if (ok !== true) failures.push(name);
                }
                function throwsTypeError(fn) {
                    try { fn(); return false; } catch (e) { return e && e.name === 'TypeError'; }
                }

                check('Event is a function named Event of length 1',
                      typeof Event === 'function' && Event.name === 'Event' && Event.length === 1);
                check('EventTarget is a function named EventTarget of length 0',
                      typeof EventTarget === 'function' &&
                      EventTarget.name === 'EventTarget' && EventTarget.length === 0);

                check('Event.prototype is an object',
                      typeof Event.prototype === 'object' && Event.prototype !== null);
                check('EventTarget.prototype is an object',
                      typeof EventTarget.prototype === 'object' && EventTarget.prototype !== null);
                check('Event.prototype.constructor is Event',
                      Event.prototype.constructor === Event);
                check('EventTarget.prototype.constructor is EventTarget',
                      EventTarget.prototype.constructor === EventTarget);

                // The phase constants are on Event (Web IDL), and the members
                // the IDL gives EventTarget are on its prototype.
                check('Event has the four phase constants',
                      Event.NONE === 0 && Event.CAPTURING_PHASE === 1 &&
                      Event.AT_TARGET === 2 && Event.BUBBLING_PHASE === 3);
                check('EventTarget.prototype has addEventListener, removeEventListener, dispatchEvent',
                      typeof EventTarget.prototype.addEventListener === 'function' &&
                      typeof EventTarget.prototype.removeEventListener === 'function' &&
                      typeof EventTarget.prototype.dispatchEvent === 'function');

                var ev = new Event('ping');
                check('new Event(type) is an Event', ev instanceof Event);
                check('new Event(type) answers its type', ev.type === 'ping');
                check('new Event(type) is not trusted, does not bubble, is cancelable',
                      ev.isTrusted === false && ev.bubbles === false && ev.cancelable === false);
                check('new Event(type) has the IDL members',
                      typeof ev.preventDefault === 'function' &&
                      typeof ev.stopPropagation === 'function' &&
                      typeof ev.stopImmediatePropagation === 'function' &&
                      typeof ev.composedPath === 'function');

                var target = new EventTarget();
                check('new EventTarget() is an EventTarget', target instanceof EventTarget);
                check('new EventTarget() is not an Event', !(target instanceof Event));
                check('new EventTarget() has the IDL members',
                      typeof target.addEventListener === 'function' &&
                      typeof target.removeEventListener === 'function' &&
                      typeof target.dispatchEvent === 'function');

                check('new Event() with no argument throws TypeError',
                      throwsTypeError(function () { new Event(); }));

                var got = null;
                target.addEventListener('ping', function (e) { got = e; });
                target.dispatchEvent(ev);
                check('dispatchEvent calls the listener with the event',
                      got === ev && got.type === 'ping' && got.target === target);

                return checks + ' checks, ' + (failures.length ? 'FAILED: ' + failures.join(', ') : 'all passed');
            })()
        )JS").to_string();
        assert(result.find("FAILED") == std::string::npos);
        assert(result.find("all passed") != std::string::npos);
    }

    // 2. The window realm is unaffected: Event and EventTarget were already
    //    globals there (through the Window exotic), and the change must not
    //    weaken or replace the window realm's own constructors.
    {
        TestPage page;
        JsInterpreter& js = page.js;
        const std::string result = js.eval(R"JS(
            (function () {
                var checks = 0, failures = [];
                function check(name, ok) {
                    checks++;
                    if (ok !== true) failures.push(name);
                }
                check('window realm has Event', typeof Event === 'function');
                check('window realm has EventTarget', typeof EventTarget === 'function');
                check('window Event.prototype.constructor is Event',
                      Event.prototype.constructor === Event);
                check('window EventTarget.prototype.constructor is EventTarget',
                      EventTarget.prototype.constructor === EventTarget);
                check('window new Event(type) is an Event',
                      new Event('ping') instanceof Event);
                check('window new Event(type) answers its type',
                      new Event('ping').type === 'ping');
                return checks + ' checks, ' + (failures.length ? 'FAILED: ' + failures.join(', ') : 'all passed');
            })()
        )JS").to_string();
        assert(result.find("FAILED") == std::string::npos);
        assert(result.find("all passed") != std::string::npos);
    }

    // 3. A real worker: Event and EventTarget are globals, `self` mirrors
    //    them, a constructed Event is real, and a WebSocket instance is an
    //    EventTarget (the case the row names: `ws instanceof EventTarget`).
    // Worker cells belong to their own agents. Keep the owner page out of agent
    // 0 so this oracle cannot change a later suite's automatic-GC threshold.
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage page;
        JsInterpreter& js = page.js;

        const auto wait_for = [](JsInterpreter& interpreter, const std::string& expression) {
            const auto start = std::chrono::steady_clock::now();
            while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
                EventLoop::default_loop().tick();
                EventLoop::default_loop().run_microtasks();
                if (interpreter.eval(expression).is_truthy()) return true;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return interpreter.eval(expression).is_truthy();
        };

        std::string source = R"JS(
            function probe() {
                var out = [];
                out.push('types=' + typeof Event + ',' + typeof EventTarget);
                out.push('self=' + (self.Event === Event) + ',' + (self.EventTarget === EventTarget));
                out.push('document=' + typeof document);

                var ev = new Event('ping', { bubbles: true, cancelable: true });
                out.push('event=' + [ev instanceof Event, ev.type, ev.bubbles, ev.cancelable,
                                      Event.NONE, Event.AT_TARGET].join(','));

                var target = new EventTarget();
                var got = null;
                target.addEventListener('ping', function (e) { got = e; });
                target.dispatchEvent(ev);
                out.push('dispatch=' + [got === ev, got.type, got.target === target].join(','));

                var ws = new WebSocket('ws://127.0.0.1:1/');
                out.push('ws=' + [ws instanceof WebSocket, ws instanceof EventTarget].join(','));
                ws.close();
                return out.join('|');
            }
            postMessage(probe());
        )JS";
        for (char& c : source) if (c == '\n' || c == '\r') c = ' ';
        js.eval("var eventWorkerSource = " + js_quote_for_suite(source) + ";");

        const std::string expected =
            "types=function,function|self=true,true|document=undefined|"
            "event=true,ping,true,true,0,2|"
            "dispatch=true,ping,true|"
            "ws=true,true";

        const auto run_worker = [&](const std::string& kind, const std::string& options) {
            js.eval(
                "var eventReply = '', eventError = '';"
                "var eventWorker = new Worker('data:text/javascript,' + "
                "encodeURIComponent(eventWorkerSource)" + options + ");"
                "eventWorker.onmessage = function(e){ eventReply = e.data; };"
                "eventWorker.onerror = function(e){ eventError = e.message; };"
            );
            const bool replied = wait_for(js, "eventReply !== '' || eventError !== ''");
            const std::string error = js.eval("eventError").to_string();
            if (!replied || !error.empty()) {
                std::cerr << kind << " Event/EventTarget worker error: " << error << "\n";
            }
            assert(replied);
            assert(error.empty());
            const std::string reply = js.eval("eventReply").to_string();
            assert(reply == expected);
            js.eval("eventWorker.terminate();");
        };

        run_worker("classic", "");
        run_worker("module", ", {type:'module'}");
        js.eval("eventWorkerSource = '';");
    }

    ResourceLoader::clear_origin_roots_for_testing();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);
}
