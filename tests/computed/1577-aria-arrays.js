function OUT(s) { console.log(s); }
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
output1577.forEach(OUT);
