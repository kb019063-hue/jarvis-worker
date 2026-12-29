// Phase 1577: 797 independently measured Chromium 158 snapshots.
TEST(element_reflects_five_more_aria_reference_arrays) {
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    const std::string actual = page.js.eval(R"JS(
function arrays1577(prop, attr, run) {
  document.body.textContent = "";
  var result = [];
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
  class Arrays1577 extends HTMLElement {
    static get observedAttributes() { return [attr]; }
    attributeChangedCallback(n,o,v) { ceValues.push([o,v,names(this[prop])]); }
  }
  customElements.define('array-ref-1577-'+run, Arrays1577);
  var ce=document.createElement('array-ref-1577-'+run); box.appendChild(ce);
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
var ariaArrays1577 = [
  ['ariaControlsElements','aria-controls'],
  ['ariaDescribedByElements','aria-describedby'],
  ['ariaDetailsElements','aria-details'],
  ['ariaErrorMessageElements','aria-errormessage'],
  ['ariaFlowToElements','aria-flowto'],
  ['ariaLabelledByElements','aria-labelledby']
];
var output1577=[];
ariaArrays1577.forEach(function(pair,i) {
  arrays1577(pair[0],pair[1],i).forEach(function(s){output1577.push(pair[0]+' / '+s);});
});
function independent1577(){
 document.body.textContent='';var e=document.createElement('div'),a=document.createElement('p'),b=document.createElement('p');
 document.body.appendChild(e);document.body.appendChild(a);document.body.appendChild(b);a.id='one';b.id='two';
 function names(v){return v==null?String(v):v.map(function(t){return t.id;}).join(',');}
 function line(q,v){output1577.push('independent / '+q+' => '+JSON.stringify(v));}
 line('owns stays absent',['ariaOwnsElements' in Element.prototype, typeof e.ariaOwnsElements]);
 line('nonstandard spelling absent','ariaLabeledByElements' in Element.prototype);
 var saved=[];
 ariaArrays1577.forEach(function(pair,i){e[pair[0]]=[i%2?a:b];saved.push(e[pair[0]]);});
 line('all states',ariaArrays1577.map(function(pair){return names(e[pair[0]]);}));
 line('no alias',saved.every(function(v,i){return saved.every(function(w,j){return i===j||v!==w;});}));
 ariaArrays1577.forEach(function(pair,i){
   e.setAttribute(pair[1],'one two one');
   line('attribute '+pair[0],ariaArrays1577.map(function(p,j){return [names(e[p[0]]),e[p[0]]===saved[j]];}));
   e[pair[0]]=[i%2?a:b]; saved[i]=e[pair[0]];
 });
 ariaArrays1577.forEach(function(pair,i){e.removeAttribute(pair[1]);line('remove '+pair[0],ariaArrays1577.map(function(p){return names(e[p[0]]);}));});
 var a2=document.createElement('p');a2.id='one';document.body.insertBefore(a2,a);
 ariaArrays1577.forEach(function(pair){e.setAttribute(pair[1],'one');});
 var before=ariaArrays1577.map(function(pair){return e[pair[0]];});a2.remove();
 line('tree move replaces caches',ariaArrays1577.map(function(pair,i){return [e[pair[0]]===before[i],e[pair[0]]&&e[pair[0]][0]===a];}));
}
independent1577();
output1577.join('\n');
)JS").to_string();
    const std::string expected = R"EXPECTED(ariaControlsElements / descriptor => ["function","function",true,true]
ariaControlsElements / initial => [null,null,false,null,true]
ariaControlsElements / attribute "" => [[],"",false,true,true]
ariaControlsElements / attribute " " => [[]," ",false,true,true]
ariaControlsElements / attribute "\t\n\r\f" => [[],"\t\n\r\f",false,true,true]
ariaControlsElements / attribute "a" => [["a"],"a",false,true,true]
ariaControlsElements / attribute "a b" => [["a","b"],"a b",false,true,true]
ariaControlsElements / attribute "b a a missing b" => [["b","a","a","b"],"b a a missing b",false,true,true]
ariaControlsElements / attribute " a\tb\nc\rd\fe " => [["a","b","c"]," a\tb\nc\rd\fe ",false,true,true]
ariaControlsElements / attribute "a b" => [[],"a b",false,true,true]
ariaControlsElements / attribute "A" => [[],"A",false,true,true]
ariaControlsElements / attribute "missing" => [[],"missing",false,true,true]
ariaControlsElements / unrelated identity => true
ariaControlsElements / same resolved list identity => true
ariaControlsElements / reorder identity => [["a","b"],["b","a"],false]
ariaControlsElements / return to old contents identity => false
ariaControlsElements / duplicate first => [["b"],"a",false,true,true]
ariaControlsElements / duplicate removed => [["a"],"a",false,true,true]
ariaControlsElements / explicit ordered duplicates => [["b","a"],"",false,true,true]
ariaControlsElements / copy not assigned array => false
ariaControlsElements / input mutation ignored => [["a","c"],"",false,true,true]
ariaControlsElements / copy identity => true
ariaControlsElements / equal assignment identity => true
ariaControlsElements / explicit survives id change => [["a","c"],"",false,true,true]
ariaControlsElements / explicit empty => [[],"",false,true,true]
ariaControlsElements / null removes => [null,null,false,null,true]
ariaControlsElements / undefined removes => [null,null,false,null,true]
ariaControlsElements / attribute resets => [["b","c"],"b c",false,true,true]
ariaControlsElements / same empty write resets => [[],"",false,true,true]
ariaControlsElements / Attr.value resets => [["c","b"],"c b",false,true,true]
ariaControlsElements / Attr.nodeValue resets => [["b"],"b",false,true,true]
ariaControlsElements / setAttributeNode resets => [["c"],"c",false,true,true]
ariaControlsElements / removeAttributeNode resets => [null,null,false,null,true]
ariaControlsElements / toggle removes => [null,null,false,null,true]
ariaControlsElements / foreign namespace preserves => [["a"],"",false,true,true]
ariaControlsElements / foreign removal preserves => [["a"],"",false,true,true]
ariaControlsElements / null namespace resets => [["b"],"b",false,true,true]
ariaControlsElements / freeze details => [true,true,false,false,false]
ariaControlsElements / frozen push => "THROW:TypeError"
ariaControlsElements / frozen index strict => "THROW:TypeError"
ariaControlsElements / frozen length strict => "THROW:TypeError"
ariaControlsElements / frozen defineProperty => "THROW:TypeError"
ariaControlsElements / invalid 0 => "THROW:TypeError"
ariaControlsElements / after invalid 0 => [["b"],"",false,true,true]
ariaControlsElements / invalid 1 => "THROW:TypeError"
ariaControlsElements / after invalid 1 => [["b"],"",false,true,true]
ariaControlsElements / invalid 2 => "THROW:TypeError"
ariaControlsElements / after invalid 2 => [["b"],"",false,true,true]
ariaControlsElements / invalid 3 => "THROW:TypeError"
ariaControlsElements / after invalid 3 => [["b"],"",false,true,true]
ariaControlsElements / invalid 4 => "THROW:TypeError"
ariaControlsElements / after invalid 4 => [["b"],"",false,true,true]
ariaControlsElements / invalid 5 => "THROW:TypeError"
ariaControlsElements / after invalid 5 => [["b"],"",false,true,true]
ariaControlsElements / invalid 6 => "THROW:TypeError"
ariaControlsElements / after invalid 6 => [["b"],"",false,true,true]
ariaControlsElements / invalid 7 => "THROW:TypeError"
ariaControlsElements / after invalid 7 => [["b"],"",false,true,true]
ariaControlsElements / invalid 8 => "THROW:TypeError"
ariaControlsElements / after invalid 8 => [["b"],"",false,true,true]
ariaControlsElements / getter brand => "THROW:TypeError"
ariaControlsElements / setter brand => "THROW:TypeError"
ariaControlsElements / custom iterable => [["a"],"",false,true,true]
ariaControlsElements / iterable protocol => ["get iterator","call iterator","next 0","next 1"]
ariaControlsElements / invalid iterable entry => "THROW:TypeError"
ariaControlsElements / invalid iterable protocol => ["next"]
ariaControlsElements / invalid iterable atomic => [["b"],"",false,true,true]
ariaControlsElements / array custom iterator => [["a"],"",false,true,true]
ariaControlsElements / Set iterable => [["c","b"],"",false,true,true]
ariaControlsElements / arguments custom iterator => ["c"]
ariaControlsElements / arguments iterable state => [["c"],"",false,true,true]
ariaControlsElements / mapped arguments values => ["c"]
ariaControlsElements / arguments negative length uses iterator => ["c"]
ariaControlsElements / array iterator getter ignored => ["a"]
ariaControlsElements / array iterator getter log => []
ariaControlsElements / array length reread => [["a","c"],"",false,true,true]
ariaControlsElements / array hole invalid => "THROW:TypeError"
ariaControlsElements / array hole atomic => [["b"],"",false,true,true]
ariaControlsElements / iterator getter throw identity => true
ariaControlsElements / getter throw atomic => [["b"],"",false,true,true]
ariaControlsElements / iterator failure 0 => "THROW:TypeError"
ariaControlsElements / iterator failure atomic 0 => [["b"],"",false,true,true]
ariaControlsElements / iterator failure 1 => "THROW:TypeError"
ariaControlsElements / iterator failure atomic 1 => [["b"],"",false,true,true]
ariaControlsElements / iterator failure 2 => "THROW:TypeError"
ariaControlsElements / iterator failure atomic 2 => [["b"],"",false,true,true]
ariaControlsElements / iterator failure 3 => "sentinel"
ariaControlsElements / iterator failure atomic 3 => [["b"],"",false,true,true]
ariaControlsElements / iterator failure 4 => "sentinel"
ariaControlsElements / iterator failure atomic 4 => [["b"],"",false,true,true]
ariaControlsElements / iterator failure 5 => "sentinel"
ariaControlsElements / iterator failure atomic 5 => [["b"],"",false,true,true]
ariaControlsElements / iterator failure 6 => "sentinel"
ariaControlsElements / iterator failure atomic 6 => [["b"],"",false,true,true]
ariaControlsElements / gc while converting iterable => [["a","c"],"",false,true,true]
ariaControlsElements / converted wrapper survives gc => [["fresh"],37]
ariaControlsElements / cached identity survives gc => true
ariaControlsElements / target removed filters => [["b"],"",false,true,true]
ariaControlsElements / old snapshot retained => ["a","b"]
ariaControlsElements / target restored => [["a","b"],"",false,true,true]
ariaControlsElements / shadow explicit outer and own => [["a","inner-target","b"],"",false,true,true]
ariaControlsElements / outer filters deeper target => [["a","b"],"",false,true,true]
ariaControlsElements / shadow IDs stay own tree => [["inner-target"],"a inner b",false,true,true]
ariaControlsElements / nested ancestor scopes => [["a","inner-target","b","deep"],"",false,true,true]
ariaControlsElements / nested target filtered => [["a","inner-target"],"",false,true,true]
ariaControlsElements / source moved in => [["inner-target"],"",false,true,true]
ariaControlsElements / source moved out => [[],"",false,true,true]
ariaControlsElements / detached explicit own tree => [["detached","child"],"",false,true,true]
ariaControlsElements / detached ID => [["child"],"child",false,true,true]
ariaControlsElements / fragment filters outside => [["a"],"",false,true,true]
ariaControlsElements / clone no explicit list => [[],"",false,true,true]
ariaControlsElements / clone content resolves => [["b","c"],"b c",false,true,true]
ariaControlsElements / other document filtered => [["a"],"",false,true,true]
ariaControlsElements / adoption reveals target => [["other","a"],"",false,true,true]
ariaControlsElements / namespace explicit http://www.w3.org/2000/svg => [["c","a"],"",false,true,true]
ariaControlsElements / namespace IDs http://www.w3.org/2000/svg => [["b","a"],"b a",false,true,true]
ariaControlsElements / namespace explicit http://www.w3.org/1998/Math/MathML => [["c","a"],"",false,true,true]
ariaControlsElements / namespace IDs http://www.w3.org/1998/Math/MathML => [["b","a"],"b a",false,true,true]
ariaControlsElements / namespace explicit urn:test => [["c","a"],"",false,true,true]
ariaControlsElements / namespace IDs urn:test => [["b","a"],"b a",false,true,true]
ariaControlsElements / XML IDs => [["xml-b","xml-a"],"b a",false,true,true]
ariaControlsElements / XML explicit => [["xml-a"],"",false,true,true]
ariaControlsElements / custom reactions => [[null,"",["b","c"]],["","",[]],["",null,null]]
ariaControlsElements / mutation records => [["aria-controls",null,null],["aria-controls","",null],["aria-controls","",null]]
ariaControlsElements / style CSSOM preserves refs => [["a","b"],true,"1234567"]
ariaControlsElements / same style preserves precision and refs => [["a","b"],true,"1234567"]
ariaControlsElements / changed style clears precision only => [["a","b"],true,"1234570"]
ariaControlsElements / removed style clears precision only => [["a","b"],true,"auto"]
ariaControlsElements / restored style cannot revive old precision => [["a","b"],true,"1234570"]
ariaControlsElements / ARIA reset preserves style precision => [["c"],false,"1234567"]
ariaDescribedByElements / descriptor => ["function","function",true,true]
ariaDescribedByElements / initial => [null,null,false,null,true]
ariaDescribedByElements / attribute "" => [[],"",false,true,true]
ariaDescribedByElements / attribute " " => [[]," ",false,true,true]
ariaDescribedByElements / attribute "\t\n\r\f" => [[],"\t\n\r\f",false,true,true]
ariaDescribedByElements / attribute "a" => [["a"],"a",false,true,true]
ariaDescribedByElements / attribute "a b" => [["a","b"],"a b",false,true,true]
ariaDescribedByElements / attribute "b a a missing b" => [["b","a","a","b"],"b a a missing b",false,true,true]
ariaDescribedByElements / attribute " a\tb\nc\rd\fe " => [["a","b","c"]," a\tb\nc\rd\fe ",false,true,true]
ariaDescribedByElements / attribute "a b" => [[],"a b",false,true,true]
ariaDescribedByElements / attribute "A" => [[],"A",false,true,true]
ariaDescribedByElements / attribute "missing" => [[],"missing",false,true,true]
ariaDescribedByElements / unrelated identity => true
ariaDescribedByElements / same resolved list identity => true
ariaDescribedByElements / reorder identity => [["a","b"],["b","a"],false]
ariaDescribedByElements / return to old contents identity => false
ariaDescribedByElements / duplicate first => [["b"],"a",false,true,true]
ariaDescribedByElements / duplicate removed => [["a"],"a",false,true,true]
ariaDescribedByElements / explicit ordered duplicates => [["b","a"],"",false,true,true]
ariaDescribedByElements / copy not assigned array => false
ariaDescribedByElements / input mutation ignored => [["a","c"],"",false,true,true]
ariaDescribedByElements / copy identity => true
ariaDescribedByElements / equal assignment identity => true
ariaDescribedByElements / explicit survives id change => [["a","c"],"",false,true,true]
ariaDescribedByElements / explicit empty => [[],"",false,true,true]
ariaDescribedByElements / null removes => [null,null,false,null,true]
ariaDescribedByElements / undefined removes => [null,null,false,null,true]
ariaDescribedByElements / attribute resets => [["b","c"],"b c",false,true,true]
ariaDescribedByElements / same empty write resets => [[],"",false,true,true]
ariaDescribedByElements / Attr.value resets => [["c","b"],"c b",false,true,true]
ariaDescribedByElements / Attr.nodeValue resets => [["b"],"b",false,true,true]
ariaDescribedByElements / setAttributeNode resets => [["c"],"c",false,true,true]
ariaDescribedByElements / removeAttributeNode resets => [null,null,false,null,true]
ariaDescribedByElements / toggle removes => [null,null,false,null,true]
ariaDescribedByElements / foreign namespace preserves => [["a"],"",false,true,true]
ariaDescribedByElements / foreign removal preserves => [["a"],"",false,true,true]
ariaDescribedByElements / null namespace resets => [["b"],"b",false,true,true]
ariaDescribedByElements / freeze details => [true,true,false,false,false]
ariaDescribedByElements / frozen push => "THROW:TypeError"
ariaDescribedByElements / frozen index strict => "THROW:TypeError"
ariaDescribedByElements / frozen length strict => "THROW:TypeError"
ariaDescribedByElements / frozen defineProperty => "THROW:TypeError"
ariaDescribedByElements / invalid 0 => "THROW:TypeError"
ariaDescribedByElements / after invalid 0 => [["b"],"",false,true,true]
ariaDescribedByElements / invalid 1 => "THROW:TypeError"
ariaDescribedByElements / after invalid 1 => [["b"],"",false,true,true]
ariaDescribedByElements / invalid 2 => "THROW:TypeError"
ariaDescribedByElements / after invalid 2 => [["b"],"",false,true,true]
ariaDescribedByElements / invalid 3 => "THROW:TypeError"
ariaDescribedByElements / after invalid 3 => [["b"],"",false,true,true]
ariaDescribedByElements / invalid 4 => "THROW:TypeError"
ariaDescribedByElements / after invalid 4 => [["b"],"",false,true,true]
ariaDescribedByElements / invalid 5 => "THROW:TypeError"
ariaDescribedByElements / after invalid 5 => [["b"],"",false,true,true]
ariaDescribedByElements / invalid 6 => "THROW:TypeError"
ariaDescribedByElements / after invalid 6 => [["b"],"",false,true,true]
ariaDescribedByElements / invalid 7 => "THROW:TypeError"
ariaDescribedByElements / after invalid 7 => [["b"],"",false,true,true]
ariaDescribedByElements / invalid 8 => "THROW:TypeError"
ariaDescribedByElements / after invalid 8 => [["b"],"",false,true,true]
ariaDescribedByElements / getter brand => "THROW:TypeError"
ariaDescribedByElements / setter brand => "THROW:TypeError"
ariaDescribedByElements / custom iterable => [["a"],"",false,true,true]
ariaDescribedByElements / iterable protocol => ["get iterator","call iterator","next 0","next 1"]
ariaDescribedByElements / invalid iterable entry => "THROW:TypeError"
ariaDescribedByElements / invalid iterable protocol => ["next"]
ariaDescribedByElements / invalid iterable atomic => [["b"],"",false,true,true]
ariaDescribedByElements / array custom iterator => [["a"],"",false,true,true]
ariaDescribedByElements / Set iterable => [["c","b"],"",false,true,true]
ariaDescribedByElements / arguments custom iterator => ["c"]
ariaDescribedByElements / arguments iterable state => [["c"],"",false,true,true]
ariaDescribedByElements / mapped arguments values => ["c"]
ariaDescribedByElements / arguments negative length uses iterator => ["c"]
ariaDescribedByElements / array iterator getter ignored => ["a"]
ariaDescribedByElements / array iterator getter log => []
ariaDescribedByElements / array length reread => [["a","c"],"",false,true,true]
ariaDescribedByElements / array hole invalid => "THROW:TypeError"
ariaDescribedByElements / array hole atomic => [["b"],"",false,true,true]
ariaDescribedByElements / iterator getter throw identity => true
ariaDescribedByElements / getter throw atomic => [["b"],"",false,true,true]
ariaDescribedByElements / iterator failure 0 => "THROW:TypeError"
ariaDescribedByElements / iterator failure atomic 0 => [["b"],"",false,true,true]
ariaDescribedByElements / iterator failure 1 => "THROW:TypeError"
ariaDescribedByElements / iterator failure atomic 1 => [["b"],"",false,true,true]
ariaDescribedByElements / iterator failure 2 => "THROW:TypeError"
ariaDescribedByElements / iterator failure atomic 2 => [["b"],"",false,true,true]
ariaDescribedByElements / iterator failure 3 => "sentinel"
ariaDescribedByElements / iterator failure atomic 3 => [["b"],"",false,true,true]
ariaDescribedByElements / iterator failure 4 => "sentinel"
ariaDescribedByElements / iterator failure atomic 4 => [["b"],"",false,true,true]
ariaDescribedByElements / iterator failure 5 => "sentinel"
ariaDescribedByElements / iterator failure atomic 5 => [["b"],"",false,true,true]
ariaDescribedByElements / iterator failure 6 => "sentinel"
ariaDescribedByElements / iterator failure atomic 6 => [["b"],"",false,true,true]
ariaDescribedByElements / gc while converting iterable => [["a","c"],"",false,true,true]
ariaDescribedByElements / converted wrapper survives gc => [["fresh"],37]
ariaDescribedByElements / cached identity survives gc => true
ariaDescribedByElements / target removed filters => [["b"],"",false,true,true]
ariaDescribedByElements / old snapshot retained => ["a","b"]
ariaDescribedByElements / target restored => [["a","b"],"",false,true,true]
ariaDescribedByElements / shadow explicit outer and own => [["a","inner-target","b"],"",false,true,true]
ariaDescribedByElements / outer filters deeper target => [["a","b"],"",false,true,true]
ariaDescribedByElements / shadow IDs stay own tree => [["inner-target"],"a inner b",false,true,true]
ariaDescribedByElements / nested ancestor scopes => [["a","inner-target","b","deep"],"",false,true,true]
ariaDescribedByElements / nested target filtered => [["a","inner-target"],"",false,true,true]
ariaDescribedByElements / source moved in => [["inner-target"],"",false,true,true]
ariaDescribedByElements / source moved out => [[],"",false,true,true]
ariaDescribedByElements / detached explicit own tree => [["detached","child"],"",false,true,true]
ariaDescribedByElements / detached ID => [["child"],"child",false,true,true]
ariaDescribedByElements / fragment filters outside => [["a"],"",false,true,true]
ariaDescribedByElements / clone no explicit list => [[],"",false,true,true]
ariaDescribedByElements / clone content resolves => [["b","c"],"b c",false,true,true]
ariaDescribedByElements / other document filtered => [["a"],"",false,true,true]
ariaDescribedByElements / adoption reveals target => [["other","a"],"",false,true,true]
ariaDescribedByElements / namespace explicit http://www.w3.org/2000/svg => [["c","a"],"",false,true,true]
ariaDescribedByElements / namespace IDs http://www.w3.org/2000/svg => [["b","a"],"b a",false,true,true]
ariaDescribedByElements / namespace explicit http://www.w3.org/1998/Math/MathML => [["c","a"],"",false,true,true]
ariaDescribedByElements / namespace IDs http://www.w3.org/1998/Math/MathML => [["b","a"],"b a",false,true,true]
ariaDescribedByElements / namespace explicit urn:test => [["c","a"],"",false,true,true]
ariaDescribedByElements / namespace IDs urn:test => [["b","a"],"b a",false,true,true]
ariaDescribedByElements / XML IDs => [null,null,false,null,true]
ariaDescribedByElements / XML explicit => [["xml-a"],"",false,true,true]
ariaDescribedByElements / custom reactions => [[null,"",["b","c"]],["","",[]],["",null,null]]
ariaDescribedByElements / mutation records => [["aria-describedby",null,null],["aria-describedby","",null],["aria-describedby","",null]]
ariaDescribedByElements / style CSSOM preserves refs => [["a","b"],true,"1234567"]
ariaDescribedByElements / same style preserves precision and refs => [["a","b"],true,"1234567"]
ariaDescribedByElements / changed style clears precision only => [["a","b"],true,"1234570"]
ariaDescribedByElements / removed style clears precision only => [["a","b"],true,"auto"]
ariaDescribedByElements / restored style cannot revive old precision => [["a","b"],true,"1234570"]
ariaDescribedByElements / ARIA reset preserves style precision => [["c"],false,"1234567"]
ariaDetailsElements / descriptor => ["function","function",true,true]
ariaDetailsElements / initial => [null,null,false,null,true]
ariaDetailsElements / attribute "" => [[],"",false,true,true]
ariaDetailsElements / attribute " " => [[]," ",false,true,true]
ariaDetailsElements / attribute "\t\n\r\f" => [[],"\t\n\r\f",false,true,true]
ariaDetailsElements / attribute "a" => [["a"],"a",false,true,true]
ariaDetailsElements / attribute "a b" => [["a","b"],"a b",false,true,true]
ariaDetailsElements / attribute "b a a missing b" => [["b","a","a","b"],"b a a missing b",false,true,true]
ariaDetailsElements / attribute " a\tb\nc\rd\fe " => [["a","b","c"]," a\tb\nc\rd\fe ",false,true,true]
ariaDetailsElements / attribute "a b" => [[],"a b",false,true,true]
ariaDetailsElements / attribute "A" => [[],"A",false,true,true]
ariaDetailsElements / attribute "missing" => [[],"missing",false,true,true]
ariaDetailsElements / unrelated identity => true
ariaDetailsElements / same resolved list identity => true
ariaDetailsElements / reorder identity => [["a","b"],["b","a"],false]
ariaDetailsElements / return to old contents identity => false
ariaDetailsElements / duplicate first => [["b"],"a",false,true,true]
ariaDetailsElements / duplicate removed => [["a"],"a",false,true,true]
ariaDetailsElements / explicit ordered duplicates => [["b","a"],"",false,true,true]
ariaDetailsElements / copy not assigned array => false
ariaDetailsElements / input mutation ignored => [["a","c"],"",false,true,true]
ariaDetailsElements / copy identity => true
ariaDetailsElements / equal assignment identity => true
ariaDetailsElements / explicit survives id change => [["a","c"],"",false,true,true]
ariaDetailsElements / explicit empty => [[],"",false,true,true]
ariaDetailsElements / null removes => [null,null,false,null,true]
ariaDetailsElements / undefined removes => [null,null,false,null,true]
ariaDetailsElements / attribute resets => [["b","c"],"b c",false,true,true]
ariaDetailsElements / same empty write resets => [[],"",false,true,true]
ariaDetailsElements / Attr.value resets => [["c","b"],"c b",false,true,true]
ariaDetailsElements / Attr.nodeValue resets => [["b"],"b",false,true,true]
ariaDetailsElements / setAttributeNode resets => [["c"],"c",false,true,true]
ariaDetailsElements / removeAttributeNode resets => [null,null,false,null,true]
ariaDetailsElements / toggle removes => [null,null,false,null,true]
ariaDetailsElements / foreign namespace preserves => [["a"],"",false,true,true]
ariaDetailsElements / foreign removal preserves => [["a"],"",false,true,true]
ariaDetailsElements / null namespace resets => [["b"],"b",false,true,true]
ariaDetailsElements / freeze details => [true,true,false,false,false]
ariaDetailsElements / frozen push => "THROW:TypeError"
ariaDetailsElements / frozen index strict => "THROW:TypeError"
ariaDetailsElements / frozen length strict => "THROW:TypeError"
ariaDetailsElements / frozen defineProperty => "THROW:TypeError"
ariaDetailsElements / invalid 0 => "THROW:TypeError"
ariaDetailsElements / after invalid 0 => [["b"],"",false,true,true]
ariaDetailsElements / invalid 1 => "THROW:TypeError"
ariaDetailsElements / after invalid 1 => [["b"],"",false,true,true]
ariaDetailsElements / invalid 2 => "THROW:TypeError"
ariaDetailsElements / after invalid 2 => [["b"],"",false,true,true]
ariaDetailsElements / invalid 3 => "THROW:TypeError"
ariaDetailsElements / after invalid 3 => [["b"],"",false,true,true]
ariaDetailsElements / invalid 4 => "THROW:TypeError"
ariaDetailsElements / after invalid 4 => [["b"],"",false,true,true]
ariaDetailsElements / invalid 5 => "THROW:TypeError"
ariaDetailsElements / after invalid 5 => [["b"],"",false,true,true]
ariaDetailsElements / invalid 6 => "THROW:TypeError"
ariaDetailsElements / after invalid 6 => [["b"],"",false,true,true]
ariaDetailsElements / invalid 7 => "THROW:TypeError"
ariaDetailsElements / after invalid 7 => [["b"],"",false,true,true]
ariaDetailsElements / invalid 8 => "THROW:TypeError"
ariaDetailsElements / after invalid 8 => [["b"],"",false,true,true]
ariaDetailsElements / getter brand => "THROW:TypeError"
ariaDetailsElements / setter brand => "THROW:TypeError"
ariaDetailsElements / custom iterable => [["a"],"",false,true,true]
ariaDetailsElements / iterable protocol => ["get iterator","call iterator","next 0","next 1"]
ariaDetailsElements / invalid iterable entry => "THROW:TypeError"
ariaDetailsElements / invalid iterable protocol => ["next"]
ariaDetailsElements / invalid iterable atomic => [["b"],"",false,true,true]
ariaDetailsElements / array custom iterator => [["a"],"",false,true,true]
ariaDetailsElements / Set iterable => [["c","b"],"",false,true,true]
ariaDetailsElements / arguments custom iterator => ["c"]
ariaDetailsElements / arguments iterable state => [["c"],"",false,true,true]
ariaDetailsElements / mapped arguments values => ["c"]
ariaDetailsElements / arguments negative length uses iterator => ["c"]
ariaDetailsElements / array iterator getter ignored => ["a"]
ariaDetailsElements / array iterator getter log => []
ariaDetailsElements / array length reread => [["a","c"],"",false,true,true]
ariaDetailsElements / array hole invalid => "THROW:TypeError"
ariaDetailsElements / array hole atomic => [["b"],"",false,true,true]
ariaDetailsElements / iterator getter throw identity => true
ariaDetailsElements / getter throw atomic => [["b"],"",false,true,true]
ariaDetailsElements / iterator failure 0 => "THROW:TypeError"
ariaDetailsElements / iterator failure atomic 0 => [["b"],"",false,true,true]
ariaDetailsElements / iterator failure 1 => "THROW:TypeError"
ariaDetailsElements / iterator failure atomic 1 => [["b"],"",false,true,true]
ariaDetailsElements / iterator failure 2 => "THROW:TypeError"
ariaDetailsElements / iterator failure atomic 2 => [["b"],"",false,true,true]
ariaDetailsElements / iterator failure 3 => "sentinel"
ariaDetailsElements / iterator failure atomic 3 => [["b"],"",false,true,true]
ariaDetailsElements / iterator failure 4 => "sentinel"
ariaDetailsElements / iterator failure atomic 4 => [["b"],"",false,true,true]
ariaDetailsElements / iterator failure 5 => "sentinel"
ariaDetailsElements / iterator failure atomic 5 => [["b"],"",false,true,true]
ariaDetailsElements / iterator failure 6 => "sentinel"
ariaDetailsElements / iterator failure atomic 6 => [["b"],"",false,true,true]
ariaDetailsElements / gc while converting iterable => [["a","c"],"",false,true,true]
ariaDetailsElements / converted wrapper survives gc => [["fresh"],37]
ariaDetailsElements / cached identity survives gc => true
ariaDetailsElements / target removed filters => [["b"],"",false,true,true]
ariaDetailsElements / old snapshot retained => ["a","b"]
ariaDetailsElements / target restored => [["a","b"],"",false,true,true]
ariaDetailsElements / shadow explicit outer and own => [["a","inner-target","b"],"",false,true,true]
ariaDetailsElements / outer filters deeper target => [["a","b"],"",false,true,true]
ariaDetailsElements / shadow IDs stay own tree => [["inner-target"],"a inner b",false,true,true]
ariaDetailsElements / nested ancestor scopes => [["a","inner-target","b","deep"],"",false,true,true]
ariaDetailsElements / nested target filtered => [["a","inner-target"],"",false,true,true]
ariaDetailsElements / source moved in => [["inner-target"],"",false,true,true]
ariaDetailsElements / source moved out => [[],"",false,true,true]
ariaDetailsElements / detached explicit own tree => [["detached","child"],"",false,true,true]
ariaDetailsElements / detached ID => [["child"],"child",false,true,true]
ariaDetailsElements / fragment filters outside => [["a"],"",false,true,true]
ariaDetailsElements / clone no explicit list => [[],"",false,true,true]
ariaDetailsElements / clone content resolves => [["b","c"],"b c",false,true,true]
ariaDetailsElements / other document filtered => [["a"],"",false,true,true]
ariaDetailsElements / adoption reveals target => [["other","a"],"",false,true,true]
ariaDetailsElements / namespace explicit http://www.w3.org/2000/svg => [["c","a"],"",false,true,true]
ariaDetailsElements / namespace IDs http://www.w3.org/2000/svg => [["b","a"],"b a",false,true,true]
ariaDetailsElements / namespace explicit http://www.w3.org/1998/Math/MathML => [["c","a"],"",false,true,true]
ariaDetailsElements / namespace IDs http://www.w3.org/1998/Math/MathML => [["b","a"],"b a",false,true,true]
ariaDetailsElements / namespace explicit urn:test => [["c","a"],"",false,true,true]
ariaDetailsElements / namespace IDs urn:test => [["b","a"],"b a",false,true,true]
ariaDetailsElements / XML IDs => [null,null,false,null,true]
ariaDetailsElements / XML explicit => [["xml-a"],"",false,true,true]
ariaDetailsElements / custom reactions => [[null,"",["b","c"]],["","",[]],["",null,null]]
ariaDetailsElements / mutation records => [["aria-details",null,null],["aria-details","",null],["aria-details","",null]]
ariaDetailsElements / style CSSOM preserves refs => [["a","b"],true,"1234567"]
ariaDetailsElements / same style preserves precision and refs => [["a","b"],true,"1234567"]
ariaDetailsElements / changed style clears precision only => [["a","b"],true,"1234570"]
ariaDetailsElements / removed style clears precision only => [["a","b"],true,"auto"]
ariaDetailsElements / restored style cannot revive old precision => [["a","b"],true,"1234570"]
ariaDetailsElements / ARIA reset preserves style precision => [["c"],false,"1234567"]
ariaErrorMessageElements / descriptor => ["function","function",true,true]
ariaErrorMessageElements / initial => [null,null,false,null,true]
ariaErrorMessageElements / attribute "" => [[],"",false,true,true]
ariaErrorMessageElements / attribute " " => [[]," ",false,true,true]
ariaErrorMessageElements / attribute "\t\n\r\f" => [[],"\t\n\r\f",false,true,true]
ariaErrorMessageElements / attribute "a" => [["a"],"a",false,true,true]
ariaErrorMessageElements / attribute "a b" => [["a","b"],"a b",false,true,true]
ariaErrorMessageElements / attribute "b a a missing b" => [["b","a","a","b"],"b a a missing b",false,true,true]
ariaErrorMessageElements / attribute " a\tb\nc\rd\fe " => [["a","b","c"]," a\tb\nc\rd\fe ",false,true,true]
ariaErrorMessageElements / attribute "a b" => [[],"a b",false,true,true]
ariaErrorMessageElements / attribute "A" => [[],"A",false,true,true]
ariaErrorMessageElements / attribute "missing" => [[],"missing",false,true,true]
ariaErrorMessageElements / unrelated identity => true
ariaErrorMessageElements / same resolved list identity => true
ariaErrorMessageElements / reorder identity => [["a","b"],["b","a"],false]
ariaErrorMessageElements / return to old contents identity => false
ariaErrorMessageElements / duplicate first => [["b"],"a",false,true,true]
ariaErrorMessageElements / duplicate removed => [["a"],"a",false,true,true]
ariaErrorMessageElements / explicit ordered duplicates => [["b","a"],"",false,true,true]
ariaErrorMessageElements / copy not assigned array => false
ariaErrorMessageElements / input mutation ignored => [["a","c"],"",false,true,true]
ariaErrorMessageElements / copy identity => true
ariaErrorMessageElements / equal assignment identity => true
ariaErrorMessageElements / explicit survives id change => [["a","c"],"",false,true,true]
ariaErrorMessageElements / explicit empty => [[],"",false,true,true]
ariaErrorMessageElements / null removes => [null,null,false,null,true]
ariaErrorMessageElements / undefined removes => [null,null,false,null,true]
ariaErrorMessageElements / attribute resets => [["b","c"],"b c",false,true,true]
ariaErrorMessageElements / same empty write resets => [[],"",false,true,true]
ariaErrorMessageElements / Attr.value resets => [["c","b"],"c b",false,true,true]
ariaErrorMessageElements / Attr.nodeValue resets => [["b"],"b",false,true,true]
ariaErrorMessageElements / setAttributeNode resets => [["c"],"c",false,true,true]
ariaErrorMessageElements / removeAttributeNode resets => [null,null,false,null,true]
ariaErrorMessageElements / toggle removes => [null,null,false,null,true]
ariaErrorMessageElements / foreign namespace preserves => [["a"],"",false,true,true]
ariaErrorMessageElements / foreign removal preserves => [["a"],"",false,true,true]
ariaErrorMessageElements / null namespace resets => [["b"],"b",false,true,true]
ariaErrorMessageElements / freeze details => [true,true,false,false,false]
ariaErrorMessageElements / frozen push => "THROW:TypeError"
ariaErrorMessageElements / frozen index strict => "THROW:TypeError"
ariaErrorMessageElements / frozen length strict => "THROW:TypeError"
ariaErrorMessageElements / frozen defineProperty => "THROW:TypeError"
ariaErrorMessageElements / invalid 0 => "THROW:TypeError"
ariaErrorMessageElements / after invalid 0 => [["b"],"",false,true,true]
ariaErrorMessageElements / invalid 1 => "THROW:TypeError"
ariaErrorMessageElements / after invalid 1 => [["b"],"",false,true,true]
ariaErrorMessageElements / invalid 2 => "THROW:TypeError"
ariaErrorMessageElements / after invalid 2 => [["b"],"",false,true,true]
ariaErrorMessageElements / invalid 3 => "THROW:TypeError"
ariaErrorMessageElements / after invalid 3 => [["b"],"",false,true,true]
ariaErrorMessageElements / invalid 4 => "THROW:TypeError"
ariaErrorMessageElements / after invalid 4 => [["b"],"",false,true,true]
ariaErrorMessageElements / invalid 5 => "THROW:TypeError"
ariaErrorMessageElements / after invalid 5 => [["b"],"",false,true,true]
ariaErrorMessageElements / invalid 6 => "THROW:TypeError"
ariaErrorMessageElements / after invalid 6 => [["b"],"",false,true,true]
ariaErrorMessageElements / invalid 7 => "THROW:TypeError"
ariaErrorMessageElements / after invalid 7 => [["b"],"",false,true,true]
ariaErrorMessageElements / invalid 8 => "THROW:TypeError"
ariaErrorMessageElements / after invalid 8 => [["b"],"",false,true,true]
ariaErrorMessageElements / getter brand => "THROW:TypeError"
ariaErrorMessageElements / setter brand => "THROW:TypeError"
ariaErrorMessageElements / custom iterable => [["a"],"",false,true,true]
ariaErrorMessageElements / iterable protocol => ["get iterator","call iterator","next 0","next 1"]
ariaErrorMessageElements / invalid iterable entry => "THROW:TypeError"
ariaErrorMessageElements / invalid iterable protocol => ["next"]
ariaErrorMessageElements / invalid iterable atomic => [["b"],"",false,true,true]
ariaErrorMessageElements / array custom iterator => [["a"],"",false,true,true]
ariaErrorMessageElements / Set iterable => [["c","b"],"",false,true,true]
ariaErrorMessageElements / arguments custom iterator => ["c"]
ariaErrorMessageElements / arguments iterable state => [["c"],"",false,true,true]
ariaErrorMessageElements / mapped arguments values => ["c"]
ariaErrorMessageElements / arguments negative length uses iterator => ["c"]
ariaErrorMessageElements / array iterator getter ignored => ["a"]
ariaErrorMessageElements / array iterator getter log => []
ariaErrorMessageElements / array length reread => [["a","c"],"",false,true,true]
ariaErrorMessageElements / array hole invalid => "THROW:TypeError"
ariaErrorMessageElements / array hole atomic => [["b"],"",false,true,true]
ariaErrorMessageElements / iterator getter throw identity => true
ariaErrorMessageElements / getter throw atomic => [["b"],"",false,true,true]
ariaErrorMessageElements / iterator failure 0 => "THROW:TypeError"
ariaErrorMessageElements / iterator failure atomic 0 => [["b"],"",false,true,true]
ariaErrorMessageElements / iterator failure 1 => "THROW:TypeError"
ariaErrorMessageElements / iterator failure atomic 1 => [["b"],"",false,true,true]
ariaErrorMessageElements / iterator failure 2 => "THROW:TypeError"
ariaErrorMessageElements / iterator failure atomic 2 => [["b"],"",false,true,true]
ariaErrorMessageElements / iterator failure 3 => "sentinel"
ariaErrorMessageElements / iterator failure atomic 3 => [["b"],"",false,true,true]
ariaErrorMessageElements / iterator failure 4 => "sentinel"
ariaErrorMessageElements / iterator failure atomic 4 => [["b"],"",false,true,true]
ariaErrorMessageElements / iterator failure 5 => "sentinel"
ariaErrorMessageElements / iterator failure atomic 5 => [["b"],"",false,true,true]
ariaErrorMessageElements / iterator failure 6 => "sentinel"
ariaErrorMessageElements / iterator failure atomic 6 => [["b"],"",false,true,true]
ariaErrorMessageElements / gc while converting iterable => [["a","c"],"",false,true,true]
ariaErrorMessageElements / converted wrapper survives gc => [["fresh"],37]
ariaErrorMessageElements / cached identity survives gc => true
ariaErrorMessageElements / target removed filters => [["b"],"",false,true,true]
ariaErrorMessageElements / old snapshot retained => ["a","b"]
ariaErrorMessageElements / target restored => [["a","b"],"",false,true,true]
ariaErrorMessageElements / shadow explicit outer and own => [["a","inner-target","b"],"",false,true,true]
ariaErrorMessageElements / outer filters deeper target => [["a","b"],"",false,true,true]
ariaErrorMessageElements / shadow IDs stay own tree => [["inner-target"],"a inner b",false,true,true]
ariaErrorMessageElements / nested ancestor scopes => [["a","inner-target","b","deep"],"",false,true,true]
ariaErrorMessageElements / nested target filtered => [["a","inner-target"],"",false,true,true]
ariaErrorMessageElements / source moved in => [["inner-target"],"",false,true,true]
ariaErrorMessageElements / source moved out => [[],"",false,true,true]
ariaErrorMessageElements / detached explicit own tree => [["detached","child"],"",false,true,true]
ariaErrorMessageElements / detached ID => [["child"],"child",false,true,true]
ariaErrorMessageElements / fragment filters outside => [["a"],"",false,true,true]
ariaErrorMessageElements / clone no explicit list => [[],"",false,true,true]
ariaErrorMessageElements / clone content resolves => [["b","c"],"b c",false,true,true]
ariaErrorMessageElements / other document filtered => [["a"],"",false,true,true]
ariaErrorMessageElements / adoption reveals target => [["other","a"],"",false,true,true]
ariaErrorMessageElements / namespace explicit http://www.w3.org/2000/svg => [["c","a"],"",false,true,true]
ariaErrorMessageElements / namespace IDs http://www.w3.org/2000/svg => [["b","a"],"b a",false,true,true]
ariaErrorMessageElements / namespace explicit http://www.w3.org/1998/Math/MathML => [["c","a"],"",false,true,true]
ariaErrorMessageElements / namespace IDs http://www.w3.org/1998/Math/MathML => [["b","a"],"b a",false,true,true]
ariaErrorMessageElements / namespace explicit urn:test => [["c","a"],"",false,true,true]
ariaErrorMessageElements / namespace IDs urn:test => [["b","a"],"b a",false,true,true]
ariaErrorMessageElements / XML IDs => [null,null,false,null,true]
ariaErrorMessageElements / XML explicit => [["xml-a"],"",false,true,true]
ariaErrorMessageElements / custom reactions => [[null,"",["b","c"]],["","",[]],["",null,null]]
ariaErrorMessageElements / mutation records => [["aria-errormessage",null,null],["aria-errormessage","",null],["aria-errormessage","",null]]
ariaErrorMessageElements / style CSSOM preserves refs => [["a","b"],true,"1234567"]
ariaErrorMessageElements / same style preserves precision and refs => [["a","b"],true,"1234567"]
ariaErrorMessageElements / changed style clears precision only => [["a","b"],true,"1234570"]
ariaErrorMessageElements / removed style clears precision only => [["a","b"],true,"auto"]
ariaErrorMessageElements / restored style cannot revive old precision => [["a","b"],true,"1234570"]
ariaErrorMessageElements / ARIA reset preserves style precision => [["c"],false,"1234567"]
ariaFlowToElements / descriptor => ["function","function",true,true]
ariaFlowToElements / initial => [null,null,false,null,true]
ariaFlowToElements / attribute "" => [[],"",false,true,true]
ariaFlowToElements / attribute " " => [[]," ",false,true,true]
ariaFlowToElements / attribute "\t\n\r\f" => [[],"\t\n\r\f",false,true,true]
ariaFlowToElements / attribute "a" => [["a"],"a",false,true,true]
ariaFlowToElements / attribute "a b" => [["a","b"],"a b",false,true,true]
ariaFlowToElements / attribute "b a a missing b" => [["b","a","a","b"],"b a a missing b",false,true,true]
ariaFlowToElements / attribute " a\tb\nc\rd\fe " => [["a","b","c"]," a\tb\nc\rd\fe ",false,true,true]
ariaFlowToElements / attribute "a b" => [[],"a b",false,true,true]
ariaFlowToElements / attribute "A" => [[],"A",false,true,true]
ariaFlowToElements / attribute "missing" => [[],"missing",false,true,true]
ariaFlowToElements / unrelated identity => true
ariaFlowToElements / same resolved list identity => true
ariaFlowToElements / reorder identity => [["a","b"],["b","a"],false]
ariaFlowToElements / return to old contents identity => false
ariaFlowToElements / duplicate first => [["b"],"a",false,true,true]
ariaFlowToElements / duplicate removed => [["a"],"a",false,true,true]
ariaFlowToElements / explicit ordered duplicates => [["b","a"],"",false,true,true]
ariaFlowToElements / copy not assigned array => false
ariaFlowToElements / input mutation ignored => [["a","c"],"",false,true,true]
ariaFlowToElements / copy identity => true
ariaFlowToElements / equal assignment identity => true
ariaFlowToElements / explicit survives id change => [["a","c"],"",false,true,true]
ariaFlowToElements / explicit empty => [[],"",false,true,true]
ariaFlowToElements / null removes => [null,null,false,null,true]
ariaFlowToElements / undefined removes => [null,null,false,null,true]
ariaFlowToElements / attribute resets => [["b","c"],"b c",false,true,true]
ariaFlowToElements / same empty write resets => [[],"",false,true,true]
ariaFlowToElements / Attr.value resets => [["c","b"],"c b",false,true,true]
ariaFlowToElements / Attr.nodeValue resets => [["b"],"b",false,true,true]
ariaFlowToElements / setAttributeNode resets => [["c"],"c",false,true,true]
ariaFlowToElements / removeAttributeNode resets => [null,null,false,null,true]
ariaFlowToElements / toggle removes => [null,null,false,null,true]
ariaFlowToElements / foreign namespace preserves => [["a"],"",false,true,true]
ariaFlowToElements / foreign removal preserves => [["a"],"",false,true,true]
ariaFlowToElements / null namespace resets => [["b"],"b",false,true,true]
ariaFlowToElements / freeze details => [true,true,false,false,false]
ariaFlowToElements / frozen push => "THROW:TypeError"
ariaFlowToElements / frozen index strict => "THROW:TypeError"
ariaFlowToElements / frozen length strict => "THROW:TypeError"
ariaFlowToElements / frozen defineProperty => "THROW:TypeError"
ariaFlowToElements / invalid 0 => "THROW:TypeError"
ariaFlowToElements / after invalid 0 => [["b"],"",false,true,true]
ariaFlowToElements / invalid 1 => "THROW:TypeError"
ariaFlowToElements / after invalid 1 => [["b"],"",false,true,true]
ariaFlowToElements / invalid 2 => "THROW:TypeError"
ariaFlowToElements / after invalid 2 => [["b"],"",false,true,true]
ariaFlowToElements / invalid 3 => "THROW:TypeError"
ariaFlowToElements / after invalid 3 => [["b"],"",false,true,true]
ariaFlowToElements / invalid 4 => "THROW:TypeError"
ariaFlowToElements / after invalid 4 => [["b"],"",false,true,true]
ariaFlowToElements / invalid 5 => "THROW:TypeError"
ariaFlowToElements / after invalid 5 => [["b"],"",false,true,true]
ariaFlowToElements / invalid 6 => "THROW:TypeError"
ariaFlowToElements / after invalid 6 => [["b"],"",false,true,true]
ariaFlowToElements / invalid 7 => "THROW:TypeError"
ariaFlowToElements / after invalid 7 => [["b"],"",false,true,true]
ariaFlowToElements / invalid 8 => "THROW:TypeError"
ariaFlowToElements / after invalid 8 => [["b"],"",false,true,true]
ariaFlowToElements / getter brand => "THROW:TypeError"
ariaFlowToElements / setter brand => "THROW:TypeError"
ariaFlowToElements / custom iterable => [["a"],"",false,true,true]
ariaFlowToElements / iterable protocol => ["get iterator","call iterator","next 0","next 1"]
ariaFlowToElements / invalid iterable entry => "THROW:TypeError"
ariaFlowToElements / invalid iterable protocol => ["next"]
ariaFlowToElements / invalid iterable atomic => [["b"],"",false,true,true]
ariaFlowToElements / array custom iterator => [["a"],"",false,true,true]
ariaFlowToElements / Set iterable => [["c","b"],"",false,true,true]
ariaFlowToElements / arguments custom iterator => ["c"]
ariaFlowToElements / arguments iterable state => [["c"],"",false,true,true]
ariaFlowToElements / mapped arguments values => ["c"]
ariaFlowToElements / arguments negative length uses iterator => ["c"]
ariaFlowToElements / array iterator getter ignored => ["a"]
ariaFlowToElements / array iterator getter log => []
ariaFlowToElements / array length reread => [["a","c"],"",false,true,true]
ariaFlowToElements / array hole invalid => "THROW:TypeError"
ariaFlowToElements / array hole atomic => [["b"],"",false,true,true]
ariaFlowToElements / iterator getter throw identity => true
ariaFlowToElements / getter throw atomic => [["b"],"",false,true,true]
ariaFlowToElements / iterator failure 0 => "THROW:TypeError"
ariaFlowToElements / iterator failure atomic 0 => [["b"],"",false,true,true]
ariaFlowToElements / iterator failure 1 => "THROW:TypeError"
ariaFlowToElements / iterator failure atomic 1 => [["b"],"",false,true,true]
ariaFlowToElements / iterator failure 2 => "THROW:TypeError"
ariaFlowToElements / iterator failure atomic 2 => [["b"],"",false,true,true]
ariaFlowToElements / iterator failure 3 => "sentinel"
ariaFlowToElements / iterator failure atomic 3 => [["b"],"",false,true,true]
ariaFlowToElements / iterator failure 4 => "sentinel"
ariaFlowToElements / iterator failure atomic 4 => [["b"],"",false,true,true]
ariaFlowToElements / iterator failure 5 => "sentinel"
ariaFlowToElements / iterator failure atomic 5 => [["b"],"",false,true,true]
ariaFlowToElements / iterator failure 6 => "sentinel"
ariaFlowToElements / iterator failure atomic 6 => [["b"],"",false,true,true]
ariaFlowToElements / gc while converting iterable => [["a","c"],"",false,true,true]
ariaFlowToElements / converted wrapper survives gc => [["fresh"],37]
ariaFlowToElements / cached identity survives gc => true
ariaFlowToElements / target removed filters => [["b"],"",false,true,true]
ariaFlowToElements / old snapshot retained => ["a","b"]
ariaFlowToElements / target restored => [["a","b"],"",false,true,true]
ariaFlowToElements / shadow explicit outer and own => [["a","inner-target","b"],"",false,true,true]
ariaFlowToElements / outer filters deeper target => [["a","b"],"",false,true,true]
ariaFlowToElements / shadow IDs stay own tree => [["inner-target"],"a inner b",false,true,true]
ariaFlowToElements / nested ancestor scopes => [["a","inner-target","b","deep"],"",false,true,true]
ariaFlowToElements / nested target filtered => [["a","inner-target"],"",false,true,true]
ariaFlowToElements / source moved in => [["inner-target"],"",false,true,true]
ariaFlowToElements / source moved out => [[],"",false,true,true]
ariaFlowToElements / detached explicit own tree => [["detached","child"],"",false,true,true]
ariaFlowToElements / detached ID => [["child"],"child",false,true,true]
ariaFlowToElements / fragment filters outside => [["a"],"",false,true,true]
ariaFlowToElements / clone no explicit list => [[],"",false,true,true]
ariaFlowToElements / clone content resolves => [["b","c"],"b c",false,true,true]
ariaFlowToElements / other document filtered => [["a"],"",false,true,true]
ariaFlowToElements / adoption reveals target => [["other","a"],"",false,true,true]
ariaFlowToElements / namespace explicit http://www.w3.org/2000/svg => [["c","a"],"",false,true,true]
ariaFlowToElements / namespace IDs http://www.w3.org/2000/svg => [["b","a"],"b a",false,true,true]
ariaFlowToElements / namespace explicit http://www.w3.org/1998/Math/MathML => [["c","a"],"",false,true,true]
ariaFlowToElements / namespace IDs http://www.w3.org/1998/Math/MathML => [["b","a"],"b a",false,true,true]
ariaFlowToElements / namespace explicit urn:test => [["c","a"],"",false,true,true]
ariaFlowToElements / namespace IDs urn:test => [["b","a"],"b a",false,true,true]
ariaFlowToElements / XML IDs => [null,null,false,null,true]
ariaFlowToElements / XML explicit => [["xml-a"],"",false,true,true]
ariaFlowToElements / custom reactions => [[null,"",["b","c"]],["","",[]],["",null,null]]
ariaFlowToElements / mutation records => [["aria-flowto",null,null],["aria-flowto","",null],["aria-flowto","",null]]
ariaFlowToElements / style CSSOM preserves refs => [["a","b"],true,"1234567"]
ariaFlowToElements / same style preserves precision and refs => [["a","b"],true,"1234567"]
ariaFlowToElements / changed style clears precision only => [["a","b"],true,"1234570"]
ariaFlowToElements / removed style clears precision only => [["a","b"],true,"auto"]
ariaFlowToElements / restored style cannot revive old precision => [["a","b"],true,"1234570"]
ariaFlowToElements / ARIA reset preserves style precision => [["c"],false,"1234567"]
ariaLabelledByElements / descriptor => ["function","function",true,true]
ariaLabelledByElements / initial => [null,null,false,null,true]
ariaLabelledByElements / attribute "" => [[],"",false,true,true]
ariaLabelledByElements / attribute " " => [[]," ",false,true,true]
ariaLabelledByElements / attribute "\t\n\r\f" => [[],"\t\n\r\f",false,true,true]
ariaLabelledByElements / attribute "a" => [["a"],"a",false,true,true]
ariaLabelledByElements / attribute "a b" => [["a","b"],"a b",false,true,true]
ariaLabelledByElements / attribute "b a a missing b" => [["b","a","a","b"],"b a a missing b",false,true,true]
ariaLabelledByElements / attribute " a\tb\nc\rd\fe " => [["a","b","c"]," a\tb\nc\rd\fe ",false,true,true]
ariaLabelledByElements / attribute "a b" => [[],"a b",false,true,true]
ariaLabelledByElements / attribute "A" => [[],"A",false,true,true]
ariaLabelledByElements / attribute "missing" => [[],"missing",false,true,true]
ariaLabelledByElements / unrelated identity => true
ariaLabelledByElements / same resolved list identity => true
ariaLabelledByElements / reorder identity => [["a","b"],["b","a"],false]
ariaLabelledByElements / return to old contents identity => false
ariaLabelledByElements / duplicate first => [["b"],"a",false,true,true]
ariaLabelledByElements / duplicate removed => [["a"],"a",false,true,true]
ariaLabelledByElements / explicit ordered duplicates => [["b","a"],"",false,true,true]
ariaLabelledByElements / copy not assigned array => false
ariaLabelledByElements / input mutation ignored => [["a","c"],"",false,true,true]
ariaLabelledByElements / copy identity => true
ariaLabelledByElements / equal assignment identity => true
ariaLabelledByElements / explicit survives id change => [["a","c"],"",false,true,true]
ariaLabelledByElements / explicit empty => [[],"",false,true,true]
ariaLabelledByElements / null removes => [null,null,false,null,true]
ariaLabelledByElements / undefined removes => [null,null,false,null,true]
ariaLabelledByElements / attribute resets => [["b","c"],"b c",false,true,true]
ariaLabelledByElements / same empty write resets => [[],"",false,true,true]
ariaLabelledByElements / Attr.value resets => [["c","b"],"c b",false,true,true]
ariaLabelledByElements / Attr.nodeValue resets => [["b"],"b",false,true,true]
ariaLabelledByElements / setAttributeNode resets => [["c"],"c",false,true,true]
ariaLabelledByElements / removeAttributeNode resets => [null,null,false,null,true]
ariaLabelledByElements / toggle removes => [null,null,false,null,true]
ariaLabelledByElements / foreign namespace preserves => [["a"],"",false,true,true]
ariaLabelledByElements / foreign removal preserves => [["a"],"",false,true,true]
ariaLabelledByElements / null namespace resets => [["b"],"b",false,true,true]
ariaLabelledByElements / freeze details => [true,true,false,false,false]
ariaLabelledByElements / frozen push => "THROW:TypeError"
ariaLabelledByElements / frozen index strict => "THROW:TypeError"
ariaLabelledByElements / frozen length strict => "THROW:TypeError"
ariaLabelledByElements / frozen defineProperty => "THROW:TypeError"
ariaLabelledByElements / invalid 0 => "THROW:TypeError"
ariaLabelledByElements / after invalid 0 => [["b"],"",false,true,true]
ariaLabelledByElements / invalid 1 => "THROW:TypeError"
ariaLabelledByElements / after invalid 1 => [["b"],"",false,true,true]
ariaLabelledByElements / invalid 2 => "THROW:TypeError"
ariaLabelledByElements / after invalid 2 => [["b"],"",false,true,true]
ariaLabelledByElements / invalid 3 => "THROW:TypeError"
ariaLabelledByElements / after invalid 3 => [["b"],"",false,true,true]
ariaLabelledByElements / invalid 4 => "THROW:TypeError"
ariaLabelledByElements / after invalid 4 => [["b"],"",false,true,true]
ariaLabelledByElements / invalid 5 => "THROW:TypeError"
ariaLabelledByElements / after invalid 5 => [["b"],"",false,true,true]
ariaLabelledByElements / invalid 6 => "THROW:TypeError"
ariaLabelledByElements / after invalid 6 => [["b"],"",false,true,true]
ariaLabelledByElements / invalid 7 => "THROW:TypeError"
ariaLabelledByElements / after invalid 7 => [["b"],"",false,true,true]
ariaLabelledByElements / invalid 8 => "THROW:TypeError"
ariaLabelledByElements / after invalid 8 => [["b"],"",false,true,true]
ariaLabelledByElements / getter brand => "THROW:TypeError"
ariaLabelledByElements / setter brand => "THROW:TypeError"
ariaLabelledByElements / custom iterable => [["a"],"",false,true,true]
ariaLabelledByElements / iterable protocol => ["get iterator","call iterator","next 0","next 1"]
ariaLabelledByElements / invalid iterable entry => "THROW:TypeError"
ariaLabelledByElements / invalid iterable protocol => ["next"]
ariaLabelledByElements / invalid iterable atomic => [["b"],"",false,true,true]
ariaLabelledByElements / array custom iterator => [["a"],"",false,true,true]
ariaLabelledByElements / Set iterable => [["c","b"],"",false,true,true]
ariaLabelledByElements / arguments custom iterator => ["c"]
ariaLabelledByElements / arguments iterable state => [["c"],"",false,true,true]
ariaLabelledByElements / mapped arguments values => ["c"]
ariaLabelledByElements / arguments negative length uses iterator => ["c"]
ariaLabelledByElements / array iterator getter ignored => ["a"]
ariaLabelledByElements / array iterator getter log => []
ariaLabelledByElements / array length reread => [["a","c"],"",false,true,true]
ariaLabelledByElements / array hole invalid => "THROW:TypeError"
ariaLabelledByElements / array hole atomic => [["b"],"",false,true,true]
ariaLabelledByElements / iterator getter throw identity => true
ariaLabelledByElements / getter throw atomic => [["b"],"",false,true,true]
ariaLabelledByElements / iterator failure 0 => "THROW:TypeError"
ariaLabelledByElements / iterator failure atomic 0 => [["b"],"",false,true,true]
ariaLabelledByElements / iterator failure 1 => "THROW:TypeError"
ariaLabelledByElements / iterator failure atomic 1 => [["b"],"",false,true,true]
ariaLabelledByElements / iterator failure 2 => "THROW:TypeError"
ariaLabelledByElements / iterator failure atomic 2 => [["b"],"",false,true,true]
ariaLabelledByElements / iterator failure 3 => "sentinel"
ariaLabelledByElements / iterator failure atomic 3 => [["b"],"",false,true,true]
ariaLabelledByElements / iterator failure 4 => "sentinel"
ariaLabelledByElements / iterator failure atomic 4 => [["b"],"",false,true,true]
ariaLabelledByElements / iterator failure 5 => "sentinel"
ariaLabelledByElements / iterator failure atomic 5 => [["b"],"",false,true,true]
ariaLabelledByElements / iterator failure 6 => "sentinel"
ariaLabelledByElements / iterator failure atomic 6 => [["b"],"",false,true,true]
ariaLabelledByElements / gc while converting iterable => [["a","c"],"",false,true,true]
ariaLabelledByElements / converted wrapper survives gc => [["fresh"],37]
ariaLabelledByElements / cached identity survives gc => true
ariaLabelledByElements / target removed filters => [["b"],"",false,true,true]
ariaLabelledByElements / old snapshot retained => ["a","b"]
ariaLabelledByElements / target restored => [["a","b"],"",false,true,true]
ariaLabelledByElements / shadow explicit outer and own => [["a","inner-target","b"],"",false,true,true]
ariaLabelledByElements / outer filters deeper target => [["a","b"],"",false,true,true]
ariaLabelledByElements / shadow IDs stay own tree => [["inner-target"],"a inner b",false,true,true]
ariaLabelledByElements / nested ancestor scopes => [["a","inner-target","b","deep"],"",false,true,true]
ariaLabelledByElements / nested target filtered => [["a","inner-target"],"",false,true,true]
ariaLabelledByElements / source moved in => [["inner-target"],"",false,true,true]
ariaLabelledByElements / source moved out => [[],"",false,true,true]
ariaLabelledByElements / detached explicit own tree => [["detached","child"],"",false,true,true]
ariaLabelledByElements / detached ID => [["child"],"child",false,true,true]
ariaLabelledByElements / fragment filters outside => [["a"],"",false,true,true]
ariaLabelledByElements / clone no explicit list => [[],"",false,true,true]
ariaLabelledByElements / clone content resolves => [["b","c"],"b c",false,true,true]
ariaLabelledByElements / other document filtered => [["a"],"",false,true,true]
ariaLabelledByElements / adoption reveals target => [["other","a"],"",false,true,true]
ariaLabelledByElements / namespace explicit http://www.w3.org/2000/svg => [["c","a"],"",false,true,true]
ariaLabelledByElements / namespace IDs http://www.w3.org/2000/svg => [["b","a"],"b a",false,true,true]
ariaLabelledByElements / namespace explicit http://www.w3.org/1998/Math/MathML => [["c","a"],"",false,true,true]
ariaLabelledByElements / namespace IDs http://www.w3.org/1998/Math/MathML => [["b","a"],"b a",false,true,true]
ariaLabelledByElements / namespace explicit urn:test => [["c","a"],"",false,true,true]
ariaLabelledByElements / namespace IDs urn:test => [["b","a"],"b a",false,true,true]
ariaLabelledByElements / XML IDs => [null,null,false,null,true]
ariaLabelledByElements / XML explicit => [["xml-a"],"",false,true,true]
ariaLabelledByElements / custom reactions => [[null,"",["b","c"]],["","",[]],["",null,null]]
ariaLabelledByElements / mutation records => [["aria-labelledby",null,null],["aria-labelledby","",null],["aria-labelledby","",null]]
ariaLabelledByElements / style CSSOM preserves refs => [["a","b"],true,"1234567"]
ariaLabelledByElements / same style preserves precision and refs => [["a","b"],true,"1234567"]
ariaLabelledByElements / changed style clears precision only => [["a","b"],true,"1234570"]
ariaLabelledByElements / removed style clears precision only => [["a","b"],true,"auto"]
ariaLabelledByElements / restored style cannot revive old precision => [["a","b"],true,"1234570"]
ariaLabelledByElements / ARIA reset preserves style precision => [["c"],false,"1234567"]
independent / owns stays absent => [false,"undefined"]
independent / nonstandard spelling absent => false
independent / all states => ["two","one","two","one","two","one"]
independent / no alias => true
independent / attribute ariaControlsElements => [["one,two,one",false],["one",true],["two",true],["one",true],["two",true],["one",true]]
independent / attribute ariaDescribedByElements => [["two",true],["one,two,one",false],["two",true],["one",true],["two",true],["one",true]]
independent / attribute ariaDetailsElements => [["two",true],["one",true],["one,two,one",false],["one",true],["two",true],["one",true]]
independent / attribute ariaErrorMessageElements => [["two",true],["one",true],["two",true],["one,two,one",false],["two",true],["one",true]]
independent / attribute ariaFlowToElements => [["two",true],["one",true],["two",true],["one",true],["one,two,one",false],["one",true]]
independent / attribute ariaLabelledByElements => [["two",true],["one",true],["two",true],["one",true],["two",true],["one,two,one",false]]
independent / remove ariaControlsElements => ["null","one","two","one","two","one"]
independent / remove ariaDescribedByElements => ["null","null","two","one","two","one"]
independent / remove ariaDetailsElements => ["null","null","null","one","two","one"]
independent / remove ariaErrorMessageElements => ["null","null","null","null","two","one"]
independent / remove ariaFlowToElements => ["null","null","null","null","null","one"]
independent / remove ariaLabelledByElements => ["null","null","null","null","null","null"]
independent / tree move replaces caches => [[false,true],[false,true],[false,true],[false,true],[false,true],[false,true]])EXPECTED";
    if (actual != expected) std::cerr << "ARIA array snapshots:\n" << actual << "\n";
    assert(actual == expected);

    using Relationship = Element::AriaReferenceArray;
    for (std::size_t i = 0; i < Element::aria_reference_array_count; ++i) {
        const auto relationship = static_cast<Relationship>(i);
        auto source = std::make_shared<Element>("div");
        std::weak_ptr<Element> target_weak;
        {
            auto target = std::make_shared<Element>("p");
            target_weak = target;
            std::vector<std::shared_ptr<Element>> input{target};
            source->set_aria_reference_elements(relationship, &input);
        }
        assert(target_weak.expired());
        std::vector<std::shared_ptr<Element>> out;
        assert(source->aria_reference_elements(relationship, out) && out.empty());
        source->set_aria_reference_elements(relationship, nullptr);
        assert(!source->aria_reference_elements(relationship, out) && out.empty());
    }
    std::weak_ptr<Element> weak_self;
    {
        auto self = std::make_shared<Element>("div");
        weak_self = self;
        std::vector<std::shared_ptr<Element>> input{self, self};
        for (std::size_t i = 0; i < Element::aria_reference_array_count; ++i) {
            self->set_aria_reference_elements(static_cast<Relationship>(i), &input);
        }
        self->set_aria_active_descendant_element(self);
        for (std::size_t i = 0; i < Element::aria_reference_array_count; ++i) {
            const auto relationship = static_cast<Relationship>(i);
            std::vector<std::shared_ptr<Element>> out;
            assert(self->aria_reference_elements(relationship, out) && out.size() == 1 && out[0] == self);
            self->set_attribute_ns("", Element::aria_reference_array_attribute(relationship), "");
            assert(self->aria_reference_elements(relationship, out) && out.empty());
            assert(self->aria_active_descendant_element() == self);
        }
    }
    assert(weak_self.expired());
}
