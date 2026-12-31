function OUT(s) { console.log(s); }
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
internals1605().forEach(OUT);
