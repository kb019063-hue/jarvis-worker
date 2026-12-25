function OUT(s) { console.log(s); }
// Phase 1424, finding 1424: shared receiver-checked globalAlpha accessor
// with WebIDL unrestricted-double conversion on both context prototypes.
// Invalid assignments are seen by the alpha they retain (sentinel 0.25);
// accepted values read back as exact doubles.
function ask(label,f){try{OUT(label+' => '+String(f()));}catch(e){OUT(label+' => throw '+(e&&e.name)+' :: '+(e&&e.message));}}
function failure(f){try{f();return 'none';}catch(e){return e.name;}}
function alpha(x){return Object.is(x.globalAlpha,-0)?'-0':String(x.globalAlpha);}
function attempt(x,v){x.globalAlpha=0.25;try{x.globalAlpha=v;}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+alpha(x);}return alpha(x);}
var W=document.getElementById('frame').contentWindow;
['html','off'].forEach(function(kind){
 var x=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');
 var C=kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D,p=C.prototype;
 var other=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');
 var desc=Object.getOwnPropertyDescriptor(p,'globalAlpha'),get=desc?desc.get:null,set=desc?desc.set:null;
 function q(s,f){ask(kind+' '+s,f);}
 q('own',function(){return x.hasOwnProperty('globalAlpha');});
 q('descriptor',function(){return [typeof desc.get,typeof desc.set,desc.enumerable,desc.configurable].join(',');});
 q('accessor fns',function(){return [get.length,get.name,set.length,set.name,get.hasOwnProperty('prototype'),set.hasOwnProperty('prototype')].join(',');});
 q('shared',function(){var d2=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other),'globalAlpha');return d2.get===get&&d2.set===set;});
 q('different interface',function(){var o=kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d');var d3=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(o),'globalAlpha');return d3.get!==get&&d3.set!==set;});
 q('construction',function(){return failure(function(){new get();})+','+failure(function(){new set();});});
 q('own names exclude',function(){return Object.getOwnPropertyNames(x).indexOf('globalAlpha')>=0;});
 q('default',function(){return alpha(x);});
 // Brand before conversion, for both halves of the accessor.
 [undefined,null,{},p,Object.create(x),kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d'),x.canvas,42,'x',new Number(1)].forEach(function(receiver,i){
  q('get receiver '+i,function(){return failure(function(){get.call(receiver);});});
  q('set receiver '+i,function(){var n=0;var e=failure(function(){set.call(receiver,{valueOf:function(){n++;throw 1;}});});return e+','+n;});
 });
 q('brand message',function(){try{get.call({});return 'none';}catch(e){return e.name+' :: '+e.message;}});
 q('getter ignores args',function(){var n=0;x.globalAlpha=0.3;var v=get.call(x,{valueOf:function(){n++;throw 1;}});return v+','+n;});
 q('setter no args',function(){x.globalAlpha=0.25;set.call(x);return alpha(x);});
 q('setter extra args ignored',function(){set.call(x,0.4,Symbol(),{});return alpha(x);});
 // Conversion, seen against the sentinel 0.25.
 q('num',function(){return attempt(x,0.75);});
 q('num out of range',function(){return attempt(x,2.5);});
 q('string',function(){return attempt(x,'0.35');});
 q('string out of range',function(){return attempt(x,'3.5');});
 q('bool',function(){return attempt(x,true);});
 q('null',function(){return attempt(x,null);});
 q('undef',function(){return attempt(x,undefined);});
 q('valueOf counts',function(){var n=0;var r=attempt(x,{valueOf:function(){n++;return 0.7;}});return r+','+n;});
 q('toString only',function(){return attempt(x,{toString:function(){return '0.7';}});});
 q('valueOf object falls to toString',function(){return attempt(x,{valueOf:function(){return {};},toString:function(){return '0.6';}});});
 q('valueOf nonfunction skipped',function(){return attempt(x,{valueOf:5,toString:function(){return '0.8';}});});
 q('toPrimitive hint',function(){var h='';var r=attempt(x,{[Symbol.toPrimitive](hint){h=hint;return 0.4;}});return r+','+h;});
 q('toPrimitive nullish falls back',function(){return attempt(x,{[Symbol.toPrimitive]:null,valueOf:function(){return 0.5;}});});
 q('toPrimitive nonfn',function(){return attempt(x,{[Symbol.toPrimitive]:5,valueOf:function(){return 0.3;}});});
 q('toPrimitive object result',function(){return attempt(x,{[Symbol.toPrimitive](){return {};}});});
 q('cannot primitive',function(){return attempt(x,{valueOf:function(){return {};},toString:function(){return {};}});});
 q('throwing valueOf identity',function(){var m={};x.globalAlpha=0.25;try{x.globalAlpha={valueOf:function(){throw m;}};}catch(e){return (e===m)+','+alpha(x);}return 'none';});
 q('throwing toPrimitive identity',function(){var m={};x.globalAlpha=0.25;try{x.globalAlpha={[Symbol.toPrimitive](){throw m;}};}catch(e){return (e===m)+','+alpha(x);}return 'none';});
 q('symbol',function(){return attempt(x,Symbol());});
 q('symbol wrapper',function(){return attempt(x,Object(Symbol()));});
 q('bigint',function(){return attempt(x,1n);});
 q('bigint wrapper',function(){return attempt(x,Object(0n));});
 q('wrapper number',function(){return attempt(x,new Number(0.8));});
 q('wrapper string',function(){return attempt(x,new String('0.85'));});
 q('array one',function(){return attempt(x,[0.5]);});
 q('array empty',function(){return attempt(x,[]);});
 q('date valueOf',function(){return attempt(x,new Date(1234));});
 // Validation and double storage.
 q('nan retained',function(){x.globalAlpha=0.3;x.globalAlpha=NaN;return alpha(x);});
 q('infinities retained',function(){x.globalAlpha=0.3;x.globalAlpha=Infinity;x.globalAlpha=-Infinity;return alpha(x);});
 q('out of range retained',function(){var out=[];[2,-1,1.5,-0.5,1.0000000000000002,-5e-324].forEach(function(v){x.globalAlpha=0.3;x.globalAlpha=v;out.push(alpha(x));});return out.join(',');});
 q('boundaries accepted',function(){var out=[];[0,1,0.9999999999999999,5e-324,2.2250738585072014e-308].forEach(function(v){x.globalAlpha=v;out.push(alpha(x));});return out.join(',');});
 q('readback precision',function(){var out=[];[0.1,1/3,0.30000000000000004,1e-320,0.12345678901234568].forEach(function(v){x.globalAlpha=v;out.push(alpha(x));});return out.join(',');});
 q('negzero',function(){x.globalAlpha=0.5;x.globalAlpha=-0;return Object.is(x.globalAlpha,-0)+','+alpha(x);});
 q('negzero via object',function(){x.globalAlpha={valueOf:function(){return -0;}};return Object.is(x.globalAlpha,-0);});
 q('zero transitions',function(){var out=[];x.globalAlpha=0;x.globalAlpha=-0;out.push(alpha(x));x.globalAlpha=0;out.push(alpha(x));x.globalAlpha={valueOf:function(){return -0;}};out.push(alpha(x));x.globalAlpha=0.5;x.globalAlpha=0;out.push(alpha(x));x.globalAlpha=-0;out.push(alpha(x));return out.join(',');});
 // State around the accessor.
 q('saved state',function(){x.globalAlpha=0.1;x.save();x.globalAlpha=0.9;var a=alpha(x);x.restore();return a+','+alpha(x);});
 q('resized clears',function(){x.globalAlpha=0.4;x.canvas.width=9;return alpha(x);});
 q('reset clears',function(){x.globalAlpha=0.2;x.reset();return alpha(x);});
 q('own shadow then delete',function(){x.globalAlpha=0.3;Object.defineProperty(x,'globalAlpha',{value:0.42,configurable:true});var a=x.globalAlpha;delete x.globalAlpha;return a+','+x.globalAlpha;});
 q('proto delete',function(){x.globalAlpha=0.3;delete p.globalAlpha;var a=typeof x.globalAlpha;Object.defineProperty(p,'globalAlpha',desc);return a+','+x.globalAlpha;});
 q('proto replace',function(){x.globalAlpha=0.3;Object.defineProperty(p,'globalAlpha',{get:function(){return 0.123;},set:function(v){this._o=v;},enumerable:true,configurable:true});x.globalAlpha=0.5;var a=x.globalAlpha;Object.defineProperty(p,'globalAlpha',desc);return a+','+x._o+','+x.globalAlpha;});
 q('saved accessors after proto replace',function(){Object.defineProperty(p,'globalAlpha',{get:function(){return 0.123;},set:function(v){},enumerable:true,configurable:true});set.call(x,0.11);var a=x.globalAlpha;Object.defineProperty(p,'globalAlpha',desc);return a+','+get.call(x);});
 // Foreign realms.
 var foreign=kind==='html'?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
 var fdesc=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(foreign),'globalAlpha');
 q('local accessors foreign receiver',function(){set.call(foreign,0.6);return foreign.globalAlpha;});
 q('foreign accessors local receiver',function(){fdesc.set.call(x,0.7);return alpha(x);});
 q('foreign get local receiver realm value',function(){x.globalAlpha=0.8;return fdesc.get.call(x);});
 q('foreign bad receiver realm',function(){try{fdesc.get.call({});return 'none';}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
 q('local bad receiver realm',function(){try{get.call({});return 'none';}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}return false;});
 q('foreign setter symbol realm',function(){try{fdesc.set.call(x,Symbol());return 'none';}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
 q('local setter symbol on foreign realm',function(){try{set.call(foreign,Symbol());return 'none';}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}return false;});
});
// A removed frame's retained contexts still take an alpha in the browser,
// like lineDashOffset in Phase 1359 and unlike path recording.
ask('lifetime removed frame',function(){
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var x=w.document.createElement('canvas').getContext('2d'),y=w.document.createElement('canvas').getContext('2d'),o=new w.OffscreenCanvas(8,8).getContext('2d');
 var d=Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x),'globalAlpha');
 x.globalAlpha=0.1;y.globalAlpha=0.1;o.globalAlpha=0.1;f.remove();
 d.set.call(x,0.3);Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype,'globalAlpha').set.call(y,0.5);o.globalAlpha=0.7;
 var sym='none';try{d.set.call(x,Symbol());}catch(e){sym=e.name+','+(Object.getPrototypeOf(e)===w.TypeError.prototype);}
 return x.globalAlpha+','+y.globalAlpha+','+o.globalAlpha+','+sym;
});
ask('alpha end',function(){return 'reached';});
