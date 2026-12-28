// Finding 946: three answers of a dispatch that Chromium 158 gives and
// this engine did not (docs/tasks/935-composedpath-shows-the-inside-of-a-
// closed-shadow-tree.md, row 98), measured against the reference browser
// on 8 December 2026:
//
//   composedPath() from a listener on the host of a *closed* shadow tree
//     Chromium: `div > body > html > document > window`
//     here:     `b > #shadow-root > div > body > html > document > window`
//   String(d.onclick) after setAttribute('onclick', '1')
//     Chromium: `function onclick(event) {\n1\n}`
//     here:     `function anonymous(event\n) {\n1\n}`
//   Object.getOwnPropertyNames(new Event('x'))
//     Chromium: `isTrusted` (an own accessor: enumerable, not
//               configurable, no setter)
//     here:     nothing
//
// The two controls are the same path asked from inside the closed tree
// (all of it, both engines) and from the host of an *open* tree (all of
// it, both engines): the filter takes out only what the current target
// cannot see.
TEST(composedpath_hides_a_closed_tree_and_events_name_their_parts) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <div id="host"></div>
        <div id="ohost"></div>
        <div id="d"></div>
        <script>
        window.__r = {};
        function fmt(n) {
            if (n === window) return 'window';
            if (n === document) return 'document';
            if (n.nodeType === 11) return '#shadow-root';
            if (n.nodeType === 1) return n.tagName.toLowerCase();
            return String(n);
        }
        var host = document.getElementById('host');
        var sr = host.attachShadow({mode: 'closed'});
        sr.innerHTML = '<b id="b">in</b>';
        var b = sr.querySelector('#b');
        host.addEventListener('probe1', function (ev) {
            window.__r.closedHost = ev.composedPath().map(fmt).join(' > ');
        });
        b.addEventListener('probe1', function (ev) {
            window.__r.closedInner = ev.composedPath().map(fmt).join(' > ');
        });
        b.dispatchEvent(new CustomEvent('probe1', {composed: true, bubbles: true}));

        var ohost = document.getElementById('ohost');
        var osr = ohost.attachShadow({mode: 'open'});
        osr.innerHTML = '<i id="i">in</i>';
        var oi = osr.querySelector('#i');
        ohost.addEventListener('probe2', function (ev) {
            window.__r.openHost = ev.composedPath().map(fmt).join(' > ');
        });
        oi.dispatchEvent(new CustomEvent('probe2', {composed: true, bubbles: true}));

        var d = document.getElementById('d');
        d.setAttribute('onclick', '1');
        window.__r.onclick = String(d.onclick);

        var e = new Event('x');
        window.__r.names = Object.getOwnPropertyNames(e).join(',');
        var desc = Object.getOwnPropertyDescriptor(e, 'isTrusted');
        window.__r.desc = desc
            ? JSON.stringify({enumerable: desc.enumerable, configurable: desc.configurable,
                              get: !!desc.get, set: !!desc.set})
            : 'null';
        window.__r.protoGet = typeof Object.getOwnPropertyDescriptor(Event.prototype, 'isTrusted');
        window.__r.value = String(e.isTrusted);
        </script>
        </body></html>)html");
    js.notify_document_loaded();

    auto ask = [&](const char* key) {
        return js.eval(std::string("window.__r.") + key).to_string();
    };

    // The row's first line: a listener on the host of a closed tree is
    // handed the path from the host outwards — the `<b>` and the shadow
    // root are not its to see.
    assert(ask("closedHost") == "div > body > html > document > window");
    // Controls: from inside the same closed tree everything is visible,
    // and an open tree shows all of itself to its host.
    assert(ask("closedInner") ==
           "b > #shadow-root > div > body > html > document > window");
    assert(ask("openHost") ==
           "i > #shadow-root > div > body > html > document > window");

    // The row's second line: the handler an attribute supplies is named
    // after the attribute, in the source String() reads back.
    assert(ask("onclick") == "function onclick(event) {\n1\n}");

    // The row's third line: `isTrusted` is an own accessor of every event
    // object — enumerable, not configurable, no setter — with the value
    // still false before any dispatch. Phase 1050 took the stale
    // `Event.prototype` getter out, so the prototype has no such name at all,
    // which is what the browser answers; the check failed on `function` until
    // then.
    assert(ask("names") == "isTrusted");
    assert(ask("desc") ==
           "{\"enumerable\":true,\"configurable\":false,\"get\":true,\"set\":false}");
    assert(ask("protoGet") == "undefined");
    assert(ask("value") == "false");
}
