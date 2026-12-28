function OUT(s) { console.log(s); }
// Independent HTML reflected Element? oracle; not a computed accessibility API.
function activeDescendant1511() {
  var result = [], attr = 'aria-activedescendant', prop = 'ariaActiveDescendantElement';
  function line(q, v) { result.push(q + ' => ' + JSON.stringify(v)); }
  function attempt(f) { try { return f(); } catch (e) { return 'THROW:' + e.name; } }
  function make(tag, mark, parent) {
    var e = document.createElement(tag); e.setAttribute('data-mark', mark);
    if (parent) parent.appendChild(e); return e;
  }
  function name(e) { return e === null ? null : e === undefined ? 'undefined' : typeof e.getAttribute === 'function' ? e.getAttribute('data-mark') : 'not-element:' + typeof e; }
  function read(q, e) { line(q, [name(e[prop]), e.getAttribute(attr), e.hasOwnProperty(prop)]); }
  var box = make('div', 'box', document.body), source = make('div', 'source', box);
  var a = make('div', 'a', box), b = make('div', 'b', box); a.id = 'target'; b.id = 'other';
  var desc = Object.getOwnPropertyDescriptor(Element.prototype, prop);
  line('descriptor', desc ? [typeof desc.get, typeof desc.set, desc.enumerable, desc.configurable] : null);
  read('initial', source);
  ['target', 'other', 'missing', '', ' target', 'target ', 'target other', 'TARGET'].forEach(function(v) {
    source.setAttribute(attr, v); read('attribute ' + JSON.stringify(v), source);
  });
  source.setAttribute(attr, 'target'); b.id = 'target'; box.insertBefore(b, a); read('duplicate first', source);
  b.remove(); read('duplicate removed', source); box.appendChild(b); b.id = 'other';
  a.id = 'renamed'; read('target renamed', source); a.id = 'target'; read('target restored', source);
  source[prop] = a; read('explicit id target', source); a.id = ''; read('explicit no id', source);
  a.id = 'target'; source.setAttribute('title', 'kept'); read('unrelated attribute', source);
  var observers = new MutationObserver(function() {}); observers.observe(source, {attributes:true, attributeOldValue:true});
  source[prop] = b;
  line('property mutation', observers.takeRecords().map(function(r) { return [r.attributeName, r.oldValue, r.attributeNamespace]; }));
  read('explicit b', source);
  source.setAttribute(attr, ''); read('same empty write resets', source);
  source[prop] = b; source.setAttribute(attr, 'target'); read('attribute resets to a', source);
  source[prop] = b; source.getAttributeNode(attr).value = 'target'; read('Attr.value resets', source);
  source[prop] = b; source.attributes.getNamedItem(attr).nodeValue = 'target'; read('Attr.nodeValue resets', source);
  source[prop] = b; var replacement = document.createAttribute(attr); replacement.value = 'target'; source.setAttributeNode(replacement); read('setAttributeNode resets', source);
  source[prop] = b; source.removeAttribute(attr); read('remove resets', source);
  source[prop] = b; source.toggleAttribute(attr); read('toggle removes', source);
  source[prop] = b; source.setAttributeNS('urn:test', attr, 'target'); read('foreign namespace keeps explicit', source);
  source.removeAttributeNS('urn:test', attr); read('foreign removal keeps explicit', source);
  source[prop] = b; source.setAttributeNS(null, attr, 'target'); read('null namespace resets', source);
  source[prop] = b; source.removeAttributeNode(source.getAttributeNode(attr)); read('removeAttributeNode resets', source);
  source[prop] = b; source[prop] = null; read('null removes', source);
  source[prop] = b; source[prop] = undefined; read('undefined removes', source);
  [0, 1, '', 'target', {}, [], document, document.createTextNode('x'), Symbol('x')].forEach(function(v, i) {
    source[prop] = b; line('invalid ' + i, attempt(function() { source[prop] = v; return 'accepted'; })); read('after invalid ' + i, source);
  });
  if (desc) {
    line('getter brand', attempt(function() { return desc.get.call({}); }));
    line('setter brand', attempt(function() { desc.set.call({}, a); return 'accepted'; }));
  } else { line('getter brand', 'missing'); line('setter brand', 'missing'); }
  source[prop] = source; read('explicit self connected', source);
  var detached = make('div', 'detached'); detached.id = 'alone'; detached[prop] = detached; read('explicit self detached', detached);
  detached.setAttribute(attr, 'alone'); read('attribute self detached', detached);
  var child = make('div', 'child', detached); child.id = 'child'; detached[prop] = child; read('explicit descendant detached root', detached);
  child[prop] = detached; read('explicit detached ancestor', child);
  source[prop] = a; a.remove(); read('explicit target removed', source); box.appendChild(a); read('explicit target restored', source);
  var fragment = document.createDocumentFragment(); fragment.appendChild(source); fragment.appendChild(a); read('same fragment explicit', source);
  source.setAttribute(attr, 'target'); read('same fragment id', source); box.appendChild(source); box.appendChild(a);
  var host = make('div', 'host', box), shadow = host.attachShadow({mode:'closed'});
  var inner = make('div', 'inner', shadow), sibling = make('div', 'sibling', shadow); sibling.id = 'shadow-target';
  inner.setAttribute(attr, 'target'); read('shadow attribute cannot see outer', inner);
  inner[prop] = a; read('shadow explicit outer', inner);
  inner[prop] = host; read('shadow explicit host', inner);
  inner[prop] = sibling; read('shadow explicit sibling', inner);
  inner.setAttribute(attr, 'shadow-target'); read('shadow id sibling', inner);
  source[prop] = sibling; read('outer explicit shadow denied', source);
  source.setAttribute(attr, 'shadow-target'); read('outer id shadow denied', source);
  var host2 = make('div', 'host2', shadow), nested = host2.attachShadow({mode:'open'}), deep = make('div', 'deep', nested);
  deep[prop] = sibling; read('nested explicit ancestor scope', deep);
  inner[prop] = deep; read('inner explicit descendant scope denied', inner);
  var host3 = make('div', 'host3', box), shadow3 = host3.attachShadow({mode:'open'}), cousin = make('div', 'cousin', shadow3);
  inner[prop] = cousin; read('cousin scope denied', inner);
  inner[prop] = a; host.remove(); read('disconnected shadow loses outer', inner); box.appendChild(host); read('reconnected shadow restores outer', inner);
  var otherDoc = document.implementation.createHTMLDocument('other'), foreign = otherDoc.createElement('div'); foreign.setAttribute('data-mark', 'foreign'); otherDoc.body.appendChild(foreign);
  source[prop] = foreign; read('cross document denied', source); box.appendChild(foreign); read('adopt target restores', source);
  source[prop] = a; var clone = source.cloneNode(true); clone.setAttribute('data-mark', 'clone'); box.appendChild(clone); read('clone excludes explicit state', clone);
  source.setAttribute(attr, 'target'); var clone2 = source.cloneNode(true); box.appendChild(clone2); read('clone content id resolves', clone2);
  [['http://www.w3.org/2000/svg','svg'], ['http://www.w3.org/1998/Math/MathML','math'], ['urn:test','foreign'], [null,'none']].forEach(function(p) {
    var el = document.createElementNS(p[0], p[1]); box.appendChild(el); el[prop] = a; read('namespace explicit ' + p[1], el);
    el.setAttribute(attr, 'other'); read('namespace id ' + p[1], el);
  });
  var slotted = make('div', 'slotted', host3); slotted.id = 'slotted-target';
  var slot = make('slot', 'slot', shadow3);
  cousin.setAttribute(attr, 'slotted-target'); read('slot id uses ordinary tree', cousin);
  cousin[prop] = slotted; read('slot explicit outer scope', cousin);
  source[prop] = sibling; shadow.appendChild(source); read('source moved into target scope', source);
  box.appendChild(source); read('source moved out again', source);
  var xml = new DOMParser().parseFromString('<r><s data-mark="xml-source" aria-activedescendant="x"/><t id="x" data-mark="xml-target"/></r>', 'application/xml');
  var xs = xml.documentElement.children[0], xt = xml.documentElement.children[1];
  read('XML id reference', xs); xs[prop] = xt; read('XML explicit reference', xs);
  xs.setAttributeNS('urn:test', 'q:aria-activedescendant', 'foreign'); read('XML foreign attribute preserves', xs);
  xs.setAttribute(attr, 'x'); read('XML ordinary attribute resets', xs);
  var ceRecords = [];
  class ActiveRef1511 extends HTMLElement {
    static get observedAttributes() { return [attr]; }
    attributeChangedCallback(n, old, value) { ceRecords.push([old, value, name(this[prop])]); }
  }
  customElements.define('active-ref-1511', ActiveRef1511);
  var ce = make('active-ref-1511', 'ce', box); ce[prop] = a; read('custom element explicit', ce);
  ce[prop] = b; ce[prop] = null; line('custom reactions', ceRecords);
  observers.disconnect();
  return result;
}
activeDescendant1511().forEach(OUT);
