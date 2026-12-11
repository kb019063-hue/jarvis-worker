// Phase 1076, finding 1076: `MessageEvent.ports` is a `FrozenArray<MessagePort>`,
// and its constructor converts `source` and `ports` as HTML §10.2.8 asks.
//
// The landing session's `init` page, slipping #1061, named this one: of 49
// lines of `initMessageEvent` that still differed from Chromium 158, every one
// was that the browser's `ports` array is **frozen** and the engine's was not,
// on `main` and with #1061 alike. A page could write to the list the browser
// hands it: `e.ports.push(…)` returned a length here and threw there.
//
// The 34 lines below are Chromium 158's, line for line: the same script printed
// them through `tools/watch/chrome.sh` and through `build/litebird`, and the
// two outputs were identical before this suite was written. They are the four
// ways a `MessageEvent` is made (the constructor, the constructor given a list,
// `document.createEvent`, `initMessageEvent`) read eleven ways each; the
// constructor's `ports` refusals and its two `source` sentences; and the order
// the dictionary is read in, which a page with two failing properties sees.
//
// Two of the sentences are shared by every event constructor and are fixed here
// because this is the function that writes them: `Failed to construct 'X': 1
// argument required, but only 0 present.` and `Failed to construct 'X': The
// provided value is not of type 'XInit'.` — the last three lines ask a class
// other than `MessageEvent` for each.
TEST(a_messageevents_ports_is_a_frozen_array) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <script>
        window.__r = { lines: [] };
function OUT(s) { window.__r.lines.push(s); }
(function () {
  function j(v) { return v === undefined ? 'undefined' : v === null ? 'null' : String(v); }
  function reads(label, m) {
    var out = [];
    function t(name, f) { try { out.push(name + ' ' + j(f())); } catch (x) { out.push(name + ' threw ' + x.name); } }
    t('isFrozen', function () { return Object.isFrozen(m.ports); });
    t('isSealed', function () { return Object.isSealed(m.ports); });
    t('isExtensible', function () { return Object.isExtensible(m.ports); });
    t('sameObject', function () { return m.ports === m.ports; });
    t('ownNames', function () { return Object.getOwnPropertyNames(m.ports).join(','); });
    t('length', function () { var d = Object.getOwnPropertyDescriptor(m.ports, 'length'); return d.writable + ' ' + d.configurable + ' ' + d.enumerable; });
    t('push', function () { return m.ports.push(1); });
    t('index write', function () { 'use strict'; m.ports[0] = 7; return 'no throw'; });
    t('length write', function () { 'use strict'; m.ports.length = 5; return 'no throw'; });
    t('defineProperty', function () { Object.defineProperty(m.ports, 'x', { value: 1 }); return 'no throw'; });
    t('after', function () { return m.ports.length + ' ' + j(m.ports[0]); });
    OUT(label + ' => ' + out.join(' | '));
  }
  reads('the ports of a new MessageEvent', new MessageEvent('m'));
  reads('the ports of one given a list', new MessageEvent('m', { ports: [] }));
  reads('the ports of createEvent', document.createEvent('MessageEvent'));
  var e = new MessageEvent('m');
  e.initMessageEvent('x', false, false, 'd', '', '', null, []);
  reads('the ports after initMessageEvent', e);

  function c(label, f) {
    try { var x = f(); OUT(label + ' => ok | ' + (x.source === window ? 'window' : x.source === null ? 'null' : x.source === document ? 'document' : 'other') + ' | ports ' + x.ports.length + ' frozen ' + Object.isFrozen(x.ports)); }
    catch (x) { OUT(label + ' => ' + x.name + ': ' + x.message); }
  }
  var port = new MessageChannel().port1;
  c('ctor: no init', function () { return new MessageEvent('m'); });
  c('ctor: init null', function () { return new MessageEvent('m', null); });
  c('ctor: ports undefined', function () { return new MessageEvent('m', { ports: undefined }); });
  c('ctor: ports null', function () { return new MessageEvent('m', { ports: null }); });
  c('ctor: ports 5', function () { return new MessageEvent('m', { ports: 5 }); });
  c('ctor: ports a string', function () { return new MessageEvent('m', { ports: 'ab' }); });
  c('ctor: ports {}', function () { return new MessageEvent('m', { ports: {} }); });
  c('ctor: ports [1]', function () { return new MessageEvent('m', { ports: [1] }); });
  c('ctor: ports [a port]', function () { return new MessageEvent('m', { ports: [port] }); });
  c('ctor: ports an iterable of a port', function () { return new MessageEvent('m', { ports: { [Symbol.iterator]: function () { var i = 0; return { next: function () { return i++ ? { done: true } : { value: port, done: false }; } }; } } }); });
  c('ctor: ports an iterable whose iterator throws', function () { return new MessageEvent('m', { ports: { [Symbol.iterator]() { throw new URIError('it'); } } }); });
  c('ctor: source the window', function () { return new MessageEvent('m', { source: window }); });
  c('ctor: source a port', function () { return new MessageEvent('m', { source: port }); });
  c('ctor: source null', function () { return new MessageEvent('m', { source: null }); });
  c('ctor: source 5', function () { return new MessageEvent('m', { source: 5 }); });
  c('ctor: source a string', function () { return new MessageEvent('m', { source: 'x' }); });
  c('ctor: source a symbol', function () { return new MessageEvent('m', { source: Symbol('s') }); });
  c('ctor: source {}', function () { return new MessageEvent('m', { source: {} }); });
  c('ctor: source a div', function () { return new MessageEvent('m', { source: document.createElement('div') }); });
  c('ctor: source a document', function () { return new MessageEvent('m', { source: document }); });

  function bad(m) { return { toString: function () { throw new RangeError(m); }, valueOf: function () { throw new RangeError(m); } }; }
  function o(label, f) { try { f(); OUT(label + ' => ok'); } catch (x) { OUT(label + ' => ' + x.name + ': ' + x.message); } }
  o('ctor: lastEventId and origin both throw', function () { new MessageEvent('m', { origin: bad('o'), lastEventId: bad('l') }); });
  o('ctor: origin throws and ports is 5', function () { new MessageEvent('m', { origin: bad('o'), ports: 5 }); });
  o('ctor: lastEventId throws and ports is 5', function () { new MessageEvent('m', { lastEventId: bad('l'), ports: 5 }); });
  o('ctor: ports is 5 and source {}', function () { new MessageEvent('m', { ports: 5, source: {} }); });
  o('ctor: no arguments', function () { new MessageEvent(); });
  o('ctor: init a number', function () { new MessageEvent('m', 5); });
  o('ctor: type throws and init a number', function () { new MessageEvent(bad('t'), 5); });
  o('Event: no arguments', function () { new Event(); });
  o('MouseEvent: init a number', function () { new MouseEvent('m', 5); });
  o('CustomEvent: init a number', function () { new CustomEvent('c', 5); });
})();

        </script>
        </body></html>)html");
    js.notify_document_loaded();
    auto ask = [&](const char* expression) {
        return js.eval(std::string("window.__r.") + expression).to_string();
    };

    // Every question, in the browser's own words, one line each.
    assert(ask("lines.join('|')") ==
           "the ports of a new MessageEvent => isFrozen true | isSealed true | isExtensible false | sameObject true | ownNames length | length false false false | push threw TypeError | index write threw TypeError | length write threw TypeError | defineProperty threw TypeError | after 0 undefined|"
           "the ports of one given a list => isFrozen true | isSealed true | isExtensible false | sameObject true | ownNames length | length false false false | push threw TypeError | index write threw TypeError | length write threw TypeError | defineProperty threw TypeError | after 0 undefined|"
           "the ports of createEvent => isFrozen true | isSealed true | isExtensible false | sameObject true | ownNames length | length false false false | push threw TypeError | index write threw TypeError | length write threw TypeError | defineProperty threw TypeError | after 0 undefined|"
           "the ports after initMessageEvent => isFrozen true | isSealed true | isExtensible false | sameObject true | ownNames length | length false false false | push threw TypeError | index write threw TypeError | length write threw TypeError | defineProperty threw TypeError | after 0 undefined|"
           "ctor: no init => ok | null | ports 0 frozen true|"
           "ctor: init null => ok | null | ports 0 frozen true|"
           "ctor: ports undefined => ok | null | ports 0 frozen true|"
           "ctor: ports null => TypeError: Failed to construct 'MessageEvent': Failed to read the 'ports' property from 'MessageEventInit': The provided value cannot be converted to a sequence.|"
           "ctor: ports 5 => TypeError: Failed to construct 'MessageEvent': Failed to read the 'ports' property from 'MessageEventInit': The provided value cannot be converted to a sequence.|"
           "ctor: ports a string => TypeError: Failed to construct 'MessageEvent': Failed to read the 'ports' property from 'MessageEventInit': The provided value cannot be converted to a sequence.|"
           "ctor: ports {} => TypeError: Failed to construct 'MessageEvent': Failed to read the 'ports' property from 'MessageEventInit': The object must have a callable @@iterator property.|"
           "ctor: ports [1] => TypeError: Failed to construct 'MessageEvent': Failed to read the 'ports' property from 'MessageEventInit': Failed to convert value to 'MessagePort'.|"
           "ctor: ports [a port] => ok | null | ports 1 frozen true|"
           "ctor: ports an iterable of a port => ok | null | ports 1 frozen true|"
           "ctor: ports an iterable whose iterator throws => URIError: it|"
           "ctor: source the window => ok | window | ports 0 frozen true|"
           "ctor: source a port => ok | other | ports 0 frozen true|"
           "ctor: source null => ok | null | ports 0 frozen true|"
           "ctor: source 5 => TypeError: Failed to construct 'MessageEvent': Failed to read the 'source' property from 'MessageEventInit': Failed to convert value to 'EventTarget'.|"
           "ctor: source a string => TypeError: Failed to construct 'MessageEvent': Failed to read the 'source' property from 'MessageEventInit': Failed to convert value to 'EventTarget'.|"
           "ctor: source a symbol => TypeError: Failed to construct 'MessageEvent': Failed to read the 'source' property from 'MessageEventInit': Failed to convert value to 'EventTarget'.|"
           "ctor: source {} => TypeError: Failed to construct 'MessageEvent': Failed to read the 'source' property from 'MessageEventInit': Failed to convert value to 'EventTarget'.|"
           "ctor: source a div => TypeError: Failed to construct 'MessageEvent': The optional 'source' property is neither a Window nor MessagePort.|"
           "ctor: source a document => TypeError: Failed to construct 'MessageEvent': The optional 'source' property is neither a Window nor MessagePort.|"
           "ctor: lastEventId and origin both throw => RangeError: l|"
           "ctor: origin throws and ports is 5 => RangeError: o|"
           "ctor: lastEventId throws and ports is 5 => RangeError: l|"
           "ctor: ports is 5 and source {} => TypeError: Failed to construct 'MessageEvent': Failed to read the 'ports' property from 'MessageEventInit': The provided value cannot be converted to a sequence.|"
           "ctor: no arguments => TypeError: Failed to construct 'MessageEvent': 1 argument required, but only 0 present.|"
           "ctor: init a number => TypeError: Failed to construct 'MessageEvent': The provided value is not of type 'MessageEventInit'.|"
           "ctor: type throws and init a number => RangeError: t|"
           "Event: no arguments => TypeError: Failed to construct 'Event': 1 argument required, but only 0 present.|"
           "MouseEvent: init a number => TypeError: Failed to construct 'MouseEvent': The provided value is not of type 'MouseEventInit'.|"
           "CustomEvent: init a number => TypeError: Failed to construct 'CustomEvent': The provided value is not of type 'CustomEventInit'.");

    // The line that mattered: a page that writes to the list the browser gives
    // it is refused, on every event this engine makes — and the array is the
    // same object at every read, which is what `[SameObject]` buys.
}
