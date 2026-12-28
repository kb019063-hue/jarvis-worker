// Phase 1533: 130 independent Chromium 158 reference snapshots.
TEST(element_reflects_its_controls_as_a_frozen_array) {
    TestPage page;
    page.load(R"HTML(<!doctype html><meta charset="utf-8"><title>Element controls reference arrays</title><body></body>
)HTML");
    const std::string actual = page.js.eval(R"JS(
function controls1533() {
  var result = [], prop = 'ariaControlsElements', attr = 'aria-controls';
  function line(q, v) { result.push(q + ' => ' + JSON.stringify(v)); }
  function attempt(f) { try { return f(); } catch (e) { return 'THROW:' + e.name; } }
  function make(mark, parent, ns) {
    var el = ns === undefined ? document.createElement('div') : document.createElementNS(ns, 'x');
    el.setAttribute('data-mark', mark); if (parent) parent.appendChild(el); return el;
  }
  function name(e) { return e && typeof e.getAttribute === 'function' ? e.getAttribute('data-mark') : 'not-element:' + typeof e; }
  function names(value) { return value === null ? null : value === undefined ? 'undefined' : Array.isArray(value) ? value.map(name) : 'not-array:' + typeof value; }
  function read(q, el) { var v = el[prop]; line(q, [names(v), el.getAttribute(attr), el.hasOwnProperty(prop), v == null ? null : Object.isFrozen(v), v === el[prop]]); }
  var box = make('box', document.body), source = make('source', box), a = make('a', box), b = make('b', box), c = make('c', box);
  a.id = 'a'; b.id = 'b'; c.id = 'c';
  var desc = Object.getOwnPropertyDescriptor(Element.prototype, prop);
  line('descriptor', desc ? [typeof desc.get, typeof desc.set, desc.enumerable, desc.configurable] : null);
  read('initial', source);
  ['', ' ', '\t\n\r\f', 'a', 'a b', 'b a a missing b', ' a\tb\nc\rd\fe ', 'a\u00a0b', 'A', 'missing'].forEach(function(s) { source.setAttribute(attr, s); read('attribute ' + JSON.stringify(s), source); });
  source.setAttribute(attr, 'a b'); var ids = source[prop];
  source.setAttribute('title', 'unrelated'); line('unrelated identity', source[prop] === ids);
  source.setAttribute(attr, ' a\t b missing'); line('same resolved list identity', source[prop] === ids);
  source.setAttribute(attr, 'b a'); var reordered = source[prop]; line('reorder identity', [names(ids), names(reordered), ids === reordered]);
  source.setAttribute(attr, 'a b'); line('return to old contents identity', source[prop] === ids);
  source.setAttribute(attr, 'a'); b.id = 'a'; box.insertBefore(b, a); read('duplicate first', source);
  b.remove(); read('duplicate removed', source); box.appendChild(b); b.id = 'b';
  var duplicatesInput = [b, a, b]; source[prop] = duplicatesInput; var explicit = source[prop]; read('explicit ordered duplicates', source);
  line('copy not assigned array', explicit === duplicatesInput);
  var input = [a, c]; source[prop] = input; var copied = source[prop]; input.reverse(); input.push(b); read('input mutation ignored', source); line('copy identity', source[prop] === copied);
  source[prop] = [a, c]; line('equal assignment identity', source[prop] === copied);
  a.id = 'renamed'; read('explicit survives id change', source); a.id = 'a';
  source[prop] = []; read('explicit empty', source);
  source[prop] = [a]; source[prop] = null; read('null removes', source);
  source[prop] = [a]; source[prop] = undefined; read('undefined removes', source);
  source[prop] = [a]; source.setAttribute(attr, 'b c'); read('attribute resets', source);
  source[prop] = [a]; source.setAttribute(attr, ''); read('same empty write resets', source);
  source[prop] = [a]; source.getAttributeNode(attr).value = 'c b'; read('Attr.value resets', source);
  source[prop] = [a]; source.getAttributeNode(attr).nodeValue = 'b'; read('Attr.nodeValue resets', source);
  source[prop] = [a]; var replacement = document.createAttribute(attr); replacement.value = 'c'; source.setAttributeNode(replacement); read('setAttributeNode resets', source);
  source[prop] = [a]; source.removeAttributeNode(source.getAttributeNode(attr)); read('removeAttributeNode resets', source);
  source[prop] = [a]; source.toggleAttribute(attr); read('toggle removes', source);
  source[prop] = [a]; source.setAttributeNS('urn:test', attr, 'b'); read('foreign namespace preserves', source);
  source.removeAttributeNS('urn:test', attr); read('foreign removal preserves', source);
  source.setAttributeNS(null, attr, 'b'); read('null namespace resets', source);
  var frozen = source[prop];
  line('freeze details', frozen == null ? null : [Array.isArray(frozen), Object.isSealed(frozen), Object.isExtensible(frozen), Object.getOwnPropertyDescriptor(frozen, 'length').writable, Object.getOwnPropertyDescriptor(frozen, '0').writable]);
  line('frozen push', attempt(function() { frozen.push(a); return 'accepted'; }));
  line('frozen index strict', attempt(function() { 'use strict'; frozen[0] = a; return 'accepted'; }));
  line('frozen length strict', attempt(function() { 'use strict'; frozen.length = 0; return 'accepted'; }));
  line('frozen defineProperty', attempt(function() { Object.defineProperty(frozen, '0', {value:a}); return 'accepted'; }));
  var bad = [0, 'a', {}, {0:a,length:1}, [null], [a, 1], [document], [document.createTextNode('x')], Symbol('x')];
  bad.forEach(function(v, i) { source[prop] = [b]; line('invalid ' + i, attempt(function() { source[prop] = v; return 'accepted'; })); read('after invalid ' + i, source); });
  if (desc) {
    line('getter brand', attempt(function() { return desc.get.call({}); }));
    line('setter brand', attempt(function() { desc.set.call({}, [a]); return 'accepted'; }));
  } else { line('getter brand', 'missing'); line('setter brand', 'missing'); }
  var log = [], iterable = {};
  Object.defineProperty(iterable, Symbol.iterator, {get:function() { log.push('get iterator'); return function() { log.push('call iterator'); var i=0; return {next:function() { log.push('next '+i); return i++ === 0 ? {value:a,done:false} : {done:true}; }}; }; }});
  source[prop] = iterable; read('custom iterable', source); line('iterable protocol', log);
  var returned = [], invalidIterable = {};
  invalidIterable[Symbol.iterator] = function() { return {next:function() { returned.push('next'); return {value:1,done:false}; },return:function() { returned.push('return'); return {}; }}; };
  source[prop] = [b]; line('invalid iterable entry', attempt(function() { source[prop] = invalidIterable; return 'accepted'; })); line('invalid iterable protocol', returned); read('invalid iterable atomic', source);
  var customArray = [a]; customArray[Symbol.iterator] = function() { var done=false; return {next:function() { if (done) return {done:true}; done=true; return {value:c,done:false}; }}; };
  source[prop] = customArray; read('array custom iterator', source);
  var set = new Set([c, b]); source[prop] = set; read('Set iterable', source);
  line('arguments custom iterator',attempt(function(){return (function(x){arguments[Symbol.iterator]=customArray[Symbol.iterator];source[prop]=arguments;return names(source[prop]);})(a);}));read('arguments iterable state',source);
  line('mapped arguments values',attempt(function(){return (function(x){x=c;source[prop]=arguments;return names(source[prop]);})(a);}));
  line('arguments negative length uses iterator',attempt(function(){return (function(x){arguments.length=-1;arguments[Symbol.iterator]=customArray[Symbol.iterator];source[prop]=arguments;return names(source[prop]);})(a);}));
  var arrayLog=[], accessorArray=[a]; Object.defineProperty(accessorArray,Symbol.iterator,{get:function(){arrayLog.push('iterator');throw new Error('must not ask');}});
  line('array iterator getter ignored',attempt(function(){source[prop]=accessorArray;return names(source[prop]);})); line('array iterator getter log',arrayLog);
  var growing=[a]; Object.defineProperty(growing,'0',{get:function(){growing.push(c);return a;}}); source[prop]=growing; read('array length reread',source);
  var sparse=[]; sparse.length=1; source[prop]=[b]; line('array hole invalid',attempt(function(){source[prop]=sparse;return 'accepted';})); read('array hole atomic',source);
  var sentinel={}; var throwing={}; Object.defineProperty(throwing,Symbol.iterator,{get:function(){throw sentinel;}});
  source[prop]=[b]; line('iterator getter throw identity',attempt(function(){try{source[prop]=throwing;}catch(e){return e===sentinel;}return false;})); read('getter throw atomic',source);
  var errors=[function(){return 1;},function(){return {next:3};},function(){return {next:function(){return 1;}};},function(){return {next:function(){return {get done(){throw sentinel;}};}};},function(){return {next:function(){return {done:false,get value(){throw sentinel;}};}};},function(){throw sentinel;},function(){return {next:function(){throw sentinel;}};}];
  errors.forEach(function(f,i){var v={};v[Symbol.iterator]=f;source[prop]=[b];line('iterator failure '+i,attempt(function(){try{source[prop]=v;}catch(e){return e===sentinel?'sentinel':'THROW:'+e.name;}return 'accepted';}));read('iterator failure atomic '+i,source);});
  var gcIterable={}; gcIterable[Symbol.iterator]=function(){var list=[a,c],index=0;return {next:function(){if(typeof gc==='function')gc();return index<list.length?{done:false,value:list[index++]}:{done:true};}};}; source[prop]=gcIterable; read('gc while converting iterable',source);
  var ephemeral={};ephemeral[Symbol.iterator]=function(){var turn=0;return {next:function(){if(turn++===0){var fresh=make('fresh',box);fresh.saved=37;return {done:false,value:fresh};}if(typeof gc==='function')gc();return {done:true};}};};
  source[prop]=ephemeral;line('converted wrapper survives gc',[names(source[prop]),source[prop]&&source[prop][0]&&source[prop][0].saved]);
  var held=source[prop];if(typeof gc==='function')gc();line('cached identity survives gc',held===source[prop]);
  source[prop] = [a, b]; var snapshot = source[prop]; a.remove(); read('target removed filters', source); line('old snapshot retained', names(snapshot)); box.appendChild(a); read('target restored', source);
  var host = make('host', box), shadow = host.attachShadow({mode:'closed'}), inner = make('inner', shadow), innerTarget = make('inner-target', shadow); innerTarget.id='inner';
  inner[prop] = [a, innerTarget, b]; read('shadow explicit outer and own', inner);
  source[prop] = [a, innerTarget, b]; read('outer filters deeper target', source);
  inner.setAttribute(attr, 'a inner b'); read('shadow IDs stay own tree', inner);
  var host2 = make('host2', shadow), nested = host2.attachShadow({mode:'open'}), deep = make('deep', nested);
  deep[prop] = [a, innerTarget, b, deep]; read('nested ancestor scopes', deep);
  inner[prop] = [a, deep, innerTarget]; read('nested target filtered', inner);
  source[prop] = [innerTarget]; shadow.appendChild(source); read('source moved in', source); box.appendChild(source); read('source moved out', source);
  var detached = make('detached'), child = make('child', detached); detached[prop] = [detached, child, a]; read('detached explicit own tree', detached);
  child.id = 'child'; detached.setAttribute(attr, 'child'); read('detached ID', detached);
  var frag = document.createDocumentFragment(); frag.appendChild(source); frag.appendChild(a); source[prop] = [a, b]; read('fragment filters outside', source); box.appendChild(source); box.appendChild(a);
  source[prop] = [a]; var clone = source.cloneNode(true); box.appendChild(clone); read('clone no explicit list', clone);
  source.setAttribute(attr, 'b c'); var clone2 = source.cloneNode(true); box.appendChild(clone2); read('clone content resolves', clone2);
  var doc = document.implementation.createHTMLDocument('other'), other = doc.createElement('p'); other.setAttribute('data-mark','other'); doc.body.appendChild(other);
  source[prop] = [other, a]; read('other document filtered', source); box.appendChild(other); read('adoption reveals target', source);
  ['http://www.w3.org/2000/svg','http://www.w3.org/1998/Math/MathML','urn:test'].forEach(function(ns) { var el=make(ns,box,ns); el[prop]=[c,a]; read('namespace explicit '+ns,el); el.setAttribute(attr,'b a'); read('namespace IDs '+ns,el); });
  var xml = new DOMParser().parseFromString('<r><s aria-controls="b a"/><t id="a" data-mark="xml-a"/><t id="b" data-mark="xml-b"/></r>', 'application/xml');
  var xs=xml.documentElement.children[0], xa=xml.documentElement.children[1]; read('XML IDs',xs); xs[prop]=[xa]; read('XML explicit',xs);
  var records=[], ceValues=[];
  class Controls1533 extends HTMLElement {
    static get observedAttributes() { return [attr]; }
    attributeChangedCallback(n,o,v) { ceValues.push([o,v,names(this[prop])]); }
  }
  customElements.define('controls-ref-1533', Controls1533);
  var ce=document.createElement('controls-ref-1533'); box.appendChild(ce);
  var observer=new MutationObserver(function(){}); observer.observe(ce,{attributes:true,attributeOldValue:true});
  ce[prop]=[b,c]; ce[prop]=[]; ce[prop]=null;
  line('custom reactions',ceValues); line('mutation records',observer.takeRecords().map(function(r){return [r.attributeName,r.oldValue,r.attributeNamespace];})); observer.disconnect();
  // Integration with Phase 1473: style precision and ARIA references share
  // the native attribute mutation hooks, but must not invalidate one another.
  source[prop]=[a,b];var styleRefs=source[prop];
  function styleRead(q){line(q,[names(source[prop]),source[prop]===styleRefs,getComputedStyle(source).zIndex]);}
  source.style.zIndex='calc(1234567)';var styleText=source.getAttribute('style');styleRead('style CSSOM preserves refs');
  source.setAttribute('style',styleText);styleRead('same style preserves precision and refs');
  source.setAttribute('style',styleText+' ');styleRead('changed style clears precision only');
  source.style.zIndex='calc(1234567)';source.removeAttribute('style');styleRead('removed style clears precision only');
  source.setAttribute('style',styleText);styleRead('restored style cannot revive old precision');
  // Use a fresh declaration here. Reassigning the same public spelling after
  // remove/restore exposes a separate main fault, retained in the control page.
  var precisionSource=make('precision-source',box);precisionSource[prop]=[a,b];var precisionRefs=precisionSource[prop];
  precisionSource.style.zIndex='calc(1234567)';precisionSource.setAttribute(attr,'c');
  line('ARIA reset preserves style precision',[names(precisionSource[prop]),precisionSource[prop]===precisionRefs,getComputedStyle(precisionSource).zIndex]);
  return result;
}
controls1533().join('\n');
)JS").to_string();
    const std::string expected = R"EXPECTED(descriptor => ["function","function",true,true]
initial => [null,null,false,null,true]
attribute "" => [[],"",false,true,true]
attribute " " => [[]," ",false,true,true]
attribute "\t\n\r\f" => [[],"\t\n\r\f",false,true,true]
attribute "a" => [["a"],"a",false,true,true]
attribute "a b" => [["a","b"],"a b",false,true,true]
attribute "b a a missing b" => [["b","a","a","b"],"b a a missing b",false,true,true]
attribute " a\tb\nc\rd\fe " => [["a","b","c"]," a\tb\nc\rd\fe ",false,true,true]
attribute "a b" => [[],"a b",false,true,true]
attribute "A" => [[],"A",false,true,true]
attribute "missing" => [[],"missing",false,true,true]
unrelated identity => true
same resolved list identity => true
reorder identity => [["a","b"],["b","a"],false]
return to old contents identity => false
duplicate first => [["b"],"a",false,true,true]
duplicate removed => [["a"],"a",false,true,true]
explicit ordered duplicates => [["b","a"],"",false,true,true]
copy not assigned array => false
input mutation ignored => [["a","c"],"",false,true,true]
copy identity => true
equal assignment identity => true
explicit survives id change => [["a","c"],"",false,true,true]
explicit empty => [[],"",false,true,true]
null removes => [null,null,false,null,true]
undefined removes => [null,null,false,null,true]
attribute resets => [["b","c"],"b c",false,true,true]
same empty write resets => [[],"",false,true,true]
Attr.value resets => [["c","b"],"c b",false,true,true]
Attr.nodeValue resets => [["b"],"b",false,true,true]
setAttributeNode resets => [["c"],"c",false,true,true]
removeAttributeNode resets => [null,null,false,null,true]
toggle removes => [null,null,false,null,true]
foreign namespace preserves => [["a"],"",false,true,true]
foreign removal preserves => [["a"],"",false,true,true]
null namespace resets => [["b"],"b",false,true,true]
freeze details => [true,true,false,false,false]
frozen push => "THROW:TypeError"
frozen index strict => "THROW:TypeError"
frozen length strict => "THROW:TypeError"
frozen defineProperty => "THROW:TypeError"
invalid 0 => "THROW:TypeError"
after invalid 0 => [["b"],"",false,true,true]
invalid 1 => "THROW:TypeError"
after invalid 1 => [["b"],"",false,true,true]
invalid 2 => "THROW:TypeError"
after invalid 2 => [["b"],"",false,true,true]
invalid 3 => "THROW:TypeError"
after invalid 3 => [["b"],"",false,true,true]
invalid 4 => "THROW:TypeError"
after invalid 4 => [["b"],"",false,true,true]
invalid 5 => "THROW:TypeError"
after invalid 5 => [["b"],"",false,true,true]
invalid 6 => "THROW:TypeError"
after invalid 6 => [["b"],"",false,true,true]
invalid 7 => "THROW:TypeError"
after invalid 7 => [["b"],"",false,true,true]
invalid 8 => "THROW:TypeError"
after invalid 8 => [["b"],"",false,true,true]
getter brand => "THROW:TypeError"
setter brand => "THROW:TypeError"
custom iterable => [["a"],"",false,true,true]
iterable protocol => ["get iterator","call iterator","next 0","next 1"]
invalid iterable entry => "THROW:TypeError"
invalid iterable protocol => ["next"]
invalid iterable atomic => [["b"],"",false,true,true]
array custom iterator => [["a"],"",false,true,true]
Set iterable => [["c","b"],"",false,true,true]
arguments custom iterator => ["c"]
arguments iterable state => [["c"],"",false,true,true]
mapped arguments values => ["c"]
arguments negative length uses iterator => ["c"]
array iterator getter ignored => ["a"]
array iterator getter log => []
array length reread => [["a","c"],"",false,true,true]
array hole invalid => "THROW:TypeError"
array hole atomic => [["b"],"",false,true,true]
iterator getter throw identity => true
getter throw atomic => [["b"],"",false,true,true]
iterator failure 0 => "THROW:TypeError"
iterator failure atomic 0 => [["b"],"",false,true,true]
iterator failure 1 => "THROW:TypeError"
iterator failure atomic 1 => [["b"],"",false,true,true]
iterator failure 2 => "THROW:TypeError"
iterator failure atomic 2 => [["b"],"",false,true,true]
iterator failure 3 => "sentinel"
iterator failure atomic 3 => [["b"],"",false,true,true]
iterator failure 4 => "sentinel"
iterator failure atomic 4 => [["b"],"",false,true,true]
iterator failure 5 => "sentinel"
iterator failure atomic 5 => [["b"],"",false,true,true]
iterator failure 6 => "sentinel"
iterator failure atomic 6 => [["b"],"",false,true,true]
gc while converting iterable => [["a","c"],"",false,true,true]
converted wrapper survives gc => [["fresh"],37]
cached identity survives gc => true
target removed filters => [["b"],"",false,true,true]
old snapshot retained => ["a","b"]
target restored => [["a","b"],"",false,true,true]
shadow explicit outer and own => [["a","inner-target","b"],"",false,true,true]
outer filters deeper target => [["a","b"],"",false,true,true]
shadow IDs stay own tree => [["inner-target"],"a inner b",false,true,true]
nested ancestor scopes => [["a","inner-target","b","deep"],"",false,true,true]
nested target filtered => [["a","inner-target"],"",false,true,true]
source moved in => [["inner-target"],"",false,true,true]
source moved out => [[],"",false,true,true]
detached explicit own tree => [["detached","child"],"",false,true,true]
detached ID => [["child"],"child",false,true,true]
fragment filters outside => [["a"],"",false,true,true]
clone no explicit list => [[],"",false,true,true]
clone content resolves => [["b","c"],"b c",false,true,true]
other document filtered => [["a"],"",false,true,true]
adoption reveals target => [["other","a"],"",false,true,true]
namespace explicit http://www.w3.org/2000/svg => [["c","a"],"",false,true,true]
namespace IDs http://www.w3.org/2000/svg => [["b","a"],"b a",false,true,true]
namespace explicit http://www.w3.org/1998/Math/MathML => [["c","a"],"",false,true,true]
namespace IDs http://www.w3.org/1998/Math/MathML => [["b","a"],"b a",false,true,true]
namespace explicit urn:test => [["c","a"],"",false,true,true]
namespace IDs urn:test => [["b","a"],"b a",false,true,true]
XML IDs => [["xml-b","xml-a"],"b a",false,true,true]
XML explicit => [["xml-a"],"",false,true,true]
custom reactions => [[null,"",["b","c"]],["","",[]],["",null,null]]
mutation records => [["aria-controls",null,null],["aria-controls","",null],["aria-controls","",null]]
style CSSOM preserves refs => [["a","b"],true,"1234567"]
same style preserves precision and refs => [["a","b"],true,"1234567"]
changed style clears precision only => [["a","b"],true,"1234570"]
removed style clears precision only => [["a","b"],true,"auto"]
restored style cannot revive old precision => [["a","b"],true,"1234570"]
ARIA reset preserves style precision => [["c"],false,"1234567"])EXPECTED";
    if (actual != expected) std::cerr << "controls snapshots:\n" << actual << "\n";
    assert(actual == expected);

    // Explicit native lists are weak, including a self-reference. Caching a
    // JS result is a separate, GC-traced operation owned by the binding.
    auto source = std::make_shared<Element>("div");
    std::weak_ptr<Element> weak_target;
    {
        auto target = std::make_shared<Element>("p");
        weak_target = target;
        std::vector<std::shared_ptr<Element>> input{target};
        source->set_aria_controls_elements(&input);
    }
    assert(weak_target.expired());
    std::vector<std::shared_ptr<Element>> out;
    assert(source->aria_controls_elements(out) && out.empty());
    source->set_aria_controls_elements(nullptr);
    assert(!source->aria_controls_elements(out) && out.empty());
    std::weak_ptr<Element> weak_self;
    {
        auto self = std::make_shared<Element>("div");
        weak_self = self;
        std::vector<std::shared_ptr<Element>> input{self, self};
        self->set_aria_controls_elements(&input);
        self->set_aria_active_descendant_element(self);
        assert(self->aria_controls_elements(out) && out.size() == 1 && out[0] == self);
        assert(self->aria_active_descendant_element() == self);
        self->set_attribute_ns("", "aria-controls", "");
        assert(self->aria_controls_elements(out) && out.empty());
        assert(self->aria_active_descendant_element() == self);
    }
    assert(weak_self.expired());
}
