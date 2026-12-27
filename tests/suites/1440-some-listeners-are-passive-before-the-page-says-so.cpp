// Phase 1440, finding 1440: three rules the engine had backwards, each one found
// by `dom/events` — the family vendored and run this phase (tests/wpt/README.md).
//
//   * DOM's "default passive value": `wheel`, `mousewheel`, `touchstart` and
//     `touchmove` are passive on the Window, the Document, the root element and
//     the body element before the page says anything, and nowhere else;
//   * HTML's four legacy prefixed animation handlers, whose attribute is written
//     all lowercase while the event type it listens for keeps its capitals;
//   * the options dictionary is converted whatever the callback turns out to be,
//     so its getters run and a `signal` that is not an AbortSignal throws for
//     `addEventListener(type, null, options)` too.

TEST(some_listeners_are_passive_before_the_page_says_so) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body><div id="d"></div>
        <script>
        window.__r = [];
        function record(label, value) { window.__r.push(label + '=' + value); }

        // What a cancelable event of `type` leaves behind when one listener is
        // added to `target`: a passive listener cannot cancel it, so the event
        // is not canceled and dispatchEvent() answers true.
        function outcome(target, type, options) {
            var prevented = 'none', returned = 'none';
            var listener = function (e) {
                e.preventDefault();
                prevented = String(e.defaultPrevented);
            };
            if (options === 'omitted') target.addEventListener(type, listener);
            else target.addEventListener(type, listener, options);
            returned = String(target.dispatchEvent(new Event(type, {cancelable: true})));
            target.removeEventListener(type, listener);
            return prevented + '/' + returned;
        }

        var root = document.documentElement, body = document.body;
        var div = document.getElementById('d');
        var kinds = ['wheel', 'mousewheel', 'touchstart', 'touchmove'];
        for (var i = 0; i < kinds.length; ++i) {
            var type = kinds[i];
            record('default:' + type,
                   [outcome(window, type, 'omitted'), outcome(document, type, 'omitted'),
                    outcome(root, type, 'omitted'), outcome(body, type, 'omitted'),
                    outcome(div, type, 'omitted')].join(','));
        }
        record('touchend', outcome(body, 'touchend', 'omitted'));
        record('explicit', [outcome(body, 'wheel', {passive: false}),
                            outcome(body, 'wheel', {passive: true}),
                            outcome(body, 'wheel', {passive: undefined}),
                            outcome(div, 'wheel', {passive: true})].join(','));
        record('plainTarget', outcome(new EventTarget(), 'wheel', 'omitted'));
        record('listenerOnDivStaysPassive', outcome(div, 'wheel', {passive: true}));

        // --- HTML's legacy prefixed animation event handlers -----------------
        var holder = document.createElement('div');
        record('attributes', ['onwebkitanimationstart', 'onwebkitanimationiteration',
                              'onwebkitanimationend', 'onwebkittransitionend']
            .map(function (n) { return n in holder ? 'y' : 'n'; }).join(''));
        var prefixedSaw = 0, unprefixedSaw = 0;
        holder.onwebkitanimationend = function () { prefixedSaw++; };
        holder.onanimationend = function () { unprefixedSaw++; };
        record('notAliases', String(holder.onwebkitanimationend !== holder.onanimationend));
        holder.dispatchEvent(new Event('webkitAnimationEnd'));
        record('prefixedEvent', prefixedSaw + '/' + unprefixedSaw);
        holder.dispatchEvent(new Event('animationend'));
        record('unprefixedEvent', prefixedSaw + '/' + unprefixedSaw);
        var span = document.createElement('span');
        span.setAttribute('onwebkittransitionend', 'window.__attr = 1;');
        span.dispatchEvent(new Event('webkitTransitionEnd'));
        record('contentAttribute', String(window.__attr || 0));

        // --- The options are converted even when there is no callback --------
        var et = new EventTarget();
        var reads = [];
        var probe = {};
        ['capture', 'once', 'passive'].forEach(function (key) {
            Object.defineProperty(probe, key, {
                get: function () { reads.push(key); return false; }
            });
        });
        Object.defineProperty(probe, 'dummy', {
            get: function () { reads.push('dummy'); return false; }
        });
        et.addEventListener('x', null, probe);
        record('addNullCallback', reads.join(','));
        reads = [];
        et.removeEventListener('x', null, probe);
        record('removeNullCallback', reads.join(','));
        var threw = 'no';
        try { et.addEventListener('x', null, {signal: null}); } catch (e) { threw = e.name; }
        record('nullSignal', threw);
        // A callback that is neither callable nor null is Argument 1, so its
        // conversion throws before the dictionary is read: no getter runs.
        reads = [];
        threw = 'no';
        try { et.addEventListener('x', 123, probe); } catch (e) { threw = e.name; }
        record('primitiveCallback', threw + '/' + reads.join(','));
        reads = [];
        threw = 'no';
        try { et.removeEventListener('x', 'abc', probe); } catch (e) { threw = e.name; }
        record('primitiveCallbackRemoved', threw + '/' + reads.join(','));
        threw = 'no';
        try { et.addEventListener('x', function () {}, {signal: null}); } catch (e) { threw = e.name; }
        record('nullSignalWithCallback', threw);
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

    // Passive by default for the four objects, and not for a `div` — for each
    // of the four event types. `false/true` is "not canceled, dispatch true".
    const std::string expected = "false/true,false/true,false/true,false/true,true/false";
    assert(find("default:wheel") == expected);
    assert(find("default:mousewheel") == expected);
    assert(find("default:touchstart") == expected);
    assert(find("default:touchmove") == expected);
    // A type outside the four keeps the ordinary default.
    assert(find("touchend") == "true/false");
    // What the page writes beats the default in both directions; an
    // `undefined` value is the member being absent, so the default stands.
    assert(find("explicit") == "true/false,false/true,false/true,false/true");
    assert(find("plainTarget") == "true/false");
    assert(find("listenerOnDivStaysPassive") == "false/true");

    assert(find("attributes") == "yyyy");
    assert(find("notAliases") == "true");
    assert(find("prefixedEvent") == "1/0");
    // An untrusted `animationend` does not reach the prefixed handler: DOM's
    // listener filtering rewrites the name only for a trusted event.
    assert(find("unprefixedEvent") == "1/1");
    assert(find("contentAttribute") == "1");

    assert(find("addNullCallback") == "capture,once,passive");
    assert(find("removeNullCallback") == "capture");
    assert(find("nullSignal") == "TypeError");
    // The callback's conversion comes first and the dictionary's second, so a
    // primitive throws with the getters untouched — and `null` is no primitive
    // here: it is the callback the entry point accepts.
    assert(find("primitiveCallback") == "TypeError/");
    assert(find("primitiveCallbackRemoved") == "TypeError/");
    assert(find("nullSignalWithCallback") == "TypeError");
}
