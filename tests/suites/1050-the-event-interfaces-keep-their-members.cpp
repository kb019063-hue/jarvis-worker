// Phase 1050, finding 1050: five answers about the shape of the event
// interfaces, measured against Chromium 158 on 10 December 2026
// (`tools/watch/chrome.sh`), all in `src/js/DomEventBindings.cpp`:
//
//   Object.getOwnPropertyNames(Event.prototype).length
//     Chromium: 22, no `isTrusted`   here before: 23, one of them `isTrusted`
//   MessageEvent.prototype             8 names, 6 before  (initMessageEvent,
//                                      userActivation)
//   UIEvent.prototype                  7 names, 5 before  (pseudoTarget,
//                                      sourceCapabilities)
//   MouseEvent.prototype              26 names, 22 before (fromElement,
//                                      toElement; layerX and layerY came with
//                                      Phase 1074, which is why 24 here is 26)
//   `me.initMessageEvent(...)`         the seven fields it sets, the two
//                                      answers it leaves, and the TypeError a
//                                      port it cannot take raises
//
// The values below are the browser's, line for line: the same script printed
// them through `chrome.sh` and through `build/litebird`, and the two outputs
// were identical before this suite was written.
TEST(the_event_interfaces_keep_their_members_where_the_browser_has_them) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <script>
        window.__r = {};
        function j(v) { return v === undefined ? 'undefined' : v === null ? 'null' : String(v); }
        function names(C) { return Object.getOwnPropertyNames(C.prototype).length; }

        window.__r.counts = [names(Event), names(MessageEvent), names(UIEvent),
                             names(MouseEvent)].join('|');
        window.__r.protoTrusted =
            j(Object.getOwnPropertyDescriptor(Event.prototype, 'isTrusted'));

        var me = new MessageEvent('m', {data: 7, origin: 'o', lastEventId: 'L',
                                        source: window, ports: []});
        me.initMessageEvent('z', true, true, 'D', 'O', 'LL', null, []);
        window.__r.fields = [me.type, me.bubbles, me.cancelable, me.data, me.origin,
                             me.lastEventId, j(me.source), me.ports.length].map(j).join('|');

        var short = new MessageEvent('m');
        short.initMessageEvent('x', false, false);
        window.__r.shortFields = [j(short.data), short.origin, short.lastEventId,
                                  j(short.source), short.ports.length].join('|');
        window.__r.length = Object.getOwnPropertyDescriptor(MessageEvent.prototype,
                                                            'initMessageEvent').value.length;
        window.__r.activation = j(me.userActivation);

        var ui = new UIEvent('u');
        window.__r.caps = j(ui.sourceCapabilities) + '|' + j(ui.pseudoTarget);

        var over = new MouseEvent('mouseover', {relatedTarget: document.body});
        var out = new MouseEvent('mouseout', {relatedTarget: document.body});
        var click = new MouseEvent('click', {relatedTarget: document.body});
        var none = new MouseEvent('mousemove');
        window.__r.aliases = [over, out, click, none].map(function (e) {
            return (e.fromElement === document.body ? 'body' : j(e.fromElement)) + '>' +
                   (e.toElement === document.body ? 'body' : j(e.toElement));
        }).join('|');

        var ev = new Event('t');
        window.__r.own = Object.getOwnPropertyNames(ev).join(',');
        var seen = [];
        document.body.addEventListener('t', function (e) { seen.push(e.isTrusted); });
        document.body.dispatchEvent(ev);
        window.__r.dispatched = seen.join(',') + '|' + Object.getOwnPropertyNames(ev).join(',');

        // What WebIDL does to the eighth argument, in the browser's words:
        // undefined is the empty sequence; a non-object is *cannot be
        // converted to a sequence*; an object with no callable
        // Symbol.iterator has its own sentence; an entry that is not a port
        // is the conversion's TypeError. Chromium 158, the same seven.
        var eighth = [undefined, null, 5, 'ab', {}, [], [1]];
        window.__r.ports = eighth.map(function (v) {
            try {
                new MessageEvent('m').initMessageEvent('y', false, false, 'd', '', '', null, v);
                return 'ok';
            } catch (e) {
                return e.name + ': ' + e.message.replace(
                    "Failed to execute 'initMessageEvent' on 'MessageEvent': ", '');
            }
        }).join('|');
        </script>
        </body></html>)html");
    js.notify_document_loaded();

    auto ask = [&](const char* key) {
        return js.eval(std::string("window.__r.") + key).to_string();
    };

    // The prototype shapes: `Event` loses the getter it should never have had
    // (DOM §2.2 makes `isTrusted` [LegacyUnforgeable]), and the three
    // subclasses gain the members the browser lists.
    assert(ask("counts") == "22|8|7|26");
    assert(ask("protoTrusted") == "undefined");

    // `initMessageEvent` sets its seven fields, and with the arguments the
    // browser was given: `data` with no argument is null (not undefined),
    // `origin` and `lastEventId` are empty strings, `source` is null, and the
    // port list is empty.
    assert(ask("fields") == "z|true|true|D|O|LL|null|0");
    assert(ask("shortFields") == "null|||null|0");
    assert(ask("length") == "1");
    assert(ask("activation") == "null");

    // `sourceCapabilities` and `pseudoTarget` answer null on a constructed
    // event; what the browser carries on a real input event is not a value
    // this engine can make.
    assert(ask("caps") == "null|null");

    // UI Events §3.5's aliases: `mouseout` is the only type whose
    // `toElement` is the related target, and `fromElement` is the related
    // target for every type but `mouseout`.
    assert(ask("aliases") == "body>null|null>body|body>null|null>null");

    // The own accessor is still there and still reads the trusted flag, and
    // a script's dispatch leaves it false.
    assert(ask("own") == "isTrusted");
    assert(ask("dispatched") == "false|isTrusted");

    // A `sequence<MessagePort>`: `undefined` is empty, everything that is
    // not an object is refused as a sequence, an object with no
    // `Symbol.iterator` is refused by the iteration rule, and an entry that
    // is not a port is refused by the conversion — each in the browser's own
    // sentence, not one of this engine's.
    assert(ask("ports") ==
           "ok"
           "|TypeError: The provided value cannot be converted to a sequence."
           "|TypeError: The provided value cannot be converted to a sequence."
           "|TypeError: The provided value cannot be converted to a sequence."
           "|TypeError: The object must have a callable @@iterator property."
           "|ok"
           "|TypeError: Failed to convert value to 'MessagePort'.");
}
