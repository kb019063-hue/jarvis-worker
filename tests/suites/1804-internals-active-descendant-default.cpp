// Phase 1804, finding 1804: independent Chromium 158 snapshots of the
// typed Internals default, plus native weak-reference / collector invariants.
// Scope-policy differences from HTML are documented in this phase's write-up.
TEST(element_internals_keeps_its_own_active_descendant_default) {
    TestPage page;
    page.load(R"HTML(<!doctype html><meta charset="utf-8"><title>ElementInternals active-descendant defaults</title><body></body>
)HTML");
    const std::string actual = page.js.eval(R"JS(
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
defaults1804().join('\n');
)JS").to_string();
    const std::string expected = R"EXPECTED(descriptor => ["function","function",true,true]
accessor metadata => ["get ariaActiveDescendantElement",0,"set ariaActiveDescendantElement",1]
initial => [null,null,null,false]
host content is not a default => [null,"a1804","a",false]
explicit default independent of host content => ["b","a1804","a",false]
default setter mutation records => []
stable identity => true
default target renamed => ["b","a1804","a",false]
default target without ID => ["b","a1804","a",false]
host content replacement preserves default => ["b","missing1804",null,false]
host removal preserves default => ["b",null,null,false]
host explicit independent of default => ["b","","a",false]
default overwritten => ["a","","a",false]
null clears only default => [null,"","a",false]
undefined clears only default => [null,"","a",false]
invalid setter 0 => "THROW:TypeError"
invalid setter preserves default 0 => true
invalid setter 1 => "THROW:TypeError"
invalid setter preserves default 1 => true
invalid setter 2 => "THROW:TypeError"
invalid setter preserves default 2 => true
invalid setter 3 => "THROW:TypeError"
invalid setter preserves default 3 => true
invalid setter 4 => "THROW:TypeError"
invalid setter preserves default 4 => true
invalid setter 5 => "THROW:TypeError"
invalid setter preserves default 5 => true
invalid setter 6 => "THROW:TypeError"
invalid setter preserves default 6 => true
invalid setter 7 => "THROW:TypeError"
invalid setter preserves default 7 => true
invalid setter 8 => "THROW:TypeError"
invalid setter preserves default 8 => true
invalid setter 9 => "THROW:TypeError"
invalid setter preserves default 9 => true
invalid setter 10 => "THROW:TypeError"
invalid setter preserves default 10 => true
invalid setter 11 => "THROW:TypeError"
invalid setter preserves default 11 => true
invalid setter 12 => "THROW:TypeError"
invalid setter preserves default 12 => true
invalid setter 13 => "THROW:TypeError"
invalid setter preserves default 13 => true
interface conversion does not coerce => 0
getter brand 0 => "THROW:TypeError"
setter brand 0 => "THROW:TypeError"
getter brand 1 => "THROW:TypeError"
setter brand 1 => "THROW:TypeError"
getter brand 2 => "THROW:TypeError"
setter brand 2 => "THROW:TypeError"
getter brand 3 => "THROW:TypeError"
setter brand 3 => "THROW:TypeError"
getter brand 4 => "THROW:TypeError"
setter brand 4 => "THROW:TypeError"
getter brand 5 => "THROW:TypeError"
setter brand 5 => "THROW:TypeError"
getter brand 6 => "THROW:TypeError"
setter brand 6 => "THROW:TypeError"
setter no argument clears => null
borrowed accessor extra arguments => true
new internals starts null => true
two hosts do not alias => true
clone excludes default => true
own property shadows accessor only => ["expando",true]
deleting expando restores default => true
self connected => ["h","","a",false]
self detached => ["detached",null,null,false]
detached child => ["child",null,null,false]
detached host connected target => ["a",null,null,false]
connected host detached target => ["b","","a",false]
target reconnected => ["b","","a",false]
same fragment => ["b","",null,false]
different roots => ["b","",null,false]
roots reunited => ["b","","a",false]
foreign document target => ["foreign","","a",false]
adopt target into host document => ["foreign","","a",false]
adopt host away => ["foreign","",null,false]
adopt target to host => ["foreign","",null,false]
adopt both back => ["foreign","","a",false]
open own shadow child => ["open-inside",null,null,false]
open own shadow child removed => ["open-inside",null,null,false]
open own shadow child restored => ["open-inside",null,null,false]
open outer document target => ["a",null,null,false]
open other shadow child => ["open-inside","","a",false]
open same shadow scope target => ["open-sibling",null,null,false]
open enclosing shadow host => ["open-host",null,null,false]
open ancestor scope target => ["a",null,null,false]
open detached shadow host ancestor target => ["a",null,null,false]
open reconnected shadow host => ["a",null,null,false]
open shadow access preserved => true
closed own shadow child => ["closed-inside",null,null,false]
closed own shadow child removed => ["closed-inside",null,null,false]
closed own shadow child restored => ["closed-inside",null,null,false]
closed outer document target => ["a",null,null,false]
closed other shadow child => ["closed-inside","","a",false]
closed same shadow scope target => ["closed-sibling",null,null,false]
closed enclosing shadow host => ["closed-host",null,null,false]
closed ancestor scope target => ["a",null,null,false]
closed detached shadow host ancestor target => ["a",null,null,false]
closed reconnected shadow host => ["a",null,null,false]
closed shadow access preserved => true
SVG Element accepted => true
MathML Element accepted => true
XML Element accepted across documents => true
string defaults preserved => ["listbox","kept",true])EXPECTED";
    if (actual != expected) std::cerr << "internals active-descendant snapshots:\n" << actual << "\n";
    assert(actual == expected);

    // Reflection's explicitly assigned element is weak: internals must not
    // keep a detached target alive. It does keep its own host wrapper alive.
    auto& heap = Heap::default_heap();
    JsValue owner = page.js.eval("document.createElement('active-default-1804')");
    std::weak_ptr<Node> weak_owner = owner.object_val->dom_node;
    JsValue held = owner.get_property("attachInternals").call_with_this(owner, {});
    heap.register_root(&held);
    std::weak_ptr<Node> weak_target;
    {
        JsValue target = page.js.eval("document.createElement('div')");
        weak_target = target.object_val->dom_node;
        held.set_property("ariaActiveDescendantElement", target);
        assert(held.get_property("ariaActiveDescendantElement").object_val->dom_node == target.object_val->dom_node);
    }
    heap.collect_garbage();
    assert(weak_target.expired());
    assert(held.get_property("ariaActiveDescendantElement").is_nullish());
    assert(!weak_owner.expired());
    // A self-reference must not introduce a native ownership cycle. The
    // existing internals -> host trace remains live until the last JS root.
    held.set_property("ariaActiveDescendantElement", owner);
    owner = JsValue::make_undefined();
    heap.collect_garbage();
    assert(!weak_owner.expired());
    assert(held.get_property("ariaActiveDescendantElement").object_val->dom_node == weak_owner.lock());
    held = JsValue::make_undefined();
    heap.unregister_root(&held);
    heap.collect_garbage();
    assert(weak_owner.expired());
}
