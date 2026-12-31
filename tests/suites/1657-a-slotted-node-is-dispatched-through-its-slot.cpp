// Phase 1657, finding 1657: a light node assigned to a `<slot>` is dispatched
// along the tree it is distributed into, so the slot, the shadow tree's own
// ancestors and `#document-fragment` all hear the event and `composedPath()`
// reads `light>s1>inner>#document-fragment>host>...` where it read
// `light>host>...`; a non-composed event still leaves that tree, because the
// tree the target is in is the document's; a node whose slot is itself slotted
// walks both trees; a closed tree's nodes are hidden from `composedPath()` as
// any closed tree's are (finding 946); `document.activeElement` answers the host
// that owns the tree a focused node is in, and a shadow root's answers the host
// of an inner tree; and a `relatedTarget` that retargeting turns into the target
// ends the path at the last node inside the target's own tree. Every answer here
// is Chromium 158's, asked over the page and script of the phase (kept out of
// the tree).
TEST(a_slotted_node_is_dispatched_through_its_slot) {
    TestPage page;
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"></head><body>
<div id="host"><b id="light">l</b><span id="named" slot="x">n</span><i id="stray" slot="y">s</i></div>
<div id="outer"></div>
<div id="flata"><span id="flatb">b</span></div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
function name(n) { return n ? (n.id || n.nodeName) : String(n); }
var host = document.getElementById('host');
var sr = host.attachShadow({mode: 'open'});
sr.innerHTML = '<div id="inner"><slot id="s1"></slot><slot name="x" id="sx"></slot><div id="focusme" tabindex="0">f</div></div>';
var light = document.getElementById('light'), named = document.getElementById('named'), stray = document.getElementById('stray');
var inner = sr.getElementById('inner'), s1 = sr.getElementById('s1'), sx = sr.getElementById('sx');
light.setAttribute('tabindex', '0');
var heardLog = [];
[['doc', document], ['host', host], ['sr', sr], ['inner', inner], ['slot', s1], ['sx', sx]].forEach(function (p) {
  p[1].addEventListener('hh', function (e) { heardLog.push(p[0] + ':' + name(e.target)); }, true);
});
function pathOf(node, composed) {
  var out = [];
  function L(e) { out.push(e.composedPath().map(name).join('>')); }
  document.addEventListener('pp', L, true);
  node.dispatchEvent(new Event('pp', {bubbles: true, composed: composed}));
  document.removeEventListener('pp', L, true);
  return out.join('|');
}
function heard(node, composed) {
  heardLog = [];
  node.dispatchEvent(new Event('hh', {bubbles: true, composed: composed}));
  return heardLog.join(' ');
}
var rlog = [];
[['leaf', sr.getElementById('focusme')], ['inner', inner], ['sr', sr], ['host', host], ['doc', document]].forEach(function (p) {
  p[1].addEventListener('rr', function (e) {
    rlog.push(p[0] + '(t=' + name(e.target) + ',rel=' + name(e.relatedTarget) + ')');
  });
});
function related(kind) {
  var init = {bubbles: true, composed: true};
  var at = sr.getElementById('focusme');
  if (kind === 'leaf-inner') init.relatedTarget = inner;
  else if (kind === 'host-inner') { at = host; init.relatedTarget = inner; }
  else if (kind === 'leaf-light') init.relatedTarget = light;
  else if (kind === 'host-light') { at = host; init.relatedTarget = light; }
  else if (kind === 'host-null') at = host;
  else if (kind === 'inner-host') { at = inner; init.relatedTarget = host; }
  else if (kind === 'flat-same') { at = document.getElementById('flata'); init.relatedTarget = at; }
  rlog = [];
  at.dispatchEvent(new MouseEvent('rr', init));
  return rlog.join(' ');
}
var report_lines = [];
report_lines.push('light path composed: ' + pathOf(light, true));
report_lines.push('light path plain: ' + pathOf(light, false));
report_lines.push('named path composed: ' + pathOf(named, true));
report_lines.push('stray path composed: ' + pathOf(stray, true));
report_lines.push('inner path composed: ' + pathOf(inner, true));
report_lines.push('heard light composed: ' + heard(light, true));
report_lines.push('heard light plain: ' + heard(light, false));
report_lines.push('heard stray composed: ' + heard(stray, true));
var plainAtSr = [], plainAtHost = [];
sr.addEventListener('qq', function (e) { plainAtSr.push(e.composedPath().map(name).join('>')); }, true);
host.addEventListener('qq', function (e) { plainAtHost.push('host'); }, true);
inner.dispatchEvent(new Event('qq', {bubbles: true, composed: false}));
report_lines.push('plain inner at sr: ' + plainAtSr.join('|') + ' host: ' + plainAtHost.join('|'));
report_lines.push('assignedSlot: ' + name(light.assignedSlot) + ' ' + name(stray.assignedSlot) + ' ' + name(named.assignedSlot));
sr.getElementById('focusme').focus();
report_lines.push('focus in tree: doc=' + name(document.activeElement) + ' sr=' + name(sr.activeElement));
light.focus();
report_lines.push('focus light: doc=' + name(document.activeElement) + ' sr=' + name(sr.activeElement));
var inner2 = sr.getElementById('inner');
var sr2 = inner2.attachShadow({mode: 'open'});
sr2.innerHTML = '<p id="deep" tabindex="0">d</p>';
var deep = sr2.getElementById('deep');
deep.focus();
report_lines.push('focus deeper: doc=' + name(document.activeElement) + ' sr=' + name(sr.activeElement) + ' sr2=' + name(sr2.activeElement));
report_lines.push('deep path composed: ' + pathOf(deep, true));
report_lines.push('related leaf-inner: ' + related('leaf-inner'));
report_lines.push('related host-inner: ' + related('host-inner'));
report_lines.push('related leaf-light: ' + related('leaf-light'));
report_lines.push('related host-light: ' + related('host-light'));
report_lines.push('related host-null: ' + related('host-null'));
report_lines.push('related inner-host: ' + related('inner-host'));
report_lines.push('related leaf-null: ' + related('leaf-null'));
report_lines.push('flat same: ' + related('flat-same'));

var outer = document.getElementById('outer');
var osr = outer.attachShadow({mode: 'open'});
osr.innerHTML = '<div id="owrap"><slot name="a" id="osa"></slot></div>';
var nested_host = document.createElement('div');
nested_host.id = 'nested';
nested_host.setAttribute('slot', 'a');
outer.appendChild(nested_host);
var nsr = nested_host.attachShadow({mode: 'open'});
nsr.innerHTML = '<div id="nwrap"><slot id="ns"></slot></div>';
var deep = document.createElement('i');
deep.id = 'deep';
nested_host.appendChild(deep);
var nestedLog = [];
[['doc', document], ['outer', outer], ['osr', osr], ['osa', osr.getElementById('osa')], ['nested', nested_host], ['nsr', nsr], ['ns', nsr.getElementById('ns')]].forEach(function (p) {
  p[1].addEventListener('zz', function (e) { nestedLog.push(p[0] + ':' + name(e.target)); }, true);
});
deep.dispatchEvent(new Event('zz', {bubbles: true, composed: true}));
report_lines.push('nested slot heard: ' + nestedLog.join(' '));
var nestedPath = [];
document.addEventListener('z2', function (e) { nestedPath.push(e.composedPath().map(name).join('>')); }, true);
deep.dispatchEvent(new Event('z2', {bubbles: true, composed: true}));
report_lines.push('nested slot path: ' + nestedPath.join('|'));
report_lines.push('nested assigned: ' + name(deep.assignedSlot) + ' ' + name(nested_host.assignedSlot) + ' ' + name(nsr.getElementById('ns').assignedSlot));

var closed_host = document.createElement('div');
closed_host.id = 'chost';
document.body.appendChild(closed_host);
var csr = closed_host.attachShadow({mode: 'closed'});
csr.innerHTML = '<div id="cinner"><slot id="cs"></slot></div>';
var closed_light = document.createElement('b');
closed_light.id = 'clight';
closed_host.appendChild(closed_light);
var closedPath = [];
document.addEventListener('cc', function (e) {
  closedPath.push(e.composedPath().map(function (n) { return n === window ? 'Window' : name(n); }).join('>'));
}, true);
closed_light.dispatchEvent(new Event('cc', {bubbles: true, composed: true}));
report_lines.push('closed slotted path: ' + closedPath.join('|'));
report_lines.push('closed assignedSlot ' + String(closed_light.assignedSlot) + ' shadowRoot ' + String(closed_host.shadowRoot));
var reported = report_lines.join('\n');
    )JS");
    const std::string got = js.eval("reported").to_string();
    const std::string expected =
        "light path composed: light>s1>inner>#document-fragment>host>BODY>HTML>#document>\n"
        "light path plain: light>s1>inner>#document-fragment>host>BODY>HTML>#document>\n"
        "named path composed: named>sx>inner>#document-fragment>host>BODY>HTML>#document>\n"
        "stray path composed: stray>host>BODY>HTML>#document>\n"
        "inner path composed: inner>#document-fragment>host>BODY>HTML>#document>\n"
        "heard light composed: doc:light host:light sr:light inner:light slot:light\n"
        "heard light plain: doc:light host:light sr:light inner:light slot:light\n"
        "heard stray composed: doc:stray host:stray\n"
        "plain inner at sr: inner>#document-fragment host: \n"
        "assignedSlot: s1 null sx\n"
        "focus in tree: doc=host sr=focusme\n"
        "focus light: doc=light sr=null\n"
        "focus deeper: doc=host sr=inner sr2=deep\n"
        "deep path composed: deep>#document-fragment>inner>#document-fragment>host>BODY>HTML>#document>\n"
        "related leaf-inner: leaf(t=focusme,rel=inner) inner(t=focusme,rel=inner) sr(t=focusme,rel=inner)\n"
        "related host-inner: \n"
        "related leaf-light: leaf(t=focusme,rel=light) inner(t=focusme,rel=light) sr(t=focusme,rel=light) host(t=host,rel=light) doc(t=host,rel=light)\n"
        "related host-light: host(t=host,rel=light) doc(t=host,rel=light)\n"
        "related host-null: host(t=host,rel=null) doc(t=host,rel=null)\n"
        "related inner-host: inner(t=inner,rel=host) sr(t=inner,rel=host)\n"
        "related leaf-null: leaf(t=focusme,rel=null) inner(t=focusme,rel=null) sr(t=focusme,rel=null) host(t=host,rel=null) doc(t=host,rel=null)\n"
        "flat same: doc(t=flata,rel=flata)\n"
        "nested slot heard: doc:deep outer:deep osr:deep osa:deep nested:deep nsr:deep ns:deep\n"
        "nested slot path: deep>ns>nwrap>#document-fragment>nested>osa>owrap>#document-fragment>outer>BODY>HTML>#document>\n"
        "nested assigned: ns osa null\n"
        "closed slotted path: clight>chost>BODY>HTML>#document>Window\n"
        "closed assignedSlot null shadowRoot null";

    assert(got == expected);
}
