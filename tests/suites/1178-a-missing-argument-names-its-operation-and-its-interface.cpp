// Phase 1178, finding 1178: the sentences a page catches are the browser's.
// A missing argument names its operation and the interface that has it
// (`Failed to execute 'initMessageEvent' on 'MessageEvent': 1 argument
// required, but only 0 present.`), a constructor says `Failed to construct
// 'File': …`, and a brand check says the two words `Illegal invocation` and
// nothing more — measured on Chromium 158. And the `ports` of the event a
// worker dispatches is the same frozen array every other MessageEvent's is
// (the row's item at `Worker.cpp` of task 1076).
TEST(a_missing_argument_names_its_operation_and_its_interface) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><head><style id="s">a{}</style></head><body>
        <script>
        window.__r = { lines: [] };
function OUT(s) { window.__r.lines.push(s); }
(function () {
  function t(label, f) { try { f(); OUT(label + ' => NO THROW'); } catch (e) { OUT(label + ' => ' + e.name + ' | ' + e.message); } }
  t('initMessageEvent: no arguments', function () { new MessageEvent('m').initMessageEvent(); });
  t('addEventListener: one of two', function () { document.addEventListener('x'); });
  t('Document.querySelectorAll: none', function () { document.querySelectorAll(); });
  t('Element.querySelectorAll: none', function () { document.body.querySelectorAll(); });
  t('DocumentFragment.querySelectorAll: none', function () { document.createDocumentFragment().querySelectorAll(); });
  t('HTMLTextAreaElement.setCustomValidity: none', function () { document.createElement('textarea').setCustomValidity(); });
  t('HTMLInputElement.setSelectionRange: none', function () { document.createElement('input').setSelectionRange(); });
  t('Window.atob: none', function () { atob(); });
  t('CanvasRenderingContext2D.createPattern: none', function () { document.createElement('canvas').getContext('2d').createPattern(); });
  t('CSSStyleSheet.insertRule: none', function () { document.getElementById('s').sheet.insertRule(); });
  t('File: no arguments', function () { new File(); });
  t('MutationObserver: no arguments', function () { new MutationObserver(); });
  t('Illegal invocation: a method of another interface', function () { MessageEvent.prototype.initMessageEvent.call({}, 'a', false, '', '', '', '', null, []); });
  t('Illegal invocation: a query of a plain object', function () { document.querySelectorAll.call({}, 'x'); });
})();
        </script>
        </body></html>)html");
    js.notify_document_loaded();
    auto ask = [&](const char* expression) {
        return js.eval(std::string("window.__r.") + expression).to_string();
    };

    assert(ask("lines.join('|')") ==
           "initMessageEvent: no arguments => TypeError | Failed to execute 'initMessageEvent' on 'MessageEvent': 1 argument required, but only 0 present.|"
           "addEventListener: one of two => TypeError | Failed to execute 'addEventListener' on 'EventTarget': 2 arguments required, but only 1 present.|"
           "Document.querySelectorAll: none => TypeError | Failed to execute 'querySelectorAll' on 'Document': 1 argument required, but only 0 present.|"
           "Element.querySelectorAll: none => TypeError | Failed to execute 'querySelectorAll' on 'Element': 1 argument required, but only 0 present.|"
           "DocumentFragment.querySelectorAll: none => TypeError | Failed to execute 'querySelectorAll' on 'DocumentFragment': 1 argument required, but only 0 present.|"
           "HTMLTextAreaElement.setCustomValidity: none => TypeError | Failed to execute 'setCustomValidity' on 'HTMLTextAreaElement': 1 argument required, but only 0 present.|"
           "HTMLInputElement.setSelectionRange: none => TypeError | Failed to execute 'setSelectionRange' on 'HTMLInputElement': 2 arguments required, but only 0 present.|"
           "Window.atob: none => TypeError | Failed to execute 'atob' on 'Window': 1 argument required, but only 0 present.|"
           "CanvasRenderingContext2D.createPattern: none => TypeError | Failed to execute 'createPattern' on 'CanvasRenderingContext2D': 2 arguments required, but only 0 present.|"
           "CSSStyleSheet.insertRule: none => TypeError | Failed to execute 'insertRule' on 'CSSStyleSheet': 1 argument required, but only 0 present.|"
           "File: no arguments => TypeError | Failed to construct 'File': 2 arguments required, but only 0 present.|"
           "MutationObserver: no arguments => TypeError | Failed to construct 'MutationObserver': 1 argument required, but only 0 present.|"
           "Illegal invocation: a method of another interface => TypeError | Illegal invocation|"
           "Illegal invocation: a query of a plain object => TypeError | Illegal invocation");

    // The event a worker dispatches: the eleven readings of a frozen
    // `ports`, the same line as `the ports of a new MessageEvent` in the
    // suite of Phase 1076. A worker runs on an agent of its own (the
    // pattern of the suite of Phase 1001).
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs = worker_page.js;
        wjs.eval(R"JS(
            var src = "postMessage('x');";
            var ownerReply = '', ownerError = '';
            var ownerWorker = new Worker('data:text/javascript,' + encodeURIComponent(src));
            ownerWorker.onmessage = function (e) {
              var out = [];
              function j(v) { return v === undefined ? 'undefined' : v === null ? 'null' : String(v); }
              function t(name, f) { try { out.push(name + ' ' + j(f())); } catch (x) { out.push(name + ' threw ' + x.name); } }
              t('isFrozen', function () { return Object.isFrozen(e.ports); });
              t('isSealed', function () { return Object.isSealed(e.ports); });
              t('isExtensible', function () { return Object.isExtensible(e.ports); });
              t('sameObject', function () { return e.ports === e.ports; });
              t('ownNames', function () { return Object.getOwnPropertyNames(e.ports).join(','); });
              t('length', function () { var d = Object.getOwnPropertyDescriptor(e.ports, 'length'); return d.writable + ' ' + d.configurable + ' ' + d.enumerable; });
              t('push', function () { return e.ports.push(1); });
              t('index write', function () { 'use strict'; e.ports[0] = 7; return 'no throw'; });
              t('length write', function () { 'use strict'; e.ports.length = 5; return 'no throw'; });
              t('defineProperty', function () { Object.defineProperty(e.ports, 'x', { value: 1 }); return 'no throw'; });
              t('after', function () { return e.ports.length + ' ' + j(e.ports[0]); });
              ownerReply = out.join(' | ');
            };
            ownerWorker.onerror = function (e) { ownerError = String(e.message); };
        )JS");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (std::chrono::steady_clock::now() < deadline &&
               wjs.eval("ownerReply === '' && ownerError === ''").is_truthy()) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        assert(wjs.eval("ownerError").to_string().empty());
        assert(wjs.eval("ownerReply").to_string() ==
               "isFrozen true | isSealed true | isExtensible false | sameObject true | ownNames length | "
               "length false false false | push threw TypeError | index write threw TypeError | "
               "length write threw TypeError | defineProperty threw TypeError | after 0 undefined");
        wjs.eval("ownerWorker.terminate(); ownerWorker=null;");
        WorkerObject::shutdown_all_workers();
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    }
    Heap::join_agent(previous_agent);
}
