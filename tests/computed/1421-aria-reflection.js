function OUT(s) { console.log(s); }
// WAI-ARIA ARIAMixin DOMString? members; independent of the engine table.
// Keep raw spellings and values: these properties do not validate ARIA tokens.
function ariaReflection1421() {
  var result = [];
  function line(q, value) { result.push(q + ' => ' + JSON.stringify(value)); }
  function attempt(f) { try { return f(); } catch (e) { return 'THROW:' + e.name; } }
  var pairs = [
  [
    "role",
    "role"
  ],
  [
    "ariaAtomic",
    "aria-atomic"
  ],
  [
    "ariaAutoComplete",
    "aria-autocomplete"
  ],
  [
    "ariaBrailleLabel",
    "aria-braillelabel"
  ],
  [
    "ariaBrailleRoleDescription",
    "aria-brailleroledescription"
  ],
  [
    "ariaBusy",
    "aria-busy"
  ],
  [
    "ariaChecked",
    "aria-checked"
  ],
  [
    "ariaColCount",
    "aria-colcount"
  ],
  [
    "ariaColIndex",
    "aria-colindex"
  ],
  [
    "ariaColIndexText",
    "aria-colindextext"
  ],
  [
    "ariaColSpan",
    "aria-colspan"
  ],
  [
    "ariaCurrent",
    "aria-current"
  ],
  [
    "ariaDescription",
    "aria-description"
  ],
  [
    "ariaDisabled",
    "aria-disabled"
  ],
  [
    "ariaExpanded",
    "aria-expanded"
  ],
  [
    "ariaHasPopup",
    "aria-haspopup"
  ],
  [
    "ariaHidden",
    "aria-hidden"
  ],
  [
    "ariaInvalid",
    "aria-invalid"
  ],
  [
    "ariaKeyShortcuts",
    "aria-keyshortcuts"
  ],
  [
    "ariaLabel",
    "aria-label"
  ],
  [
    "ariaLevel",
    "aria-level"
  ],
  [
    "ariaLive",
    "aria-live"
  ],
  [
    "ariaModal",
    "aria-modal"
  ],
  [
    "ariaMultiLine",
    "aria-multiline"
  ],
  [
    "ariaMultiSelectable",
    "aria-multiselectable"
  ],
  [
    "ariaOrientation",
    "aria-orientation"
  ],
  [
    "ariaPlaceholder",
    "aria-placeholder"
  ],
  [
    "ariaPosInSet",
    "aria-posinset"
  ],
  [
    "ariaPressed",
    "aria-pressed"
  ],
  [
    "ariaReadOnly",
    "aria-readonly"
  ],
  [
    "ariaRelevant",
    "aria-relevant"
  ],
  [
    "ariaRequired",
    "aria-required"
  ],
  [
    "ariaRoleDescription",
    "aria-roledescription"
  ],
  [
    "ariaRowCount",
    "aria-rowcount"
  ],
  [
    "ariaRowIndex",
    "aria-rowindex"
  ],
  [
    "ariaRowIndexText",
    "aria-rowindextext"
  ],
  [
    "ariaRowSpan",
    "aria-rowspan"
  ],
  [
    "ariaSelected",
    "aria-selected"
  ],
  [
    "ariaSetSize",
    "aria-setsize"
  ],
  [
    "ariaSort",
    "aria-sort"
  ],
  [
    "ariaValueMax",
    "aria-valuemax"
  ],
  [
    "ariaValueMin",
    "aria-valuemin"
  ],
  [
    "ariaValueNow",
    "aria-valuenow"
  ],
  [
    "ariaValueText",
    "aria-valuetext"
  ]
];
  var kinds = ['html', 'svg', 'math', 'xml'];
  function element(kind) {
    if (kind === 'html') return document.createElement('div');
    if (kind === 'svg') return document.createElementNS('http://www.w3.org/2000/svg', 'g');
    if (kind === 'math') return document.createElementNS('http://www.w3.org/1998/Math/MathML', 'mi');
    return document.implementation.createDocument('urn:aria-test', 'Root', null).documentElement;
  }
  for (var k = 0; k < kinds.length; k++) {
    for (var i = 0; i < pairs.length; i++) {
      var prop = pairs[i][0], attr = pairs[i][1], el = element(kinds[k]), answers = [];
      answers.push(el[prop], prop in el, el.hasAttribute(attr));
      el.setAttribute(attr, ' MiXeD tokens  '); answers.push(el[prop]);
      el[prop] = ' Raw INVALID '; answers.push(el.getAttribute(attr));
      el[prop] = false; answers.push(el[prop], el.getAttribute(attr));
      el[prop] = 17.5; answers.push(el[prop], el.getAttribute(attr));
      el[prop] = ''; answers.push(el[prop], el.hasAttribute(attr));
      el[prop] = null; answers.push(el[prop], el.hasAttribute(attr));
      el.setAttribute(attr, 'again'); el[prop] = undefined;
      answers.push(el[prop], el.hasAttribute(attr));
      el.setAttribute(attr, 'retained');
      answers.push(attempt(function(){ el[prop] = Symbol('invalid'); return 'accepted'; }), el.getAttribute(attr));
      el.removeAttribute(attr); answers.push(el[prop]);
      answers.push(Object.prototype.hasOwnProperty.call(el, prop));
      line(kinds[k] + ':' + prop, answers);
    }
  }
  for (var j=0; j<pairs.length; j++) {
    var p=pairs[j][0], d=Object.getOwnPropertyDescriptor(Element.prototype,p);
    line('descriptor:'+p, d ? [typeof d.get, typeof d.set,d.get.length,d.set.length,d.enumerable,d.configurable,
      attempt(function(){return d.get.call({});}),attempt(function(){d.set.call({},'x');return 'accepted';})] : 'missing');
  }
  // Namespace collisions must not make the reflection see or mutate a
  // namespaced attribute with the same qualified or local name.
  for (var n=0;n<2;n++) {
    var key=n?'role':'ariaLabel', name=n?'role':'aria-label', e=element('svg');
    e.setAttributeNS('urn:other',name,'foreign');
    line('namespace:'+key+':foreign-only',e[key]);
    e[key]='local';
    line('namespace:'+key+':set',[e[key],e.getAttributeNS(null,name),e.getAttributeNS('urn:other',name),e.attributes.length]);
    e[key]=null;
    line('namespace:'+key+':remove',[e[key],e.getAttributeNS('urn:other',name),e.attributes.length]);
  }
  var e=element('xml');
  e.setAttribute('ARIA-LABEL','upper'); e.ariaLabel='lower';
  line('xml:case',[e.getAttribute('ARIA-LABEL'),e.getAttribute('aria-label'),e.ariaLabel]);
  var b=document.getElementById('native');
  line('native:implicit-role',b.role);
  b.role='checkbox fallback'; b.ariaChecked='mixed';
  line('native:explicit',[b.role,b.getAttribute('role'),b.ariaChecked]);
  var copy=b.cloneNode(true); b.role='different';
  line('clone:independent',[copy.role,copy.ariaChecked,b.role]);
  var host=document.createElement('div'), shadow=host.attachShadow({mode:'open'}), inside=element('html');
  shadow.appendChild(inside); inside.ariaLabel='Shadow label';
  line('shadow:reflection',[inside.ariaLabel,inside.getAttribute('aria-label'),host.ariaLabel]);
  var x=element('html'); x.ariaLabel='before'; var calls=[];
  x.ariaLabel={toString:function(){calls.push(x.getAttribute('aria-label')); return 'object';}};
  line('conversion:order',[calls.join(','),x.ariaLabel,x.getAttribute('aria-label')]);
  var marker={}; var same=false;
  try{x.ariaLabel={toString:function(){throw marker;}};}catch(ex){same=ex===marker;}
  line('conversion:throw',[same,x.ariaLabel]);
  // No invented camel-case spelling or unrelated attribute is linked.
  var z=element('html'); z.ariaAutocomplete='wrong'; z.ariaAutoComplete='both';
  line('spelling:autocomplete',[z.ariaAutocomplete,z.ariaAutoComplete,z.getAttribute('aria-autocomplete'),z.getAttribute('aria-auto-complete')]);
  var observed=element('html'), mo=new MutationObserver(function(){});
  mo.observe(observed,{attributes:true,attributeOldValue:true});
  observed.ariaLabel='one'; observed.ariaLabel='one'; observed.ariaLabel=null; observed.ariaLabel=undefined;
  line('mutation:records',mo.takeRecords().map(function(r){return [r.type,r.attributeName,r.attributeNamespace,r.oldValue,r.target===observed];}));
  mo.disconnect();
  var reactions=[];
  customElements.define('x-aria-reflection-1421',class extends HTMLElement {
    static get observedAttributes(){return ['role','aria-label'];}
    attributeChangedCallback(name,before,after){reactions.push([name,before,after,this.ariaLabel]);}
  });
  var ce=document.createElement('x-aria-reflection-1421');
  ce.ariaLabel='custom'; ce.role='button'; ce.ariaLabel=null;
  line('custom:reactions',reactions);
  var node=element('html'); node.ariaLabel='old'; var at=node.getAttributeNode('aria-label');
  node.ariaLabel='new';
  line('attr:live',at?[at.value,at===node.getAttributeNode('aria-label')]:['missing']);
  if(at) at.value='through Attr';
  line('attr:write',node.ariaLabel);
  return result;
}
ariaReflection1421().forEach(OUT);
