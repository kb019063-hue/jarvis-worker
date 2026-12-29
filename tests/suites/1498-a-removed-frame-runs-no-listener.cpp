// Phase 1498, finding 1498: a removed frame's retained realm keeps its
// accessors (Phase 1182), but Chromium 158 runs no listener of the retained
// tree — a dispatch on its element, document or window fires nothing, where
// DOM §2.10 does not ask whether the target's ScriptState is alive. On the
// base this suite is red at `detached el,doc,win,cap`: the listeners still
// ran (2,2,2,2), because the retained realm is alive and dispatch asked
// nothing more. The browser's answers are the ones Phase 1182 measured
// (`1182-frame-detail`, Chromium 158: a dispatch on a removed frame's
// element or window runs nothing); the live-frame, parent and DOMParser
// lines below are the controls that must not move, and the DOMParser one is
// what keeps a windowless document's listeners alive while a detached
// frame's are suppressed.

TEST(a_removed_frame_runs_no_listener) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body><script>
window.__r = { lines: [] };
function OUT(s) { window.__r.lines.push(s); }
(function () {
  function ask(k, f) { try { OUT(k + ' => ' + String(f())); } catch (e) { OUT(k + ' => throw ' + e.name); } }

  var f = document.createElement('iframe');
  document.body.appendChild(f);
  var fd = f.contentDocument, fw = f.contentWindow;
  var fe = fd.createElement('div');
  fd.body.appendChild(fe);
  var n = {el: 0, doc: 0, win: 0, cap: 0, pwin: 0, pdoc: 0, parser: 0, inner: 0};
  fe.addEventListener('x', function () { n.el++; });
  fd.addEventListener('x', function () { n.doc++; });
  fw.addEventListener('x', function () { n.win++; });
  fw.addEventListener('x', function () { n.cap++; }, true);
  window.addEventListener('x', function () { n.pwin++; });
  document.addEventListener('x', function () { n.pdoc++; });

  // live: every listener of the frame's tree runs.
  fe.dispatchEvent(new fw.Event('x', {bubbles: true}));
  ask('live el,doc,win,cap', function () { return n.el + ',' + n.doc + ',' + n.win + ',' + n.cap; });

  // removed: the retained element, document and window answer their
  // accessors (Phase 1182) but run nothing.
  f.remove();
  var ev = new fw.Event('x', {bubbles: true});
  ask('detached dispatchEvent returns', function () { return fe.dispatchEvent(ev); });
  ask('detached el,doc,win,cap', function () { return n.el + ',' + n.doc + ',' + n.win + ',' + n.cap; });
  ask('detached ev.target === fe', function () { return ev.target === fe; });
  fd.dispatchEvent(new fw.Event('x'));
  ask('detached doc-dispatch doc', function () { return n.doc; });
  fw.dispatchEvent(new fw.Event('x'));
  ask('detached win-dispatch win,cap', function () { return n.win + ',' + n.cap; });

  // the parent's own listeners are untouched by the child's removal.
  window.dispatchEvent(new Event('x'));
  ask('parent window control', function () { return n.pwin; });
  document.dispatchEvent(new Event('x'));
  ask('parent doc control', function () { return n.pdoc; });

  // a windowless document is no detached frame: its listeners run.
  var pd = new DOMParser().parseFromString('<p id="q">hi</p>', 'text/html');
  var q = pd.getElementById('q');
  q.addEventListener('x', function () { n.parser++; });
  q.dispatchEvent(new Event('x'));
  ask('domparser control', function () { return n.parser; });

  // nested: removing the outer frame detaches the inner one recursively
  // (Phase 1182), and the inner retained tree is silent too.
  var h = document.createElement('iframe');
  document.body.appendChild(h);
  var hd = h.contentDocument;
  var inner = hd.createElement('iframe');
  hd.body.appendChild(inner);
  var id2 = inner.contentDocument, iw = inner.contentWindow;
  var iel = id2.createElement('p');
  id2.body.appendChild(iel);
  iel.addEventListener('x', function () { n.inner++; });
  iel.dispatchEvent(new iw.Event('x'));
  ask('nested live inner', function () { return n.inner; });
  h.remove();
  iel.dispatchEvent(new iw.Event('x'));
  ask('nested detached inner', function () { return n.inner; });
})();
</script></body></html>)html");
    js.notify_document_loaded();

    assert(js.eval("window.__r.lines.join('|')").to_string() ==
        "live el,doc,win,cap => 1,1,1,1|"
        "detached dispatchEvent returns => true|"
        "detached el,doc,win,cap => 1,1,1,1|"
        "detached ev.target === fe => true|"
        "detached doc-dispatch doc => 1|"
        "detached win-dispatch win,cap => 1,1|"
        "parent window control => 1|"
        "parent doc control => 1|"
        "domparser control => 1|"
        "nested live inner => 1|"
        "nested detached inner => 1");
}
