// Phase 1511: Chromium 158 independently supplied these 95 snapshots.
TEST(element_reflects_its_active_descendant_reference) {
    TestPage page;
    page.load(R"HTML(<!doctype html><meta charset="utf-8"><title>Element active-descendant reference reflection</title><body></body>
)HTML");
    const std::string actual = page.js.eval(R"JS(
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
activeDescendant1511().join('\n');
)JS").to_string();
    const std::string expected = R"EXPECTED(descriptor => ["function","function",true,true]
initial => [null,null,false]
attribute "target" => ["a","target",false]
attribute "other" => ["b","other",false]
attribute "missing" => [null,"missing",false]
attribute "" => [null,"",false]
attribute " target" => [null," target",false]
attribute "target " => [null,"target ",false]
attribute "target other" => [null,"target other",false]
attribute "TARGET" => [null,"TARGET",false]
duplicate first => ["b","target",false]
duplicate removed => ["a","target",false]
target renamed => [null,"target",false]
target restored => ["a","target",false]
explicit id target => ["a","",false]
explicit no id => ["a","",false]
unrelated attribute => ["a","",false]
property mutation => [["aria-activedescendant","",null]]
explicit b => ["b","",false]
same empty write resets => [null,"",false]
attribute resets to a => ["a","target",false]
Attr.value resets => ["a","target",false]
Attr.nodeValue resets => ["a","target",false]
setAttributeNode resets => ["a","target",false]
remove resets => [null,null,false]
toggle removes => [null,null,false]
foreign namespace keeps explicit => ["b","",false]
foreign removal keeps explicit => ["b","",false]
null namespace resets => ["a","target",false]
removeAttributeNode resets => [null,null,false]
null removes => [null,null,false]
undefined removes => [null,null,false]
invalid 0 => "THROW:TypeError"
after invalid 0 => ["b","",false]
invalid 1 => "THROW:TypeError"
after invalid 1 => ["b","",false]
invalid 2 => "THROW:TypeError"
after invalid 2 => ["b","",false]
invalid 3 => "THROW:TypeError"
after invalid 3 => ["b","",false]
invalid 4 => "THROW:TypeError"
after invalid 4 => ["b","",false]
invalid 5 => "THROW:TypeError"
after invalid 5 => ["b","",false]
invalid 6 => "THROW:TypeError"
after invalid 6 => ["b","",false]
invalid 7 => "THROW:TypeError"
after invalid 7 => ["b","",false]
invalid 8 => "THROW:TypeError"
after invalid 8 => ["b","",false]
getter brand => "THROW:TypeError"
setter brand => "THROW:TypeError"
explicit self connected => ["source","",false]
explicit self detached => ["detached","",false]
attribute self detached => [null,"alone",false]
explicit descendant detached root => ["child","",false]
explicit detached ancestor => ["detached","",false]
explicit target removed => [null,"",false]
explicit target restored => ["a","",false]
same fragment explicit => ["a","",false]
same fragment id => ["a","target",false]
shadow attribute cannot see outer => [null,"target",false]
shadow explicit outer => ["a","",false]
shadow explicit host => ["host","",false]
shadow explicit sibling => ["sibling","",false]
shadow id sibling => ["sibling","shadow-target",false]
outer explicit shadow denied => [null,"",false]
outer id shadow denied => [null,"shadow-target",false]
nested explicit ancestor scope => ["sibling","",false]
inner explicit descendant scope denied => [null,"",false]
cousin scope denied => [null,"",false]
disconnected shadow loses outer => [null,"",false]
reconnected shadow restores outer => ["a","",false]
cross document denied => [null,"",false]
adopt target restores => ["foreign","",false]
clone excludes explicit state => [null,"",false]
clone content id resolves => ["a","target",false]
namespace explicit svg => ["a","",false]
namespace id svg => ["b","other",false]
namespace explicit math => ["a","",false]
namespace id math => ["b","other",false]
namespace explicit foreign => ["a","",false]
namespace id foreign => ["b","other",false]
namespace explicit none => ["a","",false]
namespace id none => ["b","other",false]
slot id uses ordinary tree => [null,"slotted-target",false]
slot explicit outer scope => ["slotted","",false]
source moved into target scope => ["sibling","",false]
source moved out again => [null,"",false]
XML id reference => ["xml-target","x",false]
XML explicit reference => ["xml-target","",false]
XML foreign attribute preserves => ["xml-target","",false]
XML ordinary attribute resets => ["xml-target","x",false]
custom element explicit => ["a","",false]
custom reactions => [[null,"","a"],["","","b"],["",null,null]])EXPECTED";
    if (actual != expected) std::cerr << "active descendant snapshots:\n" << actual << "\n";
    assert(actual == expected);

    // The association is weak, even while its source lives; a self-reference
    // must not make a native ownership cycle either.
    auto source = std::make_shared<Element>("div");
    std::weak_ptr<Element> weak_target;
    {
        auto target = std::make_shared<Element>("span");
        weak_target = target;
        source->set_aria_active_descendant_element(target);
    }
    assert(weak_target.expired());
    assert(!source->aria_active_descendant_element());
    std::weak_ptr<Element> weak_source;
    {
        auto self = std::make_shared<Element>("div");
        weak_source = self;
        self->set_aria_active_descendant_element(self);
        assert(self->aria_active_descendant_element() == self);
    }
    assert(weak_source.expired());
}
