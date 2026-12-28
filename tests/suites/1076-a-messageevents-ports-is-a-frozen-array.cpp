// Phase 1076, finding 1076: `MessageEvent.ports` is a `FrozenArray<MessagePort>`,
// its constructor converts `source` and `ports` as HTML §10.2.8 asks, and the
// mend the landing session's `mport` page asked for: a frame's window is a
// window, an iterable given as `ports` is read only as far as its first value
// that is no port, and a member asked of a receiver that is not its interface
// is an `Illegal invocation`; and then `frw`, the landing session's page of
// windows, which found the mend's own fault: a window asked of the realm table
// stops being a window when its frame is removed, and a page that kept it is
// refused by both doors where the browser makes the event; and then `brand`,
// whose 43 lines say what an event is: a saved getter or an `init…Event` takes a
// real `MessageEvent` whose prototype a page has taken away, and one a frame's
// realm made, and the brand has to be the interface the event is.
//
// The landing session's `init` page, slipping #1061, named the first of these:
// of 49 lines of `initMessageEvent` that still differed from Chromium 158,
// every one was that the browser's `ports` array is **frozen**. Its `mport`
// page then lost two lines to a frame's window — "it is the source a page sees
// most, a message from a frame" — and, separately, found that an iterable with
// no end hung the engine where the browser calls `next` once.
//
// The 112 lines below are Chromium 158's, line for line: the same script printed
// them through `tools/watch/chrome.sh` and through `build/litebird`, and the
// two outputs were identical before this suite was written. They are the four
// ways a `MessageEvent` is made (the constructor, the constructor given a list,
// `document.createEvent`, `initMessageEvent`) read eleven ways each; the
// constructor's `ports` refusals and its two `source` sentences; the order the
// dictionary is read in; and then the mend — a frame's window, an endless
// iterable, and the brand of each member.
//
// Two sentences were this engine's and not the browser's when this phase
// was written: `Illegal invocation` said which interface it wanted
// (`throw_illegal_invocation`, `DomBindings.cpp`) where Chromium says only
// `Illegal invocation`, and a missing method argument was `require_args`'s
// sentence. Phase 1178 made both the browser's (its suite holds the
// sentences). The lines that carry them still print the error's name only.
TEST(a_messageevents_ports_is_a_frozen_array) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <div id="host"></div>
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

  // The mend (finding 1076, the landing session's mport page): a frame's window
  // is a window, an iterable given as `ports` is read only as far as its first
  // value that is no port, and a member asked of a receiver that is not its
  // interface is an Illegal invocation.
  var frame = document.createElement('iframe');
  document.body.appendChild(frame);
  try {
    var from_frame = new MessageEvent('m', { source: frame.contentWindow });
    OUT('ctor: source a frame window => ok | ' + (from_frame.source === frame.contentWindow ? 'the frame window' : 'other') + ' | ports ' + from_frame.ports.length + ' frozen ' + Object.isFrozen(from_frame.ports));
  } catch (x) { OUT('ctor: source a frame window => ' + x.name); }
  try {
    var init_frame = document.createEvent('MessageEvent');
    init_frame.initMessageEvent('n', false, false, 'd', '', '', frame.contentWindow, []);
    OUT('initMessageEvent: a frame window as source => ok | ' + (init_frame.source === frame.contentWindow ? 'the frame window' : 'other'));
  } catch (x) { OUT('initMessageEvent: a frame window as source => ' + x.name); }
  var endless_next = 0, endless = {};
  endless[Symbol.iterator] = function () { return { next: function () { endless_next++; return { done: false, value: 1 }; } }; };
  try { new MessageEvent('m', { ports: endless }); OUT('ctor: an iterable with no end as ports => returned after ' + endless_next + ' next'); }
  catch (x) { OUT('ctor: an iterable with no end as ports => threw ' + x.name + ' after ' + endless_next + ' next'); }
  function brand(label, f) { try { f(); OUT(label + ' => ok'); } catch (x) { OUT(label + ' => ' + x.name); } }
  brand('the ports getter on an Event', function () { Object.getOwnPropertyDescriptor(MessageEvent.prototype, 'ports').get.call(new Event('x')); });
  brand('the ports getter on a plain object', function () { Object.getOwnPropertyDescriptor(MessageEvent.prototype, 'ports').get.call({}); });
  brand('the detail getter on an Event', function () { Object.getOwnPropertyDescriptor(UIEvent.prototype, 'detail').get.call(new Event('x')); });
  brand('the detail getter on a MouseEvent', function () { Object.getOwnPropertyDescriptor(UIEvent.prototype, 'detail').get.call(new MouseEvent('x', { detail: 3 })); });
  brand('initMessageEvent on an Event', function () { MessageEvent.prototype.initMessageEvent.call(new Event('x'), 'a'); });
  brand('initMessageEvent on an Event with no argument', function () { MessageEvent.prototype.initMessageEvent.call(new Event('x')); });
  brand('initUIEvent on an Event', function () { UIEvent.prototype.initUIEvent.call(new Event('x'), 'a'); });
  brand('initMouseEvent on a UIEvent', function () { MouseEvent.prototype.initMouseEvent.call(new UIEvent('x'), 'a'); });
  brand('initCustomEvent on an Event', function () { CustomEvent.prototype.initCustomEvent.call(new Event('x'), 'a'); });
  brand('initEvent on an Event', function () { Event.prototype.initEvent.call(new Event('x'), 'a'); });
  o('ctor: source an object that inherits from the window', function () { new MessageEvent('m', { source: Object.create(window) }); });
  o('initMessageEvent: source an object that inherits from the window', function () { var x = document.createEvent('MessageEvent'); x.initMessageEvent('n', false, false, 'd', '', '', Object.create(window), []); });
  o('initMessageEvent: source a MessageChannel', function () { var x = document.createEvent('MessageEvent'); x.initMessageEvent('n', false, false, 'd', '', '', new MessageChannel(), []); });
  o('initMessageEvent: source an Event', function () { var x = document.createEvent('MessageEvent'); x.initMessageEvent('n', false, false, 'd', '', '', new Event('x'), []); });
  o('initMessageEvent: source a new EventTarget and a port', function () { var x = document.createEvent('MessageEvent'); x.initMessageEvent('n', false, false, 'd', '', '', new EventTarget(), [port]); });
  // The landing session's `frw` page (finding 1076): the window a page kept
  // is still a window after its frame is gone. The mend before this one asked
  // the realm table, and a removed frame's realm is erased from it, so the
  // window of a frame a page had closed was refused where the browser takes it
  // — `LOST 1` of 17 lines. The brand is the object's itself now
  // (`is_window_object`): a global object wears a `WindowExotic` and nothing
  // else does, so the window is a window whether its realm runs or has ended,
  // and `Object.create(window)` and a document are still no window. The frame
  // this suite made above is removed first, so that the page's frames are the
  // 120 of the page and nothing else; every count below is the browser's.
  frame.remove();
  var frw_host = document.getElementById('host'), W = [], F = [], D = [];
  for (var i = 0; i < 120; i++) { var f = document.createElement('iframe'); frw_host.appendChild(f); F.push(f); W.push(f.contentWindow); D.push(f.contentDocument); }
  var KIND = [];
  for (var i = 0; i < 120; i++) { var k = 'kept'; if (i % 3 === 0) { F[i].remove(); k = 'removed'; } else if (i % 5 === 0) { F[i].src = 'about:blank'; k = 'navigated'; } else if (i % 7 === 0) { try { D[i].open(); D[i].write('<p>x</p>'); D[i].close(); } catch (e) {} k = 'written anew'; } KIND.push(k); }
  function frw_round(tag) {
    var tally = {};
    for (var i = 0; i < 120; i++) { var r = [];
      try { var m = new MessageEvent('m', { source: W[i] }); r.push(m.source === W[i] ? 'made, source is it' : 'made, source is ' + (m.source === null ? 'null' : typeof m.source)); } catch (e) { r.push('the constructor threw ' + e.name); }
      try { var m2 = document.createEvent('MessageEvent'); m2.initMessageEvent('m', false, false, 'd', 'o', 'l', W[i]); r.push(m2.source === W[i] ? 'init, source is it' : 'init, source is ' + (m2.source === null ? 'null' : typeof m2.source)); } catch (e) { r.push('init threw ' + e.name); }
      try { var u = new UIEvent('u', { view: W[i] }); r.push(u.view === W[i] ? 'view is it' : 'view is ' + (u.view === null ? 'null' : typeof u.view)); } catch (e) { r.push('UIEvent threw ' + e.name); }
      var key = KIND[i] + ': ' + r.join('; '); tally[key] = (tally[key] || 0) + 1; }
    Object.keys(tally).sort().forEach(function (k) { OUT('frw ' + tag + ' | ' + k + ' => ' + tally[k]); });
  }
  frw_round('at once');
  var frw_made = 0;
  for (var j = 0; j < 400; j++) { var g = document.createElement('iframe'); frw_host.appendChild(g); var gw = g.contentWindow; try { new MessageEvent('m', { source: gw }); frw_made++; } catch (e) {} g.remove(); try { new MessageEvent('m', { source: gw }); frw_made++; } catch (e) {} }
  OUT('frw 400 more frames made and removed, events made with their windows => ' + frw_made);
  var junk = []; for (var j = 0; j < 20000; j++) junk.push({ a: j, b: [j] }); junk = null;
  frw_round('after 400 more frames');
  function frw_no(label, f) { try { var v = f(); OUT('frw not a window, ' + label + ' => made, source ' + (v === null ? 'null' : typeof v)); } catch (e) { OUT('frw not a window, ' + label + ' => threw ' + e.name); } }
  frw_no('a frame element', function () { return new MessageEvent('m', { source: F[1] }).source; });
  frw_no("a kept frame's document", function () { return new MessageEvent('m', { source: D[1] }).source; });
  frw_no("a removed frame's document", function () { return new MessageEvent('m', { source: D[0] }).source; });
  frw_no("Object.create of a frame's window", function () { return new MessageEvent('m', { source: Object.create(W[1]) }).source; });
  frw_no("Object.create of a removed frame's window", function () { return new MessageEvent('m', { source: Object.create(W[0]) }).source; });
  frw_no("a frame's window as the view of a UIEvent after removal, read twice", function () { var u = new UIEvent('u', { view: W[3] }); return u.view === u.view && u.view === W[3] ? null : undefined; });
  OUT('frw the frames left in the document => ' + document.querySelectorAll('iframe').length + ', window.length ' + window.length);
  OUT('frw the end => reached');
  // And the landing session's `brand` page (43 lines): a saved getter or an
  // `init…Event` given a receiver that is a real instance of the interface,
  // whatever a page has done to its prototype and whichever realm made it. The
  // brand is `EventState::iface` — the interface the event *is*, set where it
  // is made — and not a walk up the prototypes, which lost 30 of these 43: a
  // page that takes the prototype away, and a frame's event given to a getter
  // of this realm, are both receivers Chromium takes.
  var BRAND = [['MessageEvent', 'data', 'initMessageEvent'], ['CustomEvent', 'detail', 'initCustomEvent'], ['UIEvent', 'detail', 'initUIEvent'], ['MouseEvent', 'clientX', 'initMouseEvent'], ['KeyboardEvent', 'key', ''], ['FocusEvent', 'relatedTarget', '']];
  function brand_report(label, f) { try { var x = f(); OUT('brand ' + label + ' => ' + (x === undefined ? 'undefined' : x === null ? 'null' : String(x))); } catch (e) { OUT('brand ' + label + ' => throws ' + e.name); } }
  for (var i = 0; i < BRAND.length; i++) {
    (function (c) {
      var name = c[0], prop = c[1], method = c[2], ctor = window[name];
      if (!ctor) { OUT('brand ' + name + ' | unavailable => yes'); return; }
      var desc = Object.getOwnPropertyDescriptor(ctor.prototype, prop);
      if (!desc || !desc.get) { OUT('brand ' + name + ' | missing getter => yes'); return; }
      var get = desc.get;
      var e = new ctor('z');
      brand_report(name + ' | own initial', function () { return get.call(e); });
      try { Object.setPrototypeOf(e, null); OUT('brand ' + name + ' | set null => ok'); } catch (err) { OUT('brand ' + name + ' | set null => throws ' + err.name); }
      brand_report(name + ' | getter after null', function () { return get.call(e); });
      if (method) {
        var fn = ctor.prototype[method];
        brand_report(name + ' | init after null', function () { return fn.call(e, 'new'); });
        brand_report(name + ' | getter after init', function () { return get.call(e); });
      }
      var bf = document.createElement('iframe'); document.body.appendChild(bf); var bw = bf.contentWindow;
      if (bw && bw[name]) {
        var foreign = new bw[name]('x');
        brand_report(name + ' | foreign getter', function () { return get.call(foreign); });
        if (method) { var fn2 = ctor.prototype[method]; brand_report(name + ' | foreign init', function () { return fn2.call(foreign, 'new'); }); }
        bf.remove();
        brand_report(name + ' | removed foreign getter', function () { return get.call(foreign); });
      } else { OUT('brand ' + name + ' | foreign => unavailable'); bf.remove(); }
    })(BRAND[i]);
  }
  OUT('brand the end => reached');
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
           "CustomEvent: init a number => TypeError: Failed to construct 'CustomEvent': The provided value is not of type 'CustomEventInit'.|"
           "ctor: source a frame window => ok | the frame window | ports 0 frozen true|"
           "initMessageEvent: a frame window as source => ok | the frame window|"
           "ctor: an iterable with no end as ports => threw TypeError after 1 next|"
           "the ports getter on an Event => TypeError|"
           "the ports getter on a plain object => TypeError|"
           "the detail getter on an Event => TypeError|"
           "the detail getter on a MouseEvent => ok|"
           "initMessageEvent on an Event => TypeError|"
           "initMessageEvent on an Event with no argument => TypeError|"
           "initUIEvent on an Event => TypeError|"
           "initMouseEvent on a UIEvent => TypeError|"
           "initCustomEvent on an Event => TypeError|"
           "initEvent on an Event => ok|"
           "ctor: source an object that inherits from the window => TypeError: Failed to construct 'MessageEvent': Failed to read the 'source' property from 'MessageEventInit': Failed to convert value to 'EventTarget'.|"
           "initMessageEvent: source an object that inherits from the window => TypeError: Failed to execute 'initMessageEvent' on 'MessageEvent': parameter 7 is not of type 'EventTarget'.|"
           "initMessageEvent: source a MessageChannel => TypeError: Failed to execute 'initMessageEvent' on 'MessageEvent': parameter 7 is not of type 'EventTarget'.|"
           "initMessageEvent: source an Event => TypeError: Failed to execute 'initMessageEvent' on 'MessageEvent': parameter 7 is not of type 'EventTarget'.|"
           "initMessageEvent: source a new EventTarget and a port => ok|frw at once | kept: made, source is it; init, source is it; view is it => 54|frw at once | navigated: made, source is it; init, source is it; view is it => 16|frw at once | removed: made, source is it; init, source is it; view is it => 40|frw at once | written anew: made, source is it; init, source is it; view is it => 10|frw 400 more frames made and removed, events made with their windows => 800|frw after 400 more frames | kept: made, source is it; init, source is it; view is it => 54|frw after 400 more frames | navigated: made, source is it; init, source is it; view is it => 16|frw after 400 more frames | removed: made, source is it; init, source is it; view is it => 40|frw after 400 more frames | written anew: made, source is it; init, source is it; view is it => 10|frw not a window, a frame element => threw TypeError|frw not a window, a kept frame's document => threw TypeError|frw not a window, a removed frame's document => threw TypeError|frw not a window, Object.create of a frame's window => threw TypeError|frw not a window, Object.create of a removed frame's window => threw TypeError|frw not a window, a frame's window as the view of a UIEvent after removal, read twice => made, source null|frw the frames left in the document => 80, window.length 80|frw the end => reached|brand MessageEvent | own initial => null|brand MessageEvent | set null => ok|brand MessageEvent | getter after null => null|brand MessageEvent | init after null => undefined|brand MessageEvent | getter after init => null|brand MessageEvent | foreign getter => null|brand MessageEvent | foreign init => undefined|brand MessageEvent | removed foreign getter => null|brand CustomEvent | own initial => null|brand CustomEvent | set null => ok|brand CustomEvent | getter after null => null|brand CustomEvent | init after null => undefined|brand CustomEvent | getter after init => null|brand CustomEvent | foreign getter => null|brand CustomEvent | foreign init => undefined|brand CustomEvent | removed foreign getter => null|brand UIEvent | own initial => 0|brand UIEvent | set null => ok|brand UIEvent | getter after null => 0|brand UIEvent | init after null => undefined|brand UIEvent | getter after init => 0|brand UIEvent | foreign getter => 0|brand UIEvent | foreign init => undefined|brand UIEvent | removed foreign getter => 0|brand MouseEvent | own initial => 0|brand MouseEvent | set null => ok|brand MouseEvent | getter after null => 0|brand MouseEvent | init after null => undefined|brand MouseEvent | getter after init => 0|brand MouseEvent | foreign getter => 0|brand MouseEvent | foreign init => undefined|brand MouseEvent | removed foreign getter => 0|brand KeyboardEvent | own initial => |brand KeyboardEvent | set null => ok|brand KeyboardEvent | getter after null => |brand KeyboardEvent | foreign getter => |brand KeyboardEvent | removed foreign getter => |brand FocusEvent | own initial => null|brand FocusEvent | set null => ok|brand FocusEvent | getter after null => null|brand FocusEvent | foreign getter => null|brand FocusEvent | removed foreign getter => null|brand the end => reached");

    // The lines that mattered: a page that writes to the list the browser gives
    // it is refused, on every event this engine makes; a message from a frame
    // has the frame's window as its source, and still has it when the page has
    // removed the frame; and an iterable with no end is read once, not to its
    // end, because the first value that is no port ends the reading.
}
