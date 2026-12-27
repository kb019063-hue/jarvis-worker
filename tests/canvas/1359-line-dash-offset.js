function OUT(s) { console.log(s); }
// Phase 1359, finding 1359: shared receiver-checked lineDashOffset accessor
// with WebIDL unrestricted-double conversion on both context prototypes.
// Invalid assignments are seen by the offset they retain (sentinel 9).
function ask(label,f){try{OUT(label+' => '+String(f()));}catch(e){OUT(label+' => throw '+(e&&e.name)+' :: '+(e&&e.message));}}
function failure(f){try{f();return 'none';}catch(e){return e.name;}}
function off(x){return Object.is(x.lineDashOffset,-0)?'-0':String(x.lineDashOffset);}
function attempt(x,v){x.lineDashOffset=9;try{x.lineDashOffset=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+off(x);}return off(x);}
var W=document.getElementById('frame').contentWindow;
['html','off'].forEach(function(kind){
 var x=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');
 var C=kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D,p=C.prototype;
 var other=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');
 var desc=Object.getOwnPropertyDescriptor(p,'lineDashOffset'),get=desc?desc.get:null,set=desc?desc.set:null;
 function q(s,f){ask(kind+' '+s,f);}
 q('own',function(){return x.hasOwnProperty('lineDashOffset');});
 q('descriptor',function(){return [typeof desc.get,typeof desc.set,desc.enumerable,desc.configurable].join(',');});
 q('accessor fns',function(){return [get.length,get.name,set.length,set.name,get.hasOwnProperty('prototype'),set.hasOwnProperty('prototype')].join(',');});
 q('shared',function(){var d2=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'lineDashOffset');return d2.get===get&&d2.set===set;});
 q('different interface',function(){var o=kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d');var d3=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(o),'lineDashOffset');return d3.get!==get&&d3.set!==set;});
 q('construction',function(){return failure(function(){new get();})+','+failure(function(){new set();});});
 q('own names exclude',function(){return Object.getOwnPropertyNames(x).indexOf('lineDashOffset')>=0;});
 q('default',function(){return off(x);});
 // Brand before conversion, for both halves of the accessor.
 [undefined,null,{},p,Object.create(x),kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d'),x.canvas,42,'x',new Number(1)].forEach(function(receiver,i){
  q('get receiver '+i,function(){return failure(function(){get.call(receiver);});});
  q('set receiver '+i,function(){var n=0;var e=failure(function(){set.call(receiver,{valueOf:function(){n++;throw 1;}});});return e+','+n;});
 });
 q('brand message',function(){try{get.call({});return 'none';}catch(e){return e.name+' :: '+e.message;}});
 q('getter ignores args',function(){var n=0;x.lineDashOffset=3;var v=get.call(x,{valueOf:function(){n++;throw 1;}});return v+','+n;});
 q('setter no args',function(){x.lineDashOffset=9;set.call(x);return off(x);});
 q('setter extra args ignored',function(){set.call(x,4,Symbol(),{});return off(x);});
 // Conversion, seen against the sentinel 9.
 q('num',function(){return attempt(x,2.5);});
 q('string',function(){return attempt(x,'3.5');});
 q('bool',function(){return attempt(x,true);});
 q('null',function(){return attempt(x,null);});
 q('undef',function(){return attempt(x,undefined);});
 q('valueOf counts',function(){var n=0;var r=attempt(x,{valueOf:function(){n++;return 7;}});return r+','+n;});
 q('toString only',function(){return attempt(x,{toString:function(){return '7';}});});
 q('valueOf object falls to toString',function(){return attempt(x,{valueOf:function(){return {};},toString:function(){return '6';}});});
 q('valueOf nonfunction skipped',function(){return attempt(x,{valueOf:5,toString:function(){return '8';}});});
 q('toPrimitive hint',function(){var h='';var r=attempt(x,{[Symbol.toPrimitive](hint){h=hint;return 4;}});return r+','+h;});
 q('toPrimitive nullish falls back',function(){return attempt(x,{[Symbol.toPrimitive]:null,valueOf:function(){return 5;}});});
 q('toPrimitive nonfn',function(){return attempt(x,{[Symbol.toPrimitive]:5,valueOf:function(){return 3;}});});
 q('toPrimitive object result',function(){return attempt(x,{[Symbol.toPrimitive](){return {};}});});
 q('cannot primitive',function(){return attempt(x,{valueOf:function(){return {};},toString:function(){return {};}});});
 q('throwing valueOf identity',function(){var m={};x.lineDashOffset=9;try{x.lineDashOffset={valueOf:function(){throw m;}};}catch(e){return (e===m)+','+off(x);}return 'none';});
 q('throwing toPrimitive identity',function(){var m={};x.lineDashOffset=9;try{x.lineDashOffset={[Symbol.toPrimitive](){throw m;}};}catch(e){return (e===m)+','+off(x);}return 'none';});
 q('symbol',function(){return attempt(x,Symbol());});
 q('symbol wrapper',function(){return attempt(x,Object(Symbol()));});
 q('bigint',function(){return attempt(x,10n);});
 q('bigint wrapper',function(){return attempt(x,Object(10n));});
 q('wrapper number',function(){return attempt(x,new Number(8));});
 q('wrapper string',function(){return attempt(x,new String('8.5'));});
 q('array one',function(){return attempt(x,[5]);});
 q('array empty',function(){return attempt(x,[]);});
 q('date valueOf',function(){return attempt(x,new Date(1234));});
 // Validation and float storage.
 q('nan retained',function(){x.lineDashOffset=3;x.lineDashOffset=NaN;return off(x);});
 q('infinities retained',function(){x.lineDashOffset=3;x.lineDashOffset=Infinity;x.lineDashOffset=-Infinity;return off(x);});
 q('readback precision',function(){var out=[];[0.1,1e300,Number.MAX_VALUE,5e-324,1e-40,3.4028236e38,-1e40,2.5,123456789].forEach(function(v){x.lineDashOffset=v;out.push(off(x));});return out.join(',');});
 q('negzero',function(){x.lineDashOffset=5;x.lineDashOffset=-0;return Object.is(x.lineDashOffset,-0)+','+off(x);});
 q('negzero via object',function(){x.lineDashOffset={valueOf:function(){return -0;}};return Object.is(x.lineDashOffset,-0);});
 // State around the accessor.
 q('saved state',function(){x.lineDashOffset=3;x.save();x.lineDashOffset=8;var a=off(x);x.restore();return a+','+off(x);});
 q('resized clears',function(){x.lineDashOffset=4;x.canvas.width=9;return off(x);});
 if(kind==='html') q('reset clears',function(){x.setLineDash([2,3]);x.lineDashOffset=5;x.reset();return (x.getLineDash().join(',')==='')+','+off(x);});
 q('own shadow then delete',function(){x.lineDashOffset=3;Object.defineProperty(x,'lineDashOffset',{value:42,configurable:true});var a=x.lineDashOffset;delete x.lineDashOffset;return a+','+x.lineDashOffset;});
 q('proto delete',function(){x.lineDashOffset=3;delete p.lineDashOffset;var a=typeof x.lineDashOffset;Object.defineProperty(p,'lineDashOffset',desc);return a+','+x.lineDashOffset;});
 q('proto replace',function(){x.lineDashOffset=3;Object.defineProperty(p,'lineDashOffset',{get:function(){return 123;},set:function(v){this._o=v;},enumerable:true,configurable:true});x.lineDashOffset=5;var a=x.lineDashOffset;Object.defineProperty(p,'lineDashOffset',desc);return a+','+x._o+','+x.lineDashOffset;});
 q('saved accessors after proto replace',function(){Object.defineProperty(p,'lineDashOffset',{get:function(){return 123;},set:function(v){},enumerable:true,configurable:true});set.call(x,11);var a=x.lineDashOffset;Object.defineProperty(p,'lineDashOffset',desc);return a+','+get.call(x);});
 // Foreign realms.
 var foreign=kind==='html'?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
 var fdesc=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(foreign),'lineDashOffset');
 q('local accessors foreign receiver',function(){set.call(foreign,6);return foreign.lineDashOffset;});
 q('foreign accessors local receiver',function(){fdesc.set.call(x,7);return off(x);});
 q('foreign get local receiver realm value',function(){x.lineDashOffset=8;return fdesc.get.call(x);});
 q('foreign bad receiver realm',function(){try{fdesc.get.call({});return 'none';}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
 q('local bad receiver realm',function(){try{get.call({});return 'none';}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}return false;});
 q('foreign setter symbol realm',function(){try{fdesc.set.call(x,Symbol());return 'none';}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
 q('local setter symbol on foreign realm',function(){try{set.call(foreign,Symbol());return 'none';}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}return false;});
});
// A removed frame's retained contexts still take an offset in the browser,
// like the dash setter of Phase 1345 and unlike path recording.
ask('lifetime removed frame',function(){
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var x=w.document.createElement('canvas').getContext('2d'),y=w.document.createElement('canvas').getContext('2d'),o=new w.OffscreenCanvas(8,8).getContext('2d');
 var d=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'lineDashOffset');
 x.lineDashOffset=1;y.lineDashOffset=1;o.lineDashOffset=1;f.remove();
 d.set.call(x,3);Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype,'lineDashOffset').set.call(y,5);o.lineDashOffset=7;
 var sym='none';try{d.set.call(x,Symbol());}catch(e){sym=e.name+','+(Object.getPrototypeOf(e)===w.TypeError.prototype);}
 return x.lineDashOffset+','+y.lineDashOffset+','+o.lineDashOffset+','+sym;
});
ask('offset end',function(){return 'reached';});
