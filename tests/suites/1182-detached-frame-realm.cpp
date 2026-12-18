// Phase 1182, finding 1182: a removed frame's retained document and elements
// keep their accessors, and the retained window keeps its own. On `main`,
// `iframe.remove()` erased the child realm the moment the element left the
// tree: `fd.defaultView`, `fd.location` and both `getSelection` doors died,
// a kept `getComputedStyle` made in the frame's realm stopped answering, and
// a saved constructor, closure or timer schedule could no longer run. The
// browser keeps the realm of a removed frame alive until its document is
// really gone, and every line below is Chromium 158's, line for line: the
// same script printed them through `tools/watch/chrome.sh` and through
// `build/litebird`, and the two outputs agreed before this suite was written
// (the `kept`, `reinsert`, `styles`, `nested` and `measure` sections are the
// landing probes `1111-windowless`, `1111-child-realm`, `1154-removed-frame`,
// `1182-frame-matrix`, `1182-frame-more`, `1182-frame-history` and `1182-frame-sel`; the
// `navigate` section is the `1182-navigate` probe, which all three engines
// answer the same).
//
// The suite holds only what the browser answers too. Three families are left
// out on purpose, each written down in finding 1182 with its control: the
// browser marks a removed frame's canvas 2D context context-lost (the row of
// phase 1111, controls in #1139 and #1154); the browser suppresses the
// listeners of a detached window, which DOM §2.10 does not; and the browser
// hides interface objects it has not been asked for yet (`fw.Event`,
// `fw.Node`), while a constructor saved before the removal keeps working in
// both. `document.open` and `document.write` on the retained document are
// also left out: both are wrong on a live document on `main` already, so
// their detached answers are main's own and not this phase's.
//
// On `main` this suite is red at the first `kept` accessor, and green with
// this source.
TEST(a_detached_frame_realm_keeps_its_accessors) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body><div id="host"></div><script>
window.__r = { lines: [] };
function OUT(s) { window.__r.lines.push(s); }
(function () {
  function ask(k, f) { try { OUT(k + ' => ' + String(f())); } catch (e) { OUT(k + ' => throw ' + e.name); } }

  // kept: the document, window and element a page holds after `f.remove()`.
  var f = document.createElement('iframe');
  document.body.appendChild(f);
  var fd = f.contentDocument, fw = f.contentWindow;
  var fe = fd.createElement('div');
  fe.setAttribute('data-k', 'v');
  fd.body.appendChild(fe);
  var savedDE = fw.DOMException;
  var savedClosure = fw.eval('function cl(){return "closure-ok";} cl');
  var savedSetTimeout = fw.setTimeout;
  var hist = fw.history;
  fw.getSelection();
  f.remove();

  ask('kept f.contentDocument', function () { return f.contentDocument === null ? 'null' : 'other'; });
  ask('kept f.contentWindow', function () { return f.contentWindow === null ? 'null' : 'other'; });
  ask('kept fd.defaultView', function () { return fd.defaultView === null ? 'null' : 'other'; });
  ask('kept fd.location', function () { return fd.location === null ? 'null' : 'other'; });
  ask('kept fd.body tag', function () { return fd.body.tagName; });
  ask('kept fd.head tag', function () { return fd.head.tagName; });
  ask('kept fd.documentElement tag', function () { return fd.documentElement.tagName; });
  ask('kept fd.URL', function () { return fd.URL; });
  ask('kept fd.hasFocus', function () { return fd.hasFocus(); });
  ask('kept fd.hidden', function () { return fd.hidden; });
  ask('kept fd.visibilityState', function () { return fd.visibilityState; });
  ask('kept fd.getElementById', function () { return fd.getElementById('host') === undefined ? 'no' : 'yes'; });
  ask('kept fd.querySelector', function () { return fd.querySelector('div') === fe; });
  ask('kept fd.createElement owner', function () { return fd.createElement('span').ownerDocument === fd; });
  ask('kept fe.ownerDocument === fd', function () { return fe.ownerDocument === fd; });
  ask('kept fe.isConnected', function () { return fe.isConnected; });
  ask('kept fe.getAttribute', function () { return fe.getAttribute('data-k'); });
  ask('kept fe.tagName', function () { return fe.tagName; });
  ask('kept fd.getSelection', function () { return fd.getSelection() === null ? 'null' : 'other'; });
  ask('kept fw.getSelection', function () { return fw.getSelection() === null ? 'null' : 'other'; });
  ask('kept fw.closed', function () { return fw.closed; });
  ask('kept fw.window === fw', function () { return fw.window === fw; });
  ask('kept fw.self === fw', function () { return fw.self === fw; });
  ask('kept fw.frames === fw', function () { return fw.frames === fw; });
  ask('kept fw.parent', function () { return fw.parent === null ? 'null' : 'other'; });
  ask('kept fw.top', function () { return fw.top === null ? 'null' : 'other'; });
  ask('kept fw.frameElement', function () { return fw.frameElement === null ? 'null' : 'other'; });
  ask('kept fw.length', function () { return fw.length; });
  ask('kept fw.document === fd', function () { return fw.document === fd; });
  ask('kept fw.location href', function () { return fw.location.href; });
  ask('kept fw.navigator ok', function () { return !!fw.navigator; });
  ask('kept saved constructor name', function () { var e = new savedDE('m', 'InvalidStateError'); return e.name; });
  ask('kept saved closure', function () { return savedClosure(); });
  ask('kept fw.eval', function () { return fw.eval('2+3'); });
  ask('kept fw.Object type', function () { return typeof fw.Object; });
  ask('kept fw.Array type', function () { return typeof fw.Array; });
  ask('kept savedSetTimeout type', function () { return typeof savedSetTimeout; });
  ask('kept fw.console.log type', function () { return typeof fw.console.log; });
  ask('kept fw.setTimeout type', function () { return typeof fw.setTimeout; });
  ask('kept fw.setTimeout after', function () { savedSetTimeout(function () {}, 0); fw.setTimeout(function () {}, 0); return 'no throw'; });
  ask('kept fw.postMessage', function () { fw.postMessage('x', '*'); return 'no throw'; });
  ask('kept fw.history.length', function () { return hist.length; });
  ask('kept fw.history.state', function () { return hist.state; });
  ask('kept fw.history.scrollRestoration', function () { return hist.scrollRestoration; });
  ask('kept fw.history.pushState', function () { hist.pushState(null, '', '?x'); return 'ok'; });
  ask('kept fw.history.replaceState', function () { hist.replaceState(null, '', '?y'); return 'ok'; });
  ask('kept fw.history.back', function () { hist.back(); return 'ok'; });

  // reinsert: putting the element back makes a fresh realm, and the kept one
  // answers as the kept thing it is.
  var ofw = fw, ofd = fd, ofe = fe;
  document.body.appendChild(f);
  var fw2 = f.contentWindow, fd2 = f.contentDocument;
  ask('reinsert new window', function () { return fw2 !== ofw; });
  ask('reinsert new doc', function () { return fd2 !== ofd; });
  ask('reinsert old fw.closed still true', function () { return ofw.closed; });
  ask('reinsert old fw.parent still null', function () { return ofw.parent === null ? 'null' : 'other'; });
  ask('reinsert old fw.top still null', function () { return ofw.top === null ? 'null' : 'other'; });
  ask('reinsert old fw.frameElement still null', function () { return ofw.frameElement === null ? 'null' : 'other'; });
  ask('reinsert old fd.defaultView still null', function () { return ofd.defaultView === null ? 'null' : 'other'; });
  ask('reinsert old fe.ownerDocument === fd', function () { return ofe.ownerDocument === ofd; });
  ask('reinsert new fw2.closed', function () { return fw2.closed; });
  ask('reinsert new fw2.parent === window', function () { return fw2.parent === window; });
  ask('reinsert new fw2.frameElement === f', function () { return fw2.frameElement === f; });
  ask('reinsert new fd2.defaultView === fw2', function () { return fd2.defaultView === fw2; });
  ask('reinsert fw2.length', function () { return fw2.length; });
  ask('reinsert page frames', function () { return document.querySelectorAll('iframe').length; });

  // styles: a computed style made in the frame's realm answers through both
  // doors, empty while the element is detached and live once it is adopted.
  var g = document.createElement('iframe');
  document.body.appendChild(g);
  var gd = g.contentDocument, gw = g.contentWindow;
  var gel = gd.createElement('div');
  gel.style.color = 'rgb(11,22,33)';
  gel.style.marginLeft = '13px';
  gd.body.appendChild(gel);
  var childStyle = gw.getComputedStyle(gel);
  var parentStyle = getComputedStyle(gel);
  g.remove();
  ask('styles child removed color', function () { return childStyle.color; });
  ask('styles child removed lengthZero', function () { return childStyle.length === 0; });
  ask('styles child removed getPropertyValue', function () { return childStyle.getPropertyValue('color'); });
  ask('styles parent removed color', function () { return parentStyle.color; });
  ask('styles parent removed lengthZero', function () { return parentStyle.length === 0; });
  ask('styles parent removed getPropertyValue', function () { return parentStyle.getPropertyValue('color'); });
  document.body.appendChild(gel);
  ask('styles child adopted color', function () { return childStyle.color; });
  ask('styles child adopted lengthZero', function () { return childStyle.length === 0; });
  ask('styles child adopted getPropertyValue', function () { return childStyle.getPropertyValue('color'); });
  ask('styles parent adopted color', function () { return parentStyle.color; });
  ask('styles parent adopted lengthZero', function () { return parentStyle.length === 0; });
  ask('styles parent adopted getPropertyValue', function () { return parentStyle.getPropertyValue('color'); });
  g.remove();

  // nested: removing the outer frame detaches the inner one recursively, and
  // every accessor the inner page kept answers like a detached one.
  var h = document.createElement('iframe');
  document.body.appendChild(h);
  var hd = h.contentDocument, hw = h.contentWindow;
  var inner = hd.createElement('iframe');
  hd.body.appendChild(inner);
  var id = inner.contentDocument, iw = inner.contentWindow;
  var iel = id.createElement('p');
  id.body.appendChild(iel);
  ask('nested before outerWin.length', function () { return hw.length; });
  ask('nested before innerWin.top === window', function () { return iw.top === window; });
  h.remove();
  ask('nested after inner.isConnected', function () { return inner.isConnected; });
  ask('nested after inner.contentWindow', function () { return inner.contentWindow === null ? 'null' : 'other'; });
  ask('nested after inner.contentDocument', function () { return inner.contentDocument === null ? 'null' : 'other'; });
  ask('nested after outerWin.length', function () { return hw.length; });
  ask('nested after innerDoc.defaultView', function () { return id.defaultView === null ? 'null' : 'other'; });
  ask('nested after innerDoc.location', function () { return id.location === null ? 'null' : 'other'; });
  ask('nested after innerDoc.body tag', function () { return id.body.tagName; });
  ask('nested after innerEl.ownerDocument === innerDoc', function () { return iel.ownerDocument === id; });
  ask('nested after innerWin.closed', function () { return iw.closed; });
  ask('nested after innerWin.parent', function () { return iw.parent === null ? 'null' : 'other'; });
  ask('nested after innerWin.top', function () { return iw.top === null ? 'null' : 'other'; });
  ask('nested after innerWin.frameElement', function () { return iw.frameElement === null ? 'null' : 'other'; });
  ask('nested after innerWin.document === innerDoc', function () { return iw.document === id; });

  // navigate: a navigation to the address the frame is already at keeps the
  // document, its view and the window (the `1182-navigate` probe, all three
  // engines agreeing); a navigation that really replaces the document
  // (`srcdoc`) detaches the old one instead, which the in-process suite
  // cannot wait for and the landing probe holds.
  var n = document.createElement('iframe');
  document.body.appendChild(n);
  var nd = n.contentDocument, nw = n.contentWindow;
  var nel = nd.createElement('em');
  nd.body.appendChild(nel);
  n.src = 'about:blank';
  ask('navigate initDoc.defaultView kept', function () { return nd.defaultView === null ? 'null' : 'kept'; });
  ask('navigate initDoc.location kept', function () { return nd.location === null ? 'null' : 'kept'; });
  ask('navigate initEl.ownerDocument === initDoc', function () { return nel.ownerDocument === nd; });
  ask('navigate nw kept', function () { return n.contentWindow === nw; });
  ask('navigate doc not replaced', function () { return n.contentDocument === nd; });
  ask('navigate nw.document is contentDocument', function () { return nw.document === n.contentDocument; });
  ask('navigate nw.closed', function () { return nw.closed; });
  ask('navigate nw.length', function () { return nw.length; });

  // many: frames made and removed in a row each keep their realm, and the
  // page's own frame count comes back.
  var made = [], madeDocs = [];
  for (var i = 0; i < 20; i++) {
    var m = document.createElement('iframe');
    document.body.appendChild(m);
    made.push(m.contentWindow);
    madeDocs.push(m.contentDocument);
    m.remove();
  }
  var ok = true;
  for (var i = 0; i < 20; i++) { ok = ok && made[i].closed && madeDocs[i].defaultView === null && made[i].eval('1+1') === 2; }
  ask('many removed windows answer', function () { return ok; });
  ask('many page frames', function () { return document.querySelectorAll('iframe').length; });
  ask('many window.length', function () { return window.length; });

  // measure: a canvas context of the retained document keeps its interface
  // operation (the measure control of the landing row, phases 1139 and 1154).
  var c = document.createElement('iframe');
  document.body.appendChild(c);
  var cx = c.contentDocument.createElement('canvas').getContext('2d');
  c.remove();
  ask('measure removed measureText type', function () { return typeof cx.measureText('x'); });
  ask('measure removed measureText width is a number', function () { return typeof cx.measureText('x').width; });
  ask('measure end', function () { return 'reached'; });
})();
</script></body></html>)html");
    js.notify_document_loaded();

  // The two frames this suite left in the page are `f`, put back under
  // `reinsert`, and `n`, whose navigation kept it; the page answers them both.
    assert(js.eval("window.__r.lines.join('|')").to_string() ==
        "kept f.contentDocument => null|"
        "kept f.contentWindow => null|"
        "kept fd.defaultView => null|"
        "kept fd.location => null|"
        "kept fd.body tag => BODY|"
        "kept fd.head tag => HEAD|"
        "kept fd.documentElement tag => HTML|"
        "kept fd.URL => about:blank|"
        "kept fd.hasFocus => false|"
        "kept fd.hidden => true|"
        "kept fd.visibilityState => hidden|"
        "kept fd.getElementById => yes|"
        "kept fd.querySelector => true|"
        "kept fd.createElement owner => true|"
        "kept fe.ownerDocument === fd => true|"
        "kept fe.isConnected => true|"
        "kept fe.getAttribute => v|"
        "kept fe.tagName => DIV|"
        "kept fd.getSelection => null|"
        "kept fw.getSelection => null|"
        "kept fw.closed => true|"
        "kept fw.window === fw => true|"
        "kept fw.self === fw => true|"
        "kept fw.frames === fw => true|"
        "kept fw.parent => null|"
        "kept fw.top => null|"
        "kept fw.frameElement => null|"
        "kept fw.length => 0|"
        "kept fw.document === fd => true|"
        "kept fw.location href => about:blank|"
        "kept fw.navigator ok => true|"
        "kept saved constructor name => InvalidStateError|"
        "kept saved closure => closure-ok|"
        "kept fw.eval => 5|"
        "kept fw.Object type => function|"
        "kept fw.Array type => function|"
        "kept savedSetTimeout type => function|"
        "kept fw.console.log type => function|"
        "kept fw.setTimeout type => function|"
        "kept fw.setTimeout after => no throw|"
        "kept fw.postMessage => no throw|"
        "kept fw.history.length => throw SecurityError|"
        "kept fw.history.state => throw SecurityError|"
        "kept fw.history.scrollRestoration => throw SecurityError|"
        "kept fw.history.pushState => throw SecurityError|"
        "kept fw.history.replaceState => throw SecurityError|"
        "kept fw.history.back => throw SecurityError|"
        "reinsert new window => true|"
        "reinsert new doc => true|"
        "reinsert old fw.closed still true => true|"
        "reinsert old fw.parent still null => null|"
        "reinsert old fw.top still null => null|"
        "reinsert old fw.frameElement still null => null|"
        "reinsert old fd.defaultView still null => null|"
        "reinsert old fe.ownerDocument === fd => true|"
        "reinsert new fw2.closed => false|"
        "reinsert new fw2.parent === window => true|"
        "reinsert new fw2.frameElement === f => true|"
        "reinsert new fd2.defaultView === fw2 => true|"
        "reinsert fw2.length => 0|"
        "reinsert page frames => 1|"
        "styles child removed color => |"
        "styles child removed lengthZero => true|"
        "styles child removed getPropertyValue => |"
        "styles parent removed color => |"
        "styles parent removed lengthZero => true|"
        "styles parent removed getPropertyValue => |"
        "styles child adopted color => rgb(11, 22, 33)|"
        "styles child adopted lengthZero => false|"
        "styles child adopted getPropertyValue => rgb(11, 22, 33)|"
        "styles parent adopted color => rgb(11, 22, 33)|"
        "styles parent adopted lengthZero => false|"
        "styles parent adopted getPropertyValue => rgb(11, 22, 33)|"
        "nested before outerWin.length => 1|"
        "nested before innerWin.top === window => true|"
        "nested after inner.isConnected => true|"
        "nested after inner.contentWindow => null|"
        "nested after inner.contentDocument => null|"
        "nested after outerWin.length => 0|"
        "nested after innerDoc.defaultView => null|"
        "nested after innerDoc.location => null|"
        "nested after innerDoc.body tag => BODY|"
        "nested after innerEl.ownerDocument === innerDoc => true|"
        "nested after innerWin.closed => true|"
        "nested after innerWin.parent => null|"
        "nested after innerWin.top => null|"
        "nested after innerWin.frameElement => null|"
        "nested after innerWin.document === innerDoc => true|"
        "navigate initDoc.defaultView kept => kept|"
        "navigate initDoc.location kept => kept|"
        "navigate initEl.ownerDocument === initDoc => true|"
        "navigate nw kept => true|"
        "navigate doc not replaced => true|"
        "navigate nw.document is contentDocument => true|"
        "navigate nw.closed => false|"
        "navigate nw.length => 0|"
        "many removed windows answer => true|"
        "many page frames => 2|"
        "many window.length => 2|"
        "measure removed measureText type => object|"
        "measure removed measureText width is a number => number|"
        "measure end => reached");

    // The lines that mattered: after `iframe.remove()` the document a page
    // kept still has a view-less identity (its own URL, visibility and tree),
    // the window a page kept still answers as a window that is closed to its
    // parent and alive to its own closures, history is the one thing that
    // refuses, and a fresh realm is made only when the element really comes
    // back or the frame navigates.
}
