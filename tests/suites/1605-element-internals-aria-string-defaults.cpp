// Phase 1605: independent Chromium 158 attachment and 44-string snapshots.
TEST(element_internals_attaches_and_keeps_aria_string_defaults) {
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    const std::string actual = page.js.eval(R"JS(
function internals1605(){
 var result=[];function line(q,v){result.push(q+' => '+JSON.stringify(v));}
 function attempt(f){try{return f();}catch(e){return 'THROW:'+e.name;}}
 var attach=HTMLElement.prototype.attachInternals;
 function get(e){return typeof attach==='function'?attach.call(e):null;}
 function read(i,p){return i?i[p]:'missing';}
 line('global',typeof ElementInternals);
 var ad=Object.getOwnPropertyDescriptor(HTMLElement.prototype,'attachInternals');line('attach descriptor',ad?[typeof ad.value,ad.value.length,ad.enumerable,ad.configurable,ad.writable]:null);
 line('illegal constructor',attempt(function(){return new ElementInternals();}));
 [null,{},document,document.createElementNS('urn:test','x-test')].forEach(function(e,n){line('attach brand '+n,attempt(function(){return get(e)?'attached':'missing';}));});
 ['div','x-undefined-1605'].forEach(function(tag){line('attach '+tag,attempt(function(){return get(document.createElement(tag))?'attached':'missing';}));});
 class Plain1605 extends HTMLElement{}
 customElements.define('plain-internals-1605',Plain1605);
 var host=new Plain1605();document.body.appendChild(host);var i=get(host);
 line('instance',[i?Object.getPrototypeOf(i)===ElementInternals.prototype:false,i?i instanceof ElementInternals:false,i?Object.prototype.toString.call(i):'missing']);
 line('host no own attachment',host.hasOwnProperty('attachInternals'));
 line('twice',attempt(function(){return get(host)?'attached':'missing';}));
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
 pairs.forEach(function(pair){
  var p=pair[0],attr=pair[1],d=typeof ElementInternals==='function'?Object.getOwnPropertyDescriptor(ElementInternals.prototype,p):null;
  line(p+' descriptor',d?[typeof d.get,typeof d.set,d.enumerable,d.configurable]:null);
  line(p+' initial',[read(i,p),host.getAttribute(attr),i?i.hasOwnProperty(p):false]);
  if(i)i[p]='  Raw INVALID  ';line(p+' default independent',[read(i,p),host[p],host.getAttribute(attr)]);
  host.setAttribute(attr,'author');line(p+' host override',[read(i,p),host[p]]);
  if(i)i[p]='';line(p+' empty',[read(i,p),host[p]]);
  if(i)i[p]=7;line(p+' number',read(i,p));
  if(i)i[p]=null;line(p+' null',[read(i,p),host.getAttribute(attr)]);
  if(i)i[p]='again';if(i)i[p]=undefined;line(p+' undefined',read(i,p));
  host.removeAttribute(attr);if(i)i[p]=false;line(p+' boolean',[read(i,p),host[p]]);
  line(p+' getter brand',attempt(function(){return d?d.get.call(host):'missing';}));
  line(p+' setter brand',attempt(function(){if(!d)return 'missing';d.set.call({},'x');return 'accepted';}));
 });
 if(i)i.ariaLabel='kept';var symbol=Symbol('x');line('symbol conversion',attempt(function(){if(!i)return 'missing';i.ariaLabel=symbol;return 'accepted';}));line('symbol atomic',read(i,'ariaLabel'));
 var marker={};line('authored conversion throw',attempt(function(){if(!i)return 'missing';try{i.ariaLabel={toString:function(){throw marker;}};}catch(e){return e===marker;}return false;}));line('throw atomic',read(i,'ariaLabel'));
 var conversion=[];if(i)i.ariaLabel={toString:function(){conversion.push('toString');if(typeof gc==='function')gc();return 'converted';}};line('conversion gc',[conversion,read(i,'ariaLabel')]);
 var j=get(new Plain1605());if(j)j.role='second';if(i)i.role='first';line('instance isolation',[read(i,'role'),read(j,'role')]);
 var observer=new MutationObserver(function(){});observer.observe(host,{attributes:true});if(i){i.role='button';i.ariaLabel='silent';i.ariaDisabled='true';}line('no mutation records',observer.takeRecords().length);observer.disconnect();
 var callbacks=[];class Observed1605 extends HTMLElement{static get observedAttributes(){return ['role','aria-label'];}attributeChangedCallback(n,o,v){callbacks.push([n,o,v]);}}
 customElements.define('observed-internals-1605',Observed1605);var observed=new Observed1605(),oi=get(observed);if(oi){oi.role='note';oi.ariaLabel='default';}line('defaults no CE reactions',callbacks);observed.setAttribute('role','author');line('host attr CE reaction',callbacks);
 class Constructor1605 extends HTMLElement{constructor(){super();this.internals1605=get(this);if(this.internals1605)this.internals1605.role='constructor';}}
 customElements.define('ctor-internals-1605',Constructor1605);var made=new Constructor1605();line('new constructor attachment',read(made.internals1605,'role'));
 var created=document.createElement('ctor-internals-1605');line('create constructor attachment',[read(created.internals1605,'role'),created.getAttribute('role')]);
 var late=document.createElement('upgrade-internals-1605');document.body.appendChild(late);line('before definition attach',attempt(function(){return get(late)?'attached':'missing';}));
 class Upgrade1605 extends HTMLElement{constructor(){super();this.internals1605=get(this);if(this.internals1605)this.internals1605.ariaLabel='upgrade';}}
 customElements.define('upgrade-internals-1605',Upgrade1605);line('upgrade constructor attachment',[late instanceof Upgrade1605,read(late.internals1605,'ariaLabel')]);
 var detached=document.createElement('detached-internals-1605');class Detached1605 extends HTMLElement{}customElements.define('detached-internals-1605',Detached1605);
 line('defined but unupgraded',attempt(function(){return get(detached)?'attached':'missing';}));customElements.upgrade(detached);line('detached after upgrade',attempt(function(){return get(detached)?'attached':'missing';}));
 line('forged receiver rejected',attempt(function(){return get(Object.create(Plain1605.prototype))?'attached':'missing';}));
 var isAttribute=new Plain1605();isAttribute.setAttribute('is','fake');line('is content attribute not is value',attempt(function(){return get(isAttribute)?'attached':'missing';}));
 line('empty is option autonomous',attempt(function(){return get(document.createElement('plain-internals-1605',{is:''}))?'attached':'missing';}));
 var blockedLog=[];class Blocked1605 extends HTMLElement{static get disabledFeatures(){blockedLog.push('get');return ['internals'];}}
 customElements.define('blocked-internals-1605',Blocked1605);var blocked=new Blocked1605();line('disabled define read',blockedLog);line('disabled blocks',attempt(function(){return get(blocked)?'attached':'missing';}));
 class Enabled1605 extends HTMLElement{static get disabledFeatures(){return ['INTERNALS','unknown'];}}customElements.define('enabled-internals-1605',Enabled1605);line('disabled exact case',attempt(function(){return get(new Enabled1605())?'attached':'missing';}));
 var features=['internals'];class FrozenDef1605 extends HTMLElement{static get disabledFeatures(){return features;}}customElements.define('frozen-def-1605',FrozenDef1605);features.length=0;line('disabled cached at define',attempt(function(){return get(new FrozenDef1605())?'attached':'missing';}));
 class MutableDef1605 extends HTMLElement{}customElements.define('mutable-def-1605',MutableDef1605);MutableDef1605.disabledFeatures=['internals'];line('late disabled ignored',attempt(function(){return get(new MutableDef1605())?'attached':'missing';}));
 var flagsLog=[],flags={};
 Object.defineProperty(flags,Symbol.iterator,{get:function(){
  flagsLog.push('get iterator');
  return function(){
   flagsLog.push('call iterator');var n=0;
   return {next:function(){
    flagsLog.push('next '+n);
    return n++===0?{done:false,value:{toString:function(){flagsLog.push('string');if(typeof gc==='function')gc();return 'internals';}}}:{done:true};
   }};
  };
 }});
 class IterableFlags1605 extends HTMLElement{static get disabledFeatures(){return flags;}}customElements.define('iterable-flags-1605',IterableFlags1605);line('disabled iterable order',flagsLog);line('disabled iterable blocks',attempt(function(){return get(new IterableFlags1605())?'attached':'missing';}));
 var badFlags=[null,3,'internals',{},[Symbol('bad')]];
 badFlags.forEach(function(v,n){class BadFlags1605 extends HTMLElement{static get disabledFeatures(){return v;}}line('invalid disabled '+n,attempt(function(){customElements.define('bad-flags-1605-'+n,BadFlags1605);return 'accepted';}));line('invalid definition absent '+n,customElements.get('bad-flags-1605-'+n)===undefined);});
 var fastLog=[],fastFlags=['internals'];Object.defineProperty(fastFlags,Symbol.iterator,{get:function(){fastLog.push('iterator');throw new Error('not array protocol');}});
 class ArrayFlags1605 extends HTMLElement{static get disabledFeatures(){return fastFlags;}}
 line('flags true array bypass',attempt(function(){customElements.define('array-flags-1605',ArrayFlags1605);return get(new ArrayFlags1605())?'attached':'missing';}));line('flags array iterator not read',fastLog);
 var argsFlags=(function(v){arguments[Symbol.iterator]=function(){var done=false;return {next:function(){if(done)return {done:true};done=true;return {done:false,value:'internals'};}};};return arguments;})('unknown');
 class ArgsFlags1605 extends HTMLElement{static get disabledFeatures(){return argsFlags;}}customElements.define('args-flags-1605',ArgsFlags1605);line('flags arguments use iterator',attempt(function(){return get(new ArgsFlags1605())?'attached':'missing';}));
 var abruptLog=[],abruptFlags={};abruptFlags[Symbol.iterator]=function(){var n=0;return {next:function(){abruptLog.push('next '+n);return {done:false,value:n++===0?'internals':Symbol('bad')};},return:function(){abruptLog.push('return');return {};}};};
 class AbruptFlags1605 extends HTMLElement{static get disabledFeatures(){return abruptFlags;}}line('flags convert after internals',attempt(function(){customElements.define('abrupt-flags-1605',AbruptFlags1605);return 'accepted';}));line('flags no iterator close',abruptLog);line('flags failed definition absent',customElements.get('abrupt-flags-1605')===undefined);
 var sentinel={};class ThrowFlags1605 extends HTMLElement{static get disabledFeatures(){throw sentinel;}}line('disabled getter throw identity',attempt(function(){try{customElements.define('throw-flags-1605',ThrowFlags1605);}catch(e){return e===sentinel;}return false;}));
 var retry=true;class RetryFlags1605 extends HTMLElement{static get disabledFeatures(){if(retry)throw sentinel;return [];}}try{customElements.define('retry-flags-1605',RetryFlags1605);}catch(e){}retry=false;line('define retries after throw',attempt(function(){customElements.define('retry-flags-1605',RetryFlags1605);return get(new RetryFlags1605())?'attached':'missing';}));
 class Builtin1605 extends HTMLButtonElement{}customElements.define('builtin-internals-1605',Builtin1605,{extends:'button'});line('customized built-in rejected',attempt(function(){return get(new Builtin1605())?'attached':'missing';}));
 var unregistered=new Plain1605();var doc=document.implementation.createHTMLDocument('other');doc.adoptNode(unregistered);line('adopt before attaching',attempt(function(){return get(unregistered)?'attached':'missing';}));
 if(i)i.ariaLabel='survives';doc.adoptNode(host);if(typeof gc==='function')gc();line('adopt defaults survive',read(i,'ariaLabel'));line('adopt second attach',attempt(function(){return get(host)?'attached':'missing';}));
 var clone=made.cloneNode(true);line('clone constructor defaults',[clone instanceof Constructor1605,read(clone.internals1605,'role'),clone.internals1605===made.internals1605]);
 if(i)i.extra1605=99;var retained=i;host=null;i=null;if(typeof gc==='function')gc();line('retained internals',[read(retained,'ariaLabel'),retained?retained.extra1605:null]);
 return result;
}
internals1605().join('\n');
)JS").to_string();
    const std::string expected = R"EXPECTED(global => "function"
attach descriptor => ["function",0,true,true,true]
illegal constructor => "THROW:TypeError"
attach brand 0 => "THROW:TypeError"
attach brand 1 => "THROW:TypeError"
attach brand 2 => "THROW:TypeError"
attach brand 3 => "THROW:TypeError"
attach div => "THROW:NotSupportedError"
attach x-undefined-1605 => "THROW:NotSupportedError"
instance => [true,true,"[object ElementInternals]"]
host no own attachment => false
twice => "THROW:NotSupportedError"
role descriptor => ["function","function",true,true]
role initial => [null,null,false]
role default independent => ["  Raw INVALID  ",null,null]
role host override => ["  Raw INVALID  ","author"]
role empty => ["","author"]
role number => "7"
role null => [null,"author"]
role undefined => null
role boolean => ["false",null]
role getter brand => "THROW:TypeError"
role setter brand => "THROW:TypeError"
ariaAtomic descriptor => ["function","function",true,true]
ariaAtomic initial => [null,null,false]
ariaAtomic default independent => ["  Raw INVALID  ",null,null]
ariaAtomic host override => ["  Raw INVALID  ","author"]
ariaAtomic empty => ["","author"]
ariaAtomic number => "7"
ariaAtomic null => [null,"author"]
ariaAtomic undefined => null
ariaAtomic boolean => ["false",null]
ariaAtomic getter brand => "THROW:TypeError"
ariaAtomic setter brand => "THROW:TypeError"
ariaAutoComplete descriptor => ["function","function",true,true]
ariaAutoComplete initial => [null,null,false]
ariaAutoComplete default independent => ["  Raw INVALID  ",null,null]
ariaAutoComplete host override => ["  Raw INVALID  ","author"]
ariaAutoComplete empty => ["","author"]
ariaAutoComplete number => "7"
ariaAutoComplete null => [null,"author"]
ariaAutoComplete undefined => null
ariaAutoComplete boolean => ["false",null]
ariaAutoComplete getter brand => "THROW:TypeError"
ariaAutoComplete setter brand => "THROW:TypeError"
ariaBrailleLabel descriptor => ["function","function",true,true]
ariaBrailleLabel initial => [null,null,false]
ariaBrailleLabel default independent => ["  Raw INVALID  ",null,null]
ariaBrailleLabel host override => ["  Raw INVALID  ","author"]
ariaBrailleLabel empty => ["","author"]
ariaBrailleLabel number => "7"
ariaBrailleLabel null => [null,"author"]
ariaBrailleLabel undefined => null
ariaBrailleLabel boolean => ["false",null]
ariaBrailleLabel getter brand => "THROW:TypeError"
ariaBrailleLabel setter brand => "THROW:TypeError"
ariaBrailleRoleDescription descriptor => ["function","function",true,true]
ariaBrailleRoleDescription initial => [null,null,false]
ariaBrailleRoleDescription default independent => ["  Raw INVALID  ",null,null]
ariaBrailleRoleDescription host override => ["  Raw INVALID  ","author"]
ariaBrailleRoleDescription empty => ["","author"]
ariaBrailleRoleDescription number => "7"
ariaBrailleRoleDescription null => [null,"author"]
ariaBrailleRoleDescription undefined => null
ariaBrailleRoleDescription boolean => ["false",null]
ariaBrailleRoleDescription getter brand => "THROW:TypeError"
ariaBrailleRoleDescription setter brand => "THROW:TypeError"
ariaBusy descriptor => ["function","function",true,true]
ariaBusy initial => [null,null,false]
ariaBusy default independent => ["  Raw INVALID  ",null,null]
ariaBusy host override => ["  Raw INVALID  ","author"]
ariaBusy empty => ["","author"]
ariaBusy number => "7"
ariaBusy null => [null,"author"]
ariaBusy undefined => null
ariaBusy boolean => ["false",null]
ariaBusy getter brand => "THROW:TypeError"
ariaBusy setter brand => "THROW:TypeError"
ariaChecked descriptor => ["function","function",true,true]
ariaChecked initial => [null,null,false]
ariaChecked default independent => ["  Raw INVALID  ",null,null]
ariaChecked host override => ["  Raw INVALID  ","author"]
ariaChecked empty => ["","author"]
ariaChecked number => "7"
ariaChecked null => [null,"author"]
ariaChecked undefined => null
ariaChecked boolean => ["false",null]
ariaChecked getter brand => "THROW:TypeError"
ariaChecked setter brand => "THROW:TypeError"
ariaColCount descriptor => ["function","function",true,true]
ariaColCount initial => [null,null,false]
ariaColCount default independent => ["  Raw INVALID  ",null,null]
ariaColCount host override => ["  Raw INVALID  ","author"]
ariaColCount empty => ["","author"]
ariaColCount number => "7"
ariaColCount null => [null,"author"]
ariaColCount undefined => null
ariaColCount boolean => ["false",null]
ariaColCount getter brand => "THROW:TypeError"
ariaColCount setter brand => "THROW:TypeError"
ariaColIndex descriptor => ["function","function",true,true]
ariaColIndex initial => [null,null,false]
ariaColIndex default independent => ["  Raw INVALID  ",null,null]
ariaColIndex host override => ["  Raw INVALID  ","author"]
ariaColIndex empty => ["","author"]
ariaColIndex number => "7"
ariaColIndex null => [null,"author"]
ariaColIndex undefined => null
ariaColIndex boolean => ["false",null]
ariaColIndex getter brand => "THROW:TypeError"
ariaColIndex setter brand => "THROW:TypeError"
ariaColIndexText descriptor => ["function","function",true,true]
ariaColIndexText initial => [null,null,false]
ariaColIndexText default independent => ["  Raw INVALID  ",null,null]
ariaColIndexText host override => ["  Raw INVALID  ","author"]
ariaColIndexText empty => ["","author"]
ariaColIndexText number => "7"
ariaColIndexText null => [null,"author"]
ariaColIndexText undefined => null
ariaColIndexText boolean => ["false",null]
ariaColIndexText getter brand => "THROW:TypeError"
ariaColIndexText setter brand => "THROW:TypeError"
ariaColSpan descriptor => ["function","function",true,true]
ariaColSpan initial => [null,null,false]
ariaColSpan default independent => ["  Raw INVALID  ",null,null]
ariaColSpan host override => ["  Raw INVALID  ","author"]
ariaColSpan empty => ["","author"]
ariaColSpan number => "7"
ariaColSpan null => [null,"author"]
ariaColSpan undefined => null
ariaColSpan boolean => ["false",null]
ariaColSpan getter brand => "THROW:TypeError"
ariaColSpan setter brand => "THROW:TypeError"
ariaCurrent descriptor => ["function","function",true,true]
ariaCurrent initial => [null,null,false]
ariaCurrent default independent => ["  Raw INVALID  ",null,null]
ariaCurrent host override => ["  Raw INVALID  ","author"]
ariaCurrent empty => ["","author"]
ariaCurrent number => "7"
ariaCurrent null => [null,"author"]
ariaCurrent undefined => null
ariaCurrent boolean => ["false",null]
ariaCurrent getter brand => "THROW:TypeError"
ariaCurrent setter brand => "THROW:TypeError"
ariaDescription descriptor => ["function","function",true,true]
ariaDescription initial => [null,null,false]
ariaDescription default independent => ["  Raw INVALID  ",null,null]
ariaDescription host override => ["  Raw INVALID  ","author"]
ariaDescription empty => ["","author"]
ariaDescription number => "7"
ariaDescription null => [null,"author"]
ariaDescription undefined => null
ariaDescription boolean => ["false",null]
ariaDescription getter brand => "THROW:TypeError"
ariaDescription setter brand => "THROW:TypeError"
ariaDisabled descriptor => ["function","function",true,true]
ariaDisabled initial => [null,null,false]
ariaDisabled default independent => ["  Raw INVALID  ",null,null]
ariaDisabled host override => ["  Raw INVALID  ","author"]
ariaDisabled empty => ["","author"]
ariaDisabled number => "7"
ariaDisabled null => [null,"author"]
ariaDisabled undefined => null
ariaDisabled boolean => ["false",null]
ariaDisabled getter brand => "THROW:TypeError"
ariaDisabled setter brand => "THROW:TypeError"
ariaExpanded descriptor => ["function","function",true,true]
ariaExpanded initial => [null,null,false]
ariaExpanded default independent => ["  Raw INVALID  ",null,null]
ariaExpanded host override => ["  Raw INVALID  ","author"]
ariaExpanded empty => ["","author"]
ariaExpanded number => "7"
ariaExpanded null => [null,"author"]
ariaExpanded undefined => null
ariaExpanded boolean => ["false",null]
ariaExpanded getter brand => "THROW:TypeError"
ariaExpanded setter brand => "THROW:TypeError"
ariaHasPopup descriptor => ["function","function",true,true]
ariaHasPopup initial => [null,null,false]
ariaHasPopup default independent => ["  Raw INVALID  ",null,null]
ariaHasPopup host override => ["  Raw INVALID  ","author"]
ariaHasPopup empty => ["","author"]
ariaHasPopup number => "7"
ariaHasPopup null => [null,"author"]
ariaHasPopup undefined => null
ariaHasPopup boolean => ["false",null]
ariaHasPopup getter brand => "THROW:TypeError"
ariaHasPopup setter brand => "THROW:TypeError"
ariaHidden descriptor => ["function","function",true,true]
ariaHidden initial => [null,null,false]
ariaHidden default independent => ["  Raw INVALID  ",null,null]
ariaHidden host override => ["  Raw INVALID  ","author"]
ariaHidden empty => ["","author"]
ariaHidden number => "7"
ariaHidden null => [null,"author"]
ariaHidden undefined => null
ariaHidden boolean => ["false",null]
ariaHidden getter brand => "THROW:TypeError"
ariaHidden setter brand => "THROW:TypeError"
ariaInvalid descriptor => ["function","function",true,true]
ariaInvalid initial => [null,null,false]
ariaInvalid default independent => ["  Raw INVALID  ",null,null]
ariaInvalid host override => ["  Raw INVALID  ","author"]
ariaInvalid empty => ["","author"]
ariaInvalid number => "7"
ariaInvalid null => [null,"author"]
ariaInvalid undefined => null
ariaInvalid boolean => ["false",null]
ariaInvalid getter brand => "THROW:TypeError"
ariaInvalid setter brand => "THROW:TypeError"
ariaKeyShortcuts descriptor => ["function","function",true,true]
ariaKeyShortcuts initial => [null,null,false]
ariaKeyShortcuts default independent => ["  Raw INVALID  ",null,null]
ariaKeyShortcuts host override => ["  Raw INVALID  ","author"]
ariaKeyShortcuts empty => ["","author"]
ariaKeyShortcuts number => "7"
ariaKeyShortcuts null => [null,"author"]
ariaKeyShortcuts undefined => null
ariaKeyShortcuts boolean => ["false",null]
ariaKeyShortcuts getter brand => "THROW:TypeError"
ariaKeyShortcuts setter brand => "THROW:TypeError"
ariaLabel descriptor => ["function","function",true,true]
ariaLabel initial => [null,null,false]
ariaLabel default independent => ["  Raw INVALID  ",null,null]
ariaLabel host override => ["  Raw INVALID  ","author"]
ariaLabel empty => ["","author"]
ariaLabel number => "7"
ariaLabel null => [null,"author"]
ariaLabel undefined => null
ariaLabel boolean => ["false",null]
ariaLabel getter brand => "THROW:TypeError"
ariaLabel setter brand => "THROW:TypeError"
ariaLevel descriptor => ["function","function",true,true]
ariaLevel initial => [null,null,false]
ariaLevel default independent => ["  Raw INVALID  ",null,null]
ariaLevel host override => ["  Raw INVALID  ","author"]
ariaLevel empty => ["","author"]
ariaLevel number => "7"
ariaLevel null => [null,"author"]
ariaLevel undefined => null
ariaLevel boolean => ["false",null]
ariaLevel getter brand => "THROW:TypeError"
ariaLevel setter brand => "THROW:TypeError"
ariaLive descriptor => ["function","function",true,true]
ariaLive initial => [null,null,false]
ariaLive default independent => ["  Raw INVALID  ",null,null]
ariaLive host override => ["  Raw INVALID  ","author"]
ariaLive empty => ["","author"]
ariaLive number => "7"
ariaLive null => [null,"author"]
ariaLive undefined => null
ariaLive boolean => ["false",null]
ariaLive getter brand => "THROW:TypeError"
ariaLive setter brand => "THROW:TypeError"
ariaModal descriptor => ["function","function",true,true]
ariaModal initial => [null,null,false]
ariaModal default independent => ["  Raw INVALID  ",null,null]
ariaModal host override => ["  Raw INVALID  ","author"]
ariaModal empty => ["","author"]
ariaModal number => "7"
ariaModal null => [null,"author"]
ariaModal undefined => null
ariaModal boolean => ["false",null]
ariaModal getter brand => "THROW:TypeError"
ariaModal setter brand => "THROW:TypeError"
ariaMultiLine descriptor => ["function","function",true,true]
ariaMultiLine initial => [null,null,false]
ariaMultiLine default independent => ["  Raw INVALID  ",null,null]
ariaMultiLine host override => ["  Raw INVALID  ","author"]
ariaMultiLine empty => ["","author"]
ariaMultiLine number => "7"
ariaMultiLine null => [null,"author"]
ariaMultiLine undefined => null
ariaMultiLine boolean => ["false",null]
ariaMultiLine getter brand => "THROW:TypeError"
ariaMultiLine setter brand => "THROW:TypeError"
ariaMultiSelectable descriptor => ["function","function",true,true]
ariaMultiSelectable initial => [null,null,false]
ariaMultiSelectable default independent => ["  Raw INVALID  ",null,null]
ariaMultiSelectable host override => ["  Raw INVALID  ","author"]
ariaMultiSelectable empty => ["","author"]
ariaMultiSelectable number => "7"
ariaMultiSelectable null => [null,"author"]
ariaMultiSelectable undefined => null
ariaMultiSelectable boolean => ["false",null]
ariaMultiSelectable getter brand => "THROW:TypeError"
ariaMultiSelectable setter brand => "THROW:TypeError"
ariaOrientation descriptor => ["function","function",true,true]
ariaOrientation initial => [null,null,false]
ariaOrientation default independent => ["  Raw INVALID  ",null,null]
ariaOrientation host override => ["  Raw INVALID  ","author"]
ariaOrientation empty => ["","author"]
ariaOrientation number => "7"
ariaOrientation null => [null,"author"]
ariaOrientation undefined => null
ariaOrientation boolean => ["false",null]
ariaOrientation getter brand => "THROW:TypeError"
ariaOrientation setter brand => "THROW:TypeError"
ariaPlaceholder descriptor => ["function","function",true,true]
ariaPlaceholder initial => [null,null,false]
ariaPlaceholder default independent => ["  Raw INVALID  ",null,null]
ariaPlaceholder host override => ["  Raw INVALID  ","author"]
ariaPlaceholder empty => ["","author"]
ariaPlaceholder number => "7"
ariaPlaceholder null => [null,"author"]
ariaPlaceholder undefined => null
ariaPlaceholder boolean => ["false",null]
ariaPlaceholder getter brand => "THROW:TypeError"
ariaPlaceholder setter brand => "THROW:TypeError"
ariaPosInSet descriptor => ["function","function",true,true]
ariaPosInSet initial => [null,null,false]
ariaPosInSet default independent => ["  Raw INVALID  ",null,null]
ariaPosInSet host override => ["  Raw INVALID  ","author"]
ariaPosInSet empty => ["","author"]
ariaPosInSet number => "7"
ariaPosInSet null => [null,"author"]
ariaPosInSet undefined => null
ariaPosInSet boolean => ["false",null]
ariaPosInSet getter brand => "THROW:TypeError"
ariaPosInSet setter brand => "THROW:TypeError"
ariaPressed descriptor => ["function","function",true,true]
ariaPressed initial => [null,null,false]
ariaPressed default independent => ["  Raw INVALID  ",null,null]
ariaPressed host override => ["  Raw INVALID  ","author"]
ariaPressed empty => ["","author"]
ariaPressed number => "7"
ariaPressed null => [null,"author"]
ariaPressed undefined => null
ariaPressed boolean => ["false",null]
ariaPressed getter brand => "THROW:TypeError"
ariaPressed setter brand => "THROW:TypeError"
ariaReadOnly descriptor => ["function","function",true,true]
ariaReadOnly initial => [null,null,false]
ariaReadOnly default independent => ["  Raw INVALID  ",null,null]
ariaReadOnly host override => ["  Raw INVALID  ","author"]
ariaReadOnly empty => ["","author"]
ariaReadOnly number => "7"
ariaReadOnly null => [null,"author"]
ariaReadOnly undefined => null
ariaReadOnly boolean => ["false",null]
ariaReadOnly getter brand => "THROW:TypeError"
ariaReadOnly setter brand => "THROW:TypeError"
ariaRelevant descriptor => ["function","function",true,true]
ariaRelevant initial => [null,null,false]
ariaRelevant default independent => ["  Raw INVALID  ",null,null]
ariaRelevant host override => ["  Raw INVALID  ","author"]
ariaRelevant empty => ["","author"]
ariaRelevant number => "7"
ariaRelevant null => [null,"author"]
ariaRelevant undefined => null
ariaRelevant boolean => ["false",null]
ariaRelevant getter brand => "THROW:TypeError"
ariaRelevant setter brand => "THROW:TypeError"
ariaRequired descriptor => ["function","function",true,true]
ariaRequired initial => [null,null,false]
ariaRequired default independent => ["  Raw INVALID  ",null,null]
ariaRequired host override => ["  Raw INVALID  ","author"]
ariaRequired empty => ["","author"]
ariaRequired number => "7"
ariaRequired null => [null,"author"]
ariaRequired undefined => null
ariaRequired boolean => ["false",null]
ariaRequired getter brand => "THROW:TypeError"
ariaRequired setter brand => "THROW:TypeError"
ariaRoleDescription descriptor => ["function","function",true,true]
ariaRoleDescription initial => [null,null,false]
ariaRoleDescription default independent => ["  Raw INVALID  ",null,null]
ariaRoleDescription host override => ["  Raw INVALID  ","author"]
ariaRoleDescription empty => ["","author"]
ariaRoleDescription number => "7"
ariaRoleDescription null => [null,"author"]
ariaRoleDescription undefined => null
ariaRoleDescription boolean => ["false",null]
ariaRoleDescription getter brand => "THROW:TypeError"
ariaRoleDescription setter brand => "THROW:TypeError"
ariaRowCount descriptor => ["function","function",true,true]
ariaRowCount initial => [null,null,false]
ariaRowCount default independent => ["  Raw INVALID  ",null,null]
ariaRowCount host override => ["  Raw INVALID  ","author"]
ariaRowCount empty => ["","author"]
ariaRowCount number => "7"
ariaRowCount null => [null,"author"]
ariaRowCount undefined => null
ariaRowCount boolean => ["false",null]
ariaRowCount getter brand => "THROW:TypeError"
ariaRowCount setter brand => "THROW:TypeError"
ariaRowIndex descriptor => ["function","function",true,true]
ariaRowIndex initial => [null,null,false]
ariaRowIndex default independent => ["  Raw INVALID  ",null,null]
ariaRowIndex host override => ["  Raw INVALID  ","author"]
ariaRowIndex empty => ["","author"]
ariaRowIndex number => "7"
ariaRowIndex null => [null,"author"]
ariaRowIndex undefined => null
ariaRowIndex boolean => ["false",null]
ariaRowIndex getter brand => "THROW:TypeError"
ariaRowIndex setter brand => "THROW:TypeError"
ariaRowIndexText descriptor => ["function","function",true,true]
ariaRowIndexText initial => [null,null,false]
ariaRowIndexText default independent => ["  Raw INVALID  ",null,null]
ariaRowIndexText host override => ["  Raw INVALID  ","author"]
ariaRowIndexText empty => ["","author"]
ariaRowIndexText number => "7"
ariaRowIndexText null => [null,"author"]
ariaRowIndexText undefined => null
ariaRowIndexText boolean => ["false",null]
ariaRowIndexText getter brand => "THROW:TypeError"
ariaRowIndexText setter brand => "THROW:TypeError"
ariaRowSpan descriptor => ["function","function",true,true]
ariaRowSpan initial => [null,null,false]
ariaRowSpan default independent => ["  Raw INVALID  ",null,null]
ariaRowSpan host override => ["  Raw INVALID  ","author"]
ariaRowSpan empty => ["","author"]
ariaRowSpan number => "7"
ariaRowSpan null => [null,"author"]
ariaRowSpan undefined => null
ariaRowSpan boolean => ["false",null]
ariaRowSpan getter brand => "THROW:TypeError"
ariaRowSpan setter brand => "THROW:TypeError"
ariaSelected descriptor => ["function","function",true,true]
ariaSelected initial => [null,null,false]
ariaSelected default independent => ["  Raw INVALID  ",null,null]
ariaSelected host override => ["  Raw INVALID  ","author"]
ariaSelected empty => ["","author"]
ariaSelected number => "7"
ariaSelected null => [null,"author"]
ariaSelected undefined => null
ariaSelected boolean => ["false",null]
ariaSelected getter brand => "THROW:TypeError"
ariaSelected setter brand => "THROW:TypeError"
ariaSetSize descriptor => ["function","function",true,true]
ariaSetSize initial => [null,null,false]
ariaSetSize default independent => ["  Raw INVALID  ",null,null]
ariaSetSize host override => ["  Raw INVALID  ","author"]
ariaSetSize empty => ["","author"]
ariaSetSize number => "7"
ariaSetSize null => [null,"author"]
ariaSetSize undefined => null
ariaSetSize boolean => ["false",null]
ariaSetSize getter brand => "THROW:TypeError"
ariaSetSize setter brand => "THROW:TypeError"
ariaSort descriptor => ["function","function",true,true]
ariaSort initial => [null,null,false]
ariaSort default independent => ["  Raw INVALID  ",null,null]
ariaSort host override => ["  Raw INVALID  ","author"]
ariaSort empty => ["","author"]
ariaSort number => "7"
ariaSort null => [null,"author"]
ariaSort undefined => null
ariaSort boolean => ["false",null]
ariaSort getter brand => "THROW:TypeError"
ariaSort setter brand => "THROW:TypeError"
ariaValueMax descriptor => ["function","function",true,true]
ariaValueMax initial => [null,null,false]
ariaValueMax default independent => ["  Raw INVALID  ",null,null]
ariaValueMax host override => ["  Raw INVALID  ","author"]
ariaValueMax empty => ["","author"]
ariaValueMax number => "7"
ariaValueMax null => [null,"author"]
ariaValueMax undefined => null
ariaValueMax boolean => ["false",null]
ariaValueMax getter brand => "THROW:TypeError"
ariaValueMax setter brand => "THROW:TypeError"
ariaValueMin descriptor => ["function","function",true,true]
ariaValueMin initial => [null,null,false]
ariaValueMin default independent => ["  Raw INVALID  ",null,null]
ariaValueMin host override => ["  Raw INVALID  ","author"]
ariaValueMin empty => ["","author"]
ariaValueMin number => "7"
ariaValueMin null => [null,"author"]
ariaValueMin undefined => null
ariaValueMin boolean => ["false",null]
ariaValueMin getter brand => "THROW:TypeError"
ariaValueMin setter brand => "THROW:TypeError"
ariaValueNow descriptor => ["function","function",true,true]
ariaValueNow initial => [null,null,false]
ariaValueNow default independent => ["  Raw INVALID  ",null,null]
ariaValueNow host override => ["  Raw INVALID  ","author"]
ariaValueNow empty => ["","author"]
ariaValueNow number => "7"
ariaValueNow null => [null,"author"]
ariaValueNow undefined => null
ariaValueNow boolean => ["false",null]
ariaValueNow getter brand => "THROW:TypeError"
ariaValueNow setter brand => "THROW:TypeError"
ariaValueText descriptor => ["function","function",true,true]
ariaValueText initial => [null,null,false]
ariaValueText default independent => ["  Raw INVALID  ",null,null]
ariaValueText host override => ["  Raw INVALID  ","author"]
ariaValueText empty => ["","author"]
ariaValueText number => "7"
ariaValueText null => [null,"author"]
ariaValueText undefined => null
ariaValueText boolean => ["false",null]
ariaValueText getter brand => "THROW:TypeError"
ariaValueText setter brand => "THROW:TypeError"
symbol conversion => "THROW:TypeError"
symbol atomic => "kept"
authored conversion throw => true
throw atomic => "kept"
conversion gc => [["toString"],"converted"]
instance isolation => ["first","second"]
no mutation records => 0
defaults no CE reactions => []
host attr CE reaction => [["role",null,"author"]]
new constructor attachment => "constructor"
create constructor attachment => ["constructor",null]
before definition attach => "THROW:NotSupportedError"
upgrade constructor attachment => [true,"upgrade"]
defined but unupgraded => "THROW:NotSupportedError"
detached after upgrade => "attached"
forged receiver rejected => "THROW:TypeError"
is content attribute not is value => "attached"
empty is option autonomous => "attached"
disabled define read => ["get"]
disabled blocks => "THROW:NotSupportedError"
disabled exact case => "attached"
disabled cached at define => "THROW:NotSupportedError"
late disabled ignored => "attached"
disabled iterable order => ["get iterator","call iterator","next 0","string","next 1"]
disabled iterable blocks => "THROW:NotSupportedError"
invalid disabled 0 => "THROW:TypeError"
invalid definition absent 0 => true
invalid disabled 1 => "THROW:TypeError"
invalid definition absent 1 => true
invalid disabled 2 => "THROW:TypeError"
invalid definition absent 2 => true
invalid disabled 3 => "THROW:TypeError"
invalid definition absent 3 => true
invalid disabled 4 => "THROW:TypeError"
invalid definition absent 4 => true
flags true array bypass => "THROW:NotSupportedError"
flags array iterator not read => []
flags arguments use iterator => "THROW:NotSupportedError"
flags convert after internals => "THROW:TypeError"
flags no iterator close => ["next 0","next 1"]
flags failed definition absent => true
disabled getter throw identity => true
define retries after throw => "attached"
customized built-in rejected => "THROW:NotSupportedError"
adopt before attaching => "THROW:NotSupportedError"
adopt defaults survive => "survives"
adopt second attach => "THROW:NotSupportedError"
clone constructor defaults => [true,"constructor",false]
retained internals => ["survives",99])EXPECTED";
    if (actual != expected) std::cerr << "internals snapshots:\n" << actual << "\n";
    assert(actual == expected);

    // Holding only internals keeps its target wrapper alive. Dropping both
    // sides must let the collector release the hidden host/internals cycle.
    JsValue target = page.js.eval("document.createElement('plain-internals-1605')");
    std::weak_ptr<Node> weak_target = target.object_val->dom_node;
    JsValue held = target.get_property("attachInternals").call_with_this(target, {});
    auto& heap = Heap::default_heap();
    heap.register_root(&held);
    target = JsValue::make_undefined();
    heap.collect_garbage();
    assert(!weak_target.expired());
    held = JsValue::make_undefined();
    heap.unregister_root(&held);
    heap.collect_garbage();
    assert(weak_target.expired());
}
