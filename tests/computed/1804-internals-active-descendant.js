function OUT(s) { console.log(s); }
function defaults1804() {
  var out = [], prop = 'ariaActiveDescendantElement', attr = 'aria-activedescendant';
  function line(q, v) { out.push(q + ' => ' + JSON.stringify(v)); }
  function attempt(f) { try { return f(); } catch (e) { return 'THROW:' + e.name; } }
  function node(tag, mark, parent, doc) {
    var e = (doc || document).createElement(tag); e.setAttribute('data-mark', mark);
    if (parent) parent.appendChild(e); return e;
  }
  function name(e) { return e === null ? null : e === undefined ? 'undefined' : e.getAttribute('data-mark'); }
  function read(q, internals, host) {
    line(q, [name(internals[prop]), host.getAttribute(attr), name(host[prop]), internals.hasOwnProperty(prop)]);
  }
  class Host1804 extends HTMLElement {}
  customElements.define('active-default-1804', Host1804);
  function host(mark, parent) { var e = new Host1804(); e.setAttribute('data-mark', mark); if (parent) parent.appendChild(e); return e; }
  var box = node('div', 'box', document.body), h = host('h', box), i = h.attachInternals();
  var a = node('div', 'a', box), b = node('div', 'b', box); a.id = 'a1804'; b.id = 'b1804';
  var desc = Object.getOwnPropertyDescriptor(ElementInternals.prototype, prop);
  line('descriptor', desc ? [typeof desc.get, typeof desc.set, desc.enumerable, desc.configurable] : null);
  line('accessor metadata', desc ? [desc.get.name, desc.get.length, desc.set.name, desc.set.length] : null);
  read('initial', i, h);
  h.setAttribute(attr, 'a1804'); read('host content is not a default', i, h);
  var observer = new MutationObserver(function() {}); observer.observe(h, {attributes:true, attributeOldValue:true});
  i[prop] = b; read('explicit default independent of host content', i, h);
  line('default setter mutation records', observer.takeRecords().map(function(r) { return [r.attributeName, r.oldValue]; }));
  line('stable identity', i[prop] === b && i[prop] === i[prop]);
  b.id = 'renamed1804'; read('default target renamed', i, h);
  b.id = ''; read('default target without ID', i, h);
  h.setAttribute(attr, 'missing1804'); read('host content replacement preserves default', i, h);
  h.removeAttribute(attr); read('host removal preserves default', i, h);
  h[prop] = a; read('host explicit independent of default', i, h);
  i[prop] = a; read('default overwritten', i, h);
  i[prop] = null; read('null clears only default', i, h);
  i[prop] = b; i[prop] = undefined; read('undefined clears only default', i, h);
  var converted = 0;
  var impostor = {valueOf:function() { converted++; return a; }, toString:function() { converted++; return 'a1804'; }};
  [0, 1, false, '', 'a1804', {}, [], document, document.createTextNode('x'), Symbol('x'), impostor, Object.create(Element.prototype), new Proxy(a, {}), Object.create(a)].forEach(function(v, n) {
    i[prop] = a;
    line('invalid setter ' + n, attempt(function() { i[prop] = v; return 'accepted'; }));
    line('invalid setter preserves default ' + n, i[prop] === a);
  });
  line('interface conversion does not coerce', converted);
  [null, {}, document, h, Object.create(ElementInternals.prototype), new Proxy(i, {}), Object.create(i)].forEach(function(v, n) {
    line('getter brand ' + n, attempt(function() { return desc ? name(desc.get.call(v)) : 'missing'; }));
    line('setter brand ' + n, attempt(function() { if (!desc) return 'missing'; desc.set.call(v, a); return 'accepted'; }));
  });
  line('setter no argument clears', attempt(function() { if (!desc) return 'missing'; desc.set.call(i); return name(i[prop]); }));
  i[prop] = a;
  line('borrowed accessor extra arguments', desc ? desc.get.call(i, b) === a : 'missing');
  var h2 = host('h2', box), i2 = h2.attachInternals();
  line('new internals starts null', i2[prop] === null);
  i2[prop] = b; line('two hosts do not alias', i[prop] === a && i2[prop] === b);
  var clone = h.cloneNode(true); box.appendChild(clone); var ci = clone.attachInternals();
  line('clone excludes default', ci[prop] === null);
  Object.defineProperty(i, prop, {value:'expando', configurable:true});
  line('own property shadows accessor only', [i[prop], desc ? desc.get.call(i) === a : 'missing']);
  delete i[prop]; line('deleting expando restores default', i[prop] === a);
  i[prop] = h; read('self connected', i, h);
  var detached = host('detached'), di = detached.attachInternals();
  di[prop] = detached; read('self detached', di, detached);
  var child = node('div', 'child', detached); di[prop] = child; read('detached child', di, detached);
  di[prop] = a; read('detached host connected target', di, detached);
  i[prop] = b; b.remove(); read('connected host detached target', i, h);
  box.appendChild(b); read('target reconnected', i, h);
  var f = document.createDocumentFragment(); f.appendChild(h); f.appendChild(b); read('same fragment', i, h);
  box.appendChild(b); read('different roots', i, h); box.appendChild(h); read('roots reunited', i, h);
  var foreignDoc = document.implementation.createHTMLDocument('foreign');
  var foreign = node('div', 'foreign', foreignDoc.body, foreignDoc); i[prop] = foreign; read('foreign document target', i, h);
  box.appendChild(foreign); read('adopt target into host document', i, h);
  foreignDoc.adoptNode(h); foreignDoc.body.appendChild(h); read('adopt host away', i, h);
  foreignDoc.body.appendChild(foreign); read('adopt target to host', i, h);
  box.appendChild(h); box.appendChild(foreign); read('adopt both back', i, h);
  ['open', 'closed'].forEach(function(mode) {
    var sh = host(mode + '-host', box), si = sh.attachInternals(), root = sh.attachShadow({mode:mode});
    var inside = node('div', mode + '-inside', root), sibling = node('div', mode + '-sibling', root);
    si[prop] = inside; read(mode + ' own shadow child', si, sh);
    inside.remove(); read(mode + ' own shadow child removed', si, sh); root.appendChild(inside);
    read(mode + ' own shadow child restored', si, sh);
    si[prop] = a; read(mode + ' outer document target', si, sh);
    i[prop] = inside; read(mode + ' other shadow child', i, h);
    var innerHost = host(mode + '-inner-host', root), ii = innerHost.attachInternals();
    ii[prop] = sibling; read(mode + ' same shadow scope target', ii, innerHost);
    ii[prop] = sh; read(mode + ' enclosing shadow host', ii, innerHost);
    ii[prop] = a; read(mode + ' ancestor scope target', ii, innerHost);
    sh.remove(); read(mode + ' detached shadow host ancestor target', ii, innerHost);
    box.appendChild(sh); read(mode + ' reconnected shadow host', ii, innerHost);
    si[prop] = inside; if (typeof gc === 'function') gc();
    line(mode + ' shadow access preserved', si.shadowRoot === root && sh.shadowRoot === (mode === 'open' ? root : null));
  });
  var svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg'); box.appendChild(svg);
  i[prop] = svg; line('SVG Element accepted', i[prop] === svg);
  var math = document.createElementNS('http://www.w3.org/1998/Math/MathML', 'math'); box.appendChild(math);
  i[prop] = math; line('MathML Element accepted', i[prop] === math);
  var xml = document.implementation.createDocument(null, 'xml-target', null).documentElement;
  i[prop] = xml; line('XML Element accepted across documents', i[prop] === xml);
  i[prop] = math; i.role = 'listbox'; i.ariaLabel = 'kept';
  line('string defaults preserved', [i.role, i.ariaLabel, i[prop] === math]);
  observer.disconnect(); box.remove(); return out;
}
defaults1804().forEach(OUT);
