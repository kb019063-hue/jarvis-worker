function OUT(s) { console.log(s); }
// Phase 1456, finding 1456: shared receiver-checked direction accessor with
// DOMString conversion on both context prototypes. Invalid assignments are
// seen by the direction they retain (sentinel 'rtl'); only the exact
// strings 'ltr', 'rtl' and 'inherit' are taken.
function ask(label,f){try{OUT(label+' => '+String(f()));}catch(e){OUT(label+' => throw '+(e&&e.name)+' :: '+(e&&e.message));}}
function failure(f){try{f();return 'none';}catch(e){return e.name;}}
function dirOf(x){return String(x.direction);}
function attempt(x,v){x.direction='rtl';try{x.direction=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+dirOf(x);}return dirOf(x);}
var W=document.getElementById('frame').contentWindow;
['html','off'].forEach(function(kind){
 var x=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');
 var C=kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D,p=C.prototype;
 var other=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');
 var desc=Object.getOwnPropertyDescriptor(p,'direction'),get=desc?desc.get:null,set=desc?desc.set:null;
 function q(s,f){ask(kind+' '+s,f);}
 q('own',function(){return x.hasOwnProperty('direction');});
 q('descriptor',function(){return [typeof desc.get,typeof desc.set,desc.enumerable,desc.configurable].join(',');});
 q('accessor fns',function(){return [get.length,get.name,set.length,set.name,get.hasOwnProperty('prototype'),set.hasOwnProperty('prototype')].join(',');});
 q('shared',function(){var d2=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'direction');return d2.get===get&&d2.set===set;});
 q('different interface',function(){var o=kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d');var d3=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(o),'direction');return d3.get!==get&&d3.set!==set;});
 q('construction',function(){return failure(function(){new get();})+','+failure(function(){new set();});});
 q('own names exclude',function(){return Object.getOwnPropertyNames(x).indexOf('direction')>=0;});
 q('default',function(){return dirOf(x);});
 // Brand before conversion, for both halves of the accessor.
 [undefined,null,{},p,Object.create(x),kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d'),x.canvas,42,'x',new Number(1)].forEach(function(receiver,i){
  q('get receiver '+i,function(){return failure(function(){get.call(receiver);});});
  q('set receiver '+i,function(){var n=0;var e=failure(function(){set.call(receiver,{toString:function(){n++;throw 1;}});});return e+','+n;});
 });
 q('brand message',function(){try{get.call({});return 'none';}catch(e){return e.name+' :: '+e.message;}});
 q('getter ignores args',function(){var n=0;x.direction='ltr';var v=get.call(x,{toString:function(){n++;throw 1;}});return v+','+n;});
 q('setter no args',function(){x.direction='rtl';set.call(x);return dirOf(x);});
 q('setter extra args ignored',function(){set.call(x,'ltr',Symbol(),{});return dirOf(x);});
 // Conversion, seen against the sentinel 'rtl'.
 q('exact ltr',function(){return attempt(x,'ltr');});
 q('exact inherit',function(){return attempt(x,'inherit');});
 q('case retained',function(){return attempt(x,'LTR');});
 q('space retained',function(){return attempt(x,' ltr ');});
 q('empty retained',function(){return attempt(x,'');});
 q('nul retained',function(){return attempt(x,'ltr\0');});
 q('num retained',function(){return attempt(x,4);});
 q('null retained',function(){return attempt(x,null);});
 q('undef retained',function(){return attempt(x,undefined);});
 q('bool retained',function(){return attempt(x,true);});
 q('bigint retained',function(){return attempt(x,1n);});
 q('wrapper number retained',function(){return attempt(x,new Number(1));});
 q('wrapper string',function(){return attempt(x,new String('ltr'));});
 q('valueOf only retained',function(){var n=0;var r=attempt(x,{valueOf:function(){n++;return 'ltr';}});return r+','+n;});
 q('toString only',function(){var n=0;var r=attempt(x,{toString:function(){n++;return 'ltr';}});return r+','+n;});
 q('toString object falls to valueOf',function(){var n=0;var r=attempt(x,{toString:function(){n++;return {};},valueOf:function(){n++;return 'ltr';}});return r+','+n;});
 q('toString nonfunction skipped',function(){return attempt(x,{toString:5,valueOf:function(){return 'ltr';}});});
 q('array one',function(){return attempt(x,['ltr']);});
 q('array two retained',function(){return attempt(x,['l','tr']);});
 q('date retained',function(){return attempt(x,new Date(0));});
 q('toPrimitive hint',function(){var h='';var r=attempt(x,{[Symbol.toPrimitive](hint){h=hint;return 'ltr';}});return r+','+h;});
 q('toPrimitive nullish falls back',function(){return attempt(x,{[Symbol.toPrimitive]:null,toString:function(){return 'ltr';}});});
 q('toPrimitive nonfn',function(){return attempt(x,{[Symbol.toPrimitive]:5,toString:function(){return 'ltr';}});});
 q('toPrimitive plain nonfn',function(){var o={};o[Symbol.toPrimitive]=5;return attempt(x,o);});
 q('toPrimitive array nonfn',function(){var o=[];o[Symbol.toPrimitive]=5;return attempt(x,o);});
 q('toPrimitive function nonfn',function(){var o=function(){};o[Symbol.toPrimitive]=5;return attempt(x,o);});
 q('toPrimitive object result',function(){return attempt(x,{[Symbol.toPrimitive](){return {};}});});
 q('cannot primitive',function(){return attempt(x,{toString:function(){return {};},valueOf:function(){return {};}});});
 q('toString symbol',function(){return attempt(x,{toString:function(){return Symbol();}});});
 q('throwing toString identity',function(){var m={};x.direction='rtl';try{x.direction={toString:function(){throw m;}};}catch(e){return (e===m)+','+dirOf(x);}return 'none';});
 q('throwing toPrimitive identity',function(){var m={};x.direction='rtl';try{x.direction={[Symbol.toPrimitive](){throw m;}};}catch(e){return (e===m)+','+dirOf(x);}return 'none';});
 q('symbol',function(){return attempt(x,Symbol());});
 q('symbol wrapper',function(){return attempt(x,Object(Symbol()));});
 // State around the accessor.
 q('saved state',function(){x.direction='ltr';x.save();x.direction='rtl';var a=dirOf(x);x.restore();return a+','+dirOf(x);});
 q('resized clears',function(){x.direction='ltr';x.canvas.width=9;return dirOf(x);});
 q('reset clears',function(){x.direction='ltr';x.reset();return dirOf(x);});
 q('own shadow then delete',function(){x.direction='ltr';Object.defineProperty(x,'direction',{value:'rtl',configurable:true});var a=x.direction;delete x.direction;return a+','+x.direction;});
 q('proto delete',function(){x.direction='ltr';delete p.direction;var a=typeof x.direction;Object.defineProperty(p,'direction',desc);return a+','+x.direction;});
 q('proto replace',function(){x.direction='ltr';Object.defineProperty(p,'direction',{get:function(){return 'rtl';},set:function(v){this._o=v;},enumerable:true,configurable:true});x.direction='inherit';var a=x.direction;Object.defineProperty(p,'direction',desc);return a+','+x._o+','+x.direction;});
 q('saved accessors after proto replace',function(){Object.defineProperty(p,'direction',{get:function(){return 'rtl';},set:function(v){},enumerable:true,configurable:true});set.call(x,'ltr');var a=x.direction;Object.defineProperty(p,'direction',desc);return a+','+get.call(x);});
 // Foreign realms.
 var foreign=kind==='html'?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
 var fdesc=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(foreign),'direction');
 q('local accessors foreign receiver',function(){set.call(foreign,'ltr');return foreign.direction;});
 q('foreign accessors local receiver',function(){fdesc.set.call(x,'rtl');return dirOf(x);});
 q('foreign get local receiver realm value',function(){x.direction='ltr';return fdesc.get.call(x);});
 q('foreign bad receiver realm',function(){try{fdesc.get.call({});return 'none';}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
 q('local bad receiver realm',function(){try{get.call({});return 'none';}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}return false;});
 q('foreign setter symbol realm',function(){try{fdesc.set.call(x,Symbol());return 'none';}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
 q('local setter symbol on foreign realm',function(){try{set.call(foreign,Symbol());return 'none';}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}return false;});
});
// A removed frame's retained contexts still take a direction in the browser,
// like globalAlpha in Phase 1424 and unlike path recording.
ask('lifetime removed frame',function(){
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var x=w.document.createElement('canvas').getContext('2d'),y=w.document.createElement('canvas').getContext('2d'),o=new w.OffscreenCanvas(8,8).getContext('2d');
 var d=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'direction');
 x.direction='inherit';y.direction='inherit';o.direction='inherit';f.remove();
 d.set.call(x,'ltr');Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype,'direction').set.call(y,'rtl');o.direction='ltr';
 var sym='none';try{d.set.call(x,Symbol());}catch(e){sym=e.name+','+(Object.getPrototypeOf(e)===w.TypeError.prototype);}
 return x.direction+','+y.direction+','+o.direction+','+sym;
});
ask('direction end',function(){return 'reached';});
