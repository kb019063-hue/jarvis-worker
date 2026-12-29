// Phase 1549, finding 1549: the window's clock is a `Performance`, and it is the one
// clock an event's `timeStamp` reads.
//
// `performance` was there and was not. The interpreter had built a plain object with a
// `now` of its own — a data property on the global, `[object Object]`, no `EventTarget`
// behind it, and no `Performance` interface anywhere — and it started that clock when the
// script began, while `Event.timeStamp` was measured from a moment the event bindings
// picked for themselves when the first event was made. A page could therefore hold
// `before = performance.now()`, construct an event whose `timeStamp` said about `0`, and
// read `after = performance.now()`; both of the assertions of
// `Event-timestamp-high-resolution.html` failed, as did the two files that dispatch at
// `performance` and ask whether its `wheel` listeners are passive.
//
// What ships is one clock and one interface. `hr-time`'s `Performance` is registered as an
// `EventTarget` and is the window's own object, so it is branded, `addEventListener` works,
// and `new Performance()` is refused the way every other non-constructible interface is
// refused; `now()` reads `dom::time_now`, which is what makes an event's `timeStamp`, so the
// two cannot disagree about when the page started; and that reading is taken once at the
// start of the page, because a clock whose origin is the first event the page makes is a
// clock that was not running while the page waited.
//
// The same function rounds down to a multiple of 5 microseconds, which is the grid the
// platform puts under every timestamp a page can read
// (`Event-timestamp-safe-resolution.html` measures it with a greatest common divisor). The
// wider grid of a cross-origin-isolated cluster is not taken: there is no
// `crossOriginIsolated` here, so no agent cluster of this engine is isolated.

TEST(the_windows_clock_is_a_performance_object_and_events_read_it) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body><div id="d"></div>
        <script>
        window.__r = [];
        function record(label, value) { window.__r.push(label + '=' + value); }
        function ask(label, x) {
            try { record(label, String(typeof x === 'function' ? x() : x)); }
            catch (e) { record(label, 'throw ' + e.name); }
        }

        // --- the interface ---------------------------------------------------
        ask('target', function () {
            return [performance instanceof EventTarget, performance instanceof Performance].join('|');
        });
        ask('brand', Object.prototype.toString.call(performance));
        ask('ctor', typeof Performance);
        ask('illegal', function () { return new Performance(); });
        ask('one', window.performance === performance);
        ask('again', performance === performance);
        ask('hasNow', typeof performance.now + '|' + (typeof Object.getOwnPropertyDescriptor(Performance.prototype, 'now').value));
        ask('addIsOwn', typeof performance.addEventListener);

        // --- the clock, one function read three ways -------------------------
        var stamps = [];
        ['MouseEvent', 'KeyboardEvent', 'WheelEvent', 'FocusEvent', 'GamepadEvent'].forEach(function (name) {
            var before = performance.now();
            var e = new window[name]('test');
            var after = performance.now();
            stamps.push(name.charAt(0) + ((e.timeStamp >= before && e.timeStamp <= after) ? 'y' : 'n'));
        });
        ask('between', stamps.join(','));
        ask('monotonic', performance.now() <= performance.now());
        ask('originStable', performance.timeOrigin === performance.timeOrigin);
        ask('originKind', typeof performance.timeOrigin);
        ask('dateAgrees', Math.abs((Date.now() - performance.now()) - performance.timeOrigin) < 1);
        ask('jsonIsOrigin', function () {
            var s = JSON.stringify(performance);
            return s.slice(0, 13) === '{"timeOrigin"';
        });

        // --- the grid --------------------------------------------------------
        var offGrid = 0, moved = 0, last = new MouseEvent('a').timeStamp;
        for (var i = 0; i < 400; i++) {
            var e = new MouseEvent('b');
            var ticks = Math.round(e.timeStamp * 200); // 200 ticks of 5 us make a millisecond
            if (Math.abs(e.timeStamp * 200 - ticks) > 1e-6) offGrid++;
            if (e.timeStamp !== last) {
                moved++;
                if (Math.round((e.timeStamp - last) * 1000) % 5 !== 0) offGrid++;
                last = e.timeStamp;
            }
        }
        ask('grid', offGrid + '|' + (moved > 0));

        // --- an EventTarget, which is what the two dispatch files ask -------
        ask('dispatch', function () {
            var seen = 0, duringEvent = 'x';
            function listener(event) { seen++; duringEvent = window.event === event; }
            performance.addEventListener('test', listener);
            var returned = performance.dispatchEvent(new Event('test'));
            performance.removeEventListener('test', listener);
            var afterDispatch = window.event;
            return [seen, returned, typeof afterDispatch, duringEvent].join('|');
        });
        ask('notPassive', function () {
            var prevented = 'none';
            function listener(event) { event.preventDefault(); prevented = event.defaultPrevented; }
            performance.addEventListener('wheel', listener);
            var returned = performance.dispatchEvent(new Event('wheel', { cancelable: true }));
            performance.removeEventListener('wheel', listener);
            return [prevented, returned].join('|');
        });
        ask('signalLike', function () {
            // Being an EventTarget is also what lets a page wait on the clock object.
            var hit = false;
            performance.addEventListener('once', function () { hit = true; });
            performance.dispatchEvent(new Event('once'));
            return hit;
        });

        // --- the event the timestamp test constructs -------------------------
        ask('gamepad', function () {
            var g = new GamepadEvent('gamepadconnected');
            return [g instanceof Event, g.type, String(g.gamepad), typeof g.timeStamp].join('|');
        });
        ask('gamepadProto', typeof Object.getOwnPropertyDescriptor(GamepadEvent.prototype, 'gamepad').get);

        // --- another window has its own clock --------------------------------
        var f = document.createElement('iframe');
        document.body.appendChild(f);
        ask('frame', function () {
            var p = f.contentWindow.performance;
            return [p !== performance, Object.prototype.toString.call(p),
                    typeof p.now, p.now() >= 0 && p.now() < 60000].join('|');
        });
        </script></body>)html");

    const std::string log = page.js.eval("window.__r.join('\\n')").to_string();
    auto find = [&log](const std::string& label) {
        const std::string head = label + "=";
        size_t at = log.find(head);
        assert(at != std::string::npos);
        size_t end = log.find('\n', at);
        return log.substr(at + head.size(), (end == std::string::npos ? log.size() : end) - at - head.size());
    };

    // An interface, not an object literal: branded, inherited, and refused as a constructor.
    assert(find("target") == "true|true");
    assert(find("brand") == "[object Performance]");
    assert(find("ctor") == "function");
    assert(find("illegal") == "throw TypeError");
    assert(find("one") == "true");
    assert(find("again") == "true");
    assert(find("hasNow") == "function|function");
    assert(find("addIsOwn") == "function");

    // The five constructed events all have a `timeStamp` between two samples of
    // `performance.now()`, which is what one clock means.
    assert(find("between") == "My,Ky,Wy,Fy,Gy");
    assert(find("monotonic") == "true");
    // The origin is one value for the life of the window, and it names the millisecond
    // `Date.now()` and `performance.now()` are measured against.
    assert(find("originStable") == "true");
    assert(find("originKind") == "number");
    assert(find("dateAgrees") == "true");
    assert(find("jsonIsOrigin") == "true");

    // Every stamp is a multiple of 5 microseconds, and the clock does move.
    assert(find("grid") == "0|true");

    // Dispatch reaches the object, the window's current event is set while it runs and is
    // taken back after, and a `wheel` listener on a non-Node target is not passive.
    assert(find("dispatch") == "1|true|undefined|true");
    assert(find("notPassive") == "true|false");
    assert(find("signalLike") == "true");

    assert(find("gamepad") == "true|gamepadconnected|null|number");
    assert(find("gamepadProto") == "function");

    // A child window's clock is its own — another object, of the same interface, started
    // when that window was — and it reads from the same instant, so it is not ahead.
    assert(find("frame") == "true|[object Performance]|function|true");
}
