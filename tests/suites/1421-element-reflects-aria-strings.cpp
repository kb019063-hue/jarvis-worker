// Phase 1421, finding 1421: role and all 43 string-valued ARIA members
// reflect null-namespace attributes. Chromium 158 supplied these 238 answers.
TEST(element_reflects_role_and_aria_strings) {
    TestPage page;
    page.load(R"HTML(<!doctype html><meta charset="utf-8"><title>Element ARIA string reflection</title><button id="native">Native button</button>
)HTML");
    const std::string actual = page.js.eval(R"JS(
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

ariaReflection1421().join('\n');
)JS").to_string();
    const std::string expected = R"EXPECTED(html:role => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaAtomic => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaAutoComplete => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaBrailleLabel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaBrailleRoleDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaBusy => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaChecked => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaColCount => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaColIndex => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaColIndexText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaColSpan => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaCurrent => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaDisabled => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaExpanded => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaHasPopup => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaHidden => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaInvalid => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaKeyShortcuts => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaLabel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaLevel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaLive => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaModal => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaMultiLine => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaMultiSelectable => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaOrientation => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaPlaceholder => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaPosInSet => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaPressed => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaReadOnly => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaRelevant => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaRequired => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaRoleDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaRowCount => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaRowIndex => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaRowIndexText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaRowSpan => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaSelected => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaSetSize => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaSort => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaValueMax => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaValueMin => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaValueNow => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
html:ariaValueText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:role => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaAtomic => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaAutoComplete => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaBrailleLabel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaBrailleRoleDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaBusy => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaChecked => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaColCount => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaColIndex => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaColIndexText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaColSpan => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaCurrent => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaDisabled => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaExpanded => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaHasPopup => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaHidden => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaInvalid => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaKeyShortcuts => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaLabel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaLevel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaLive => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaModal => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaMultiLine => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaMultiSelectable => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaOrientation => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaPlaceholder => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaPosInSet => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaPressed => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaReadOnly => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaRelevant => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaRequired => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaRoleDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaRowCount => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaRowIndex => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaRowIndexText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaRowSpan => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaSelected => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaSetSize => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaSort => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaValueMax => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaValueMin => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaValueNow => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
svg:ariaValueText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:role => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaAtomic => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaAutoComplete => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaBrailleLabel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaBrailleRoleDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaBusy => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaChecked => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaColCount => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaColIndex => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaColIndexText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaColSpan => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaCurrent => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaDisabled => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaExpanded => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaHasPopup => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaHidden => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaInvalid => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaKeyShortcuts => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaLabel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaLevel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaLive => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaModal => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaMultiLine => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaMultiSelectable => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaOrientation => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaPlaceholder => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaPosInSet => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaPressed => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaReadOnly => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaRelevant => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaRequired => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaRoleDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaRowCount => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaRowIndex => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaRowIndexText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaRowSpan => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaSelected => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaSetSize => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaSort => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaValueMax => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaValueMin => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaValueNow => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
math:ariaValueText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:role => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaAtomic => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaAutoComplete => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaBrailleLabel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaBrailleRoleDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaBusy => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaChecked => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaColCount => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaColIndex => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaColIndexText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaColSpan => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaCurrent => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaDisabled => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaExpanded => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaHasPopup => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaHidden => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaInvalid => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaKeyShortcuts => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaLabel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaLevel => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaLive => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaModal => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaMultiLine => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaMultiSelectable => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaOrientation => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaPlaceholder => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaPosInSet => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaPressed => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaReadOnly => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaRelevant => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaRequired => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaRoleDescription => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaRowCount => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaRowIndex => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaRowIndexText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaRowSpan => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaSelected => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaSetSize => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaSort => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaValueMax => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaValueMin => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaValueNow => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
xml:ariaValueText => [null,true,false," MiXeD tokens  "," Raw INVALID ","false","false","17.5","17.5","",true,null,false,null,false,"THROW:TypeError","retained",null,false]
descriptor:role => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaAtomic => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaAutoComplete => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaBrailleLabel => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaBrailleRoleDescription => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaBusy => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaChecked => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaColCount => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaColIndex => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaColIndexText => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaColSpan => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaCurrent => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaDescription => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaDisabled => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaExpanded => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaHasPopup => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaHidden => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaInvalid => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaKeyShortcuts => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaLabel => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaLevel => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaLive => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaModal => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaMultiLine => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaMultiSelectable => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaOrientation => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaPlaceholder => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaPosInSet => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaPressed => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaReadOnly => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaRelevant => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaRequired => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaRoleDescription => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaRowCount => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaRowIndex => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaRowIndexText => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaRowSpan => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaSelected => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaSetSize => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaSort => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaValueMax => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaValueMin => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaValueNow => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
descriptor:ariaValueText => ["function","function",0,1,true,true,"THROW:TypeError","THROW:TypeError"]
namespace:ariaLabel:foreign-only => null
namespace:ariaLabel:set => ["local","local","foreign",2]
namespace:ariaLabel:remove => [null,"foreign",1]
namespace:role:foreign-only => null
namespace:role:set => ["local","local","foreign",2]
namespace:role:remove => [null,"foreign",1]
xml:case => ["upper","lower","lower"]
native:implicit-role => null
native:explicit => ["checkbox fallback","checkbox fallback","mixed"]
clone:independent => ["checkbox fallback","mixed","different"]
shadow:reflection => ["Shadow label","Shadow label",null]
conversion:order => ["before","object","object"]
conversion:throw => [true,"object"]
spelling:autocomplete => ["wrong","both","both",null]
mutation:records => [["attributes","aria-label",null,null,true],["attributes","aria-label",null,"one",true],["attributes","aria-label",null,"one",true]]
custom:reactions => [["aria-label",null,"custom","custom"],["role",null,"button","custom"],["aria-label","custom",null,null]]
attr:live => ["new",true]
attr:write => "through Attr")EXPECTED";
    assert(actual == expected);
}
