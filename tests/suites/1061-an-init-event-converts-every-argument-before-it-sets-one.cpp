// Phase 1061, finding 1061: the mend forward the landing of #1050 asked for.
//
// #1050 added `initMessageEvent` and wrote the event's fields before it
// converted the eighth argument, so a page that caught the browser's TypeError
// found six fields changed behind the error: Junco's page counted 30 readings
// lost on Chromium 158, and `main` before #1050 did not lose them. WebIDL
// converts every argument before the operation runs, which is what the browser
// was doing. This suite holds all five `init…Event` methods to it, with an
// argument that fails to convert at each position: an object whose `toString`
// and `valueOf` both throw for the strings, a number and a plain object for
// `source`, a document for `view`, and the `ports` list's four refusals.
//
// The 33 lines below are Chromium 158's, line for line: the same script printed
// them through `tools/watch/chrome.sh` and through `build/litebird`, and the
// two outputs were identical before this suite was written. A line is
// `question => outcome | before -> after`, so a method that changes the event
// and then throws is a line whose two halves differ.
//
// Two sentences were this engine's and not the browser's, both older than
// this phase and unchanged by it: `require_args` said
// `Failed to execute 'MessageEvent.initMessageEvent': 1 argument required…`
// where Chromium says `Failed to execute 'initMessageEvent' on 'MessageEvent':
// …` (`DomBindings.cpp` writes that sentence for every method in the file), so
// the lines that ask about a missing argument print the error's name only.
// Phase 1178 made the sentence the browser's (its suite holds it).
TEST(an_init_event_converts_every_argument_before_it_sets_one) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <script>
        window.__r = { lines: [] };
function OUT(s) { window.__r.lines.push(s); }
(function () {
  function j(v) { return v === undefined ? 'undefined' : v === null ? 'null' : String(v); }
  function d(v) { try { return j(v); } catch (x) { return 'a value whose toString throws'; } }
  function src(v) {
    return v === null || v === undefined ? j(v) : v === window ? 'window'
         : v === document ? 'document' : '[object]';
  }
  function bad(m) {
    return { toString: function () { throw new RangeError(m); },
             valueOf: function () { throw new RangeError(m); } };
  }
  function msg(e) {
    return [e.type, e.bubbles, e.cancelable, d(e.data), e.origin, e.lastEventId, src(e.source),
            e.ports.length].join('|');
  }
  function ev(label, make, f, arg) {
    var e = make();
    var before = msg(e);
    var out;
    try { f(e, arg); out = 'ok'; } catch (x) { out = x.name; }
    OUT(label + ' => ' + out + ' | ' + before + ' -> ' + msg(e));
  }
  function fresh() {
    return new MessageEvent('old', { data: 'old', origin: 'old', lastEventId: 'old' });
  }
  var P = 'initMessageEvent -- ';
  ev(P + 'type throws', fresh, function (e, a) { e.initMessageEvent(a, true, true, 'D', 'O', 'L', null, []); }, bad('t'));
  ev(P + 'bubbles throws', fresh, function (e, a) { e.initMessageEvent('new', a, true, 'D', 'O', 'L', null, []); }, bad('b'));
  ev(P + 'cancelable throws', fresh, function (e, a) { e.initMessageEvent('new', true, a, 'D', 'O', 'L', null, []); }, bad('c'));
  ev(P + 'data throws', fresh, function (e, a) { e.initMessageEvent('new', true, true, a, 'O', 'L', null, []); }, bad('d'));
  ev(P + 'origin throws', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', a, 'L', null, []); }, bad('o'));
  ev(P + 'lastEventId throws', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', 'O', a, null, []); }, bad('l'));
  ev(P + 'source 5', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', 'O', 'L', a, []); }, 5);
  ev(P + 'source a plain object', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', 'O', 'L', a, []); }, {});
  ev(P + 'ports null', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', 'O', 'L', null, a); }, null);
  ev(P + 'ports 5', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', 'O', 'L', null, a); }, 5);
  ev(P + 'ports a string', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', 'O', 'L', null, a); }, 'ab');
  ev(P + 'ports an object', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', 'O', 'L', null, a); }, {});
  ev(P + 'ports a list of one number', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', 'O', 'L', null, a); }, [1]);
  ev(P + 'every argument soft', fresh, function (e) { e.initMessageEvent('new', true, true, 'D', 'O', 'L', null, []); }, null);
  ev(P + 'source a document', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', 'O', 'L', a, []); }, document);
  ev(P + 'source the window', fresh, function (e, a) { e.initMessageEvent('new', true, true, 'D', 'O', 'L', a, []); }, window);

  function ui() { return new UIEvent('old', { detail: 3 }); }
  function usnap(e) { return [e.type, e.bubbles, src(e.view), e.detail].join('|'); }
  function uev(label, make, s, f, arg) {
    var e = make(), out;
    try { f(e, arg); out = 'ok'; } catch (x) { out = x.name; }
    OUT(label + ' => ' + out + ' | ' + s(e));
  }
  var U = 'initUIEvent -- ';
  uev(U + 'detail throws', ui, usnap, function (e, a) { e.initUIEvent('new', true, true, null, a); }, bad('d'));
  uev(U + 'view a number', ui, usnap, function (e, a) { e.initUIEvent('new', true, true, a, 1); }, 5);
  uev(U + 'view a document', ui, usnap, function (e, a) { e.initUIEvent('new', true, true, a, 1); }, document);
  uev(U + 'view the window', ui, usnap, function (e, a) { e.initUIEvent('new', true, true, a, 1); }, window);

  function mouse() { return new MouseEvent('old', { detail: 2, screenX: 7 }); }
  function msnap(e) {
    return [e.type, e.bubbles, src(e.view), e.detail, e.screenX, e.screenY, e.clientX, e.clientY,
            src(e.relatedTarget)].join('|');
  }
  var M = 'initMouseEvent -- ';
  uev(M + 'detail throws', mouse, msnap, function (e, a) { e.initMouseEvent('new', true, true, null, a); }, bad('d'));
  uev(M + 'screenX throws', mouse, msnap, function (e, a) { e.initMouseEvent('new', true, true, null, 0, a); }, bad('sx'));
  uev(M + 'clientY throws', mouse, msnap, function (e, a) { e.initMouseEvent('new', true, true, null, 0, 0, 0, 0, a); }, bad('cy'));
  uev(M + 'button throws', mouse, msnap, function (e, a) { e.initMouseEvent('new', true, true, null, 0, 0, 0, 0, 0, false, false, false, false, a); }, bad('b'));
  uev(M + 'relatedTarget a number', mouse, msnap, function (e, a) { e.initMouseEvent('new', true, true, null, 0, 0, 0, 0, 0, false, false, false, false, 0, a); }, 5);
  uev(M + 'relatedTarget a document', mouse, msnap, function (e, a) { e.initMouseEvent('new', true, true, null, 0, 0, 0, 0, 0, false, false, false, false, 0, a); }, document);

  function short(label, f) {
    try { f(); OUT(label + ' => ok'); } catch (x) { OUT(label + ' => ' + x.name); }
  }
  short('initEvent -- type throws', function () { new MouseEvent('old').initEvent(bad('e'), true, true); });
  short('initEvent -- no arguments', function () { new MouseEvent('old').initEvent(); });
  short('initUIEvent -- no arguments', function () { new UIEvent('old').initUIEvent(); });
  short('initMouseEvent -- no arguments', function () { new MouseEvent('old').initMouseEvent(); });
  short('initMessageEvent -- no arguments', function () { new MessageEvent('old').initMessageEvent(); });
  short('initCustomEvent -- no arguments', function () { new CustomEvent('old').initCustomEvent(); });

  var seen = [];
  var dispatching = new MessageEvent('old', { data: 'old' });
  document.body.addEventListener('old', function (e) {
    try { e.initMessageEvent('new', true, true, 'D'); seen.push('soft no throw'); } catch (x) { seen.push('soft ' + x.name); }
    try { e.initMessageEvent(bad('s'), true, true, 'D'); seen.push('bad no throw'); } catch (x) { seen.push('bad ' + x.name); }
    seen.push(e.type + ' ' + j(e.data));
  });
  document.body.dispatchEvent(dispatching);
  OUT('initMessageEvent -- while dispatching => ' + seen.join(' | '));
})();

        </script>
        </body></html>)html");
    js.notify_document_loaded();
    auto ask = [&](const char* expression) {
        return js.eval(std::string("window.__r.") + expression).to_string();
    };

    // Every question, in the browser's own words, one line each. `before` and
    // `after` are the same string wherever the browser left the event
    // untouched, and that is the whole of what #1050 got wrong.
    assert(ask("lines.join('|')") ==
           "initMessageEvent -- type throws => RangeError | old|false|false|old|old|old|null|0 -> old|false|false|old|old|old|null|0|"
           "initMessageEvent -- bubbles throws => ok | old|false|false|old|old|old|null|0 -> new|true|true|D|O|L|null|0|"
           "initMessageEvent -- cancelable throws => ok | old|false|false|old|old|old|null|0 -> new|true|true|D|O|L|null|0|"
           "initMessageEvent -- data throws => ok | old|false|false|old|old|old|null|0 -> new|true|true|a value whose toString throws|O|L|null|0|"
           "initMessageEvent -- origin throws => RangeError | old|false|false|old|old|old|null|0 -> old|false|false|old|old|old|null|0|"
           "initMessageEvent -- lastEventId throws => RangeError | old|false|false|old|old|old|null|0 -> old|false|false|old|old|old|null|0|"
           "initMessageEvent -- source 5 => TypeError | old|false|false|old|old|old|null|0 -> old|false|false|old|old|old|null|0|"
           "initMessageEvent -- source a plain object => TypeError | old|false|false|old|old|old|null|0 -> old|false|false|old|old|old|null|0|"
           "initMessageEvent -- ports null => TypeError | old|false|false|old|old|old|null|0 -> old|false|false|old|old|old|null|0|"
           "initMessageEvent -- ports 5 => TypeError | old|false|false|old|old|old|null|0 -> old|false|false|old|old|old|null|0|"
           "initMessageEvent -- ports a string => TypeError | old|false|false|old|old|old|null|0 -> old|false|false|old|old|old|null|0|"
           "initMessageEvent -- ports an object => TypeError | old|false|false|old|old|old|null|0 -> old|false|false|old|old|old|null|0|"
           "initMessageEvent -- ports a list of one number => TypeError | old|false|false|old|old|old|null|0 -> old|false|false|old|old|old|null|0|"
           "initMessageEvent -- every argument soft => ok | old|false|false|old|old|old|null|0 -> new|true|true|D|O|L|null|0|"
           "initMessageEvent -- source a document => ok | old|false|false|old|old|old|null|0 -> new|true|true|D|O|L|document|0|"
           "initMessageEvent -- source the window => ok | old|false|false|old|old|old|null|0 -> new|true|true|D|O|L|window|0|"
           "initUIEvent -- detail throws => RangeError | old|false|null|3|"
           "initUIEvent -- view a number => TypeError | old|false|null|3|"
           "initUIEvent -- view a document => TypeError | old|false|null|3|"
           "initUIEvent -- view the window => ok | new|true|window|1|"
           "initMouseEvent -- detail throws => RangeError | old|false|null|2|7|0|0|0|null|"
           "initMouseEvent -- screenX throws => RangeError | old|false|null|2|7|0|0|0|null|"
           "initMouseEvent -- clientY throws => RangeError | old|false|null|2|7|0|0|0|null|"
           "initMouseEvent -- button throws => RangeError | old|false|null|2|7|0|0|0|null|"
           "initMouseEvent -- relatedTarget a number => TypeError | old|false|null|2|7|0|0|0|null|"
           "initMouseEvent -- relatedTarget a document => ok | new|true|null|0|0|0|0|0|document|"
           "initEvent -- type throws => RangeError|"
           "initEvent -- no arguments => TypeError|"
           "initUIEvent -- no arguments => TypeError|"
           "initMouseEvent -- no arguments => TypeError|"
           "initMessageEvent -- no arguments => TypeError|"
           "initCustomEvent -- no arguments => TypeError|"
           "initMessageEvent -- while dispatching => soft no throw | bad RangeError | old old");

    // The line that mattered in Junco's page: an `initMessageEvent` whose
    // `ports` argument cannot be converted leaves `type`, `bubbles`,
    // `cancelable`, `data`, `origin` and `lastEventId` as they were, which is
    // what `main` before #1050 did and what the browser does.
}
