function OUT(s) { console.log(s); }
// Phase 1345, finding 1345: shared receiver-checked setLineDash with Blink
// sequence conversion. Every reading answers through getLineDash (itself
// shared since Phase 1139), so invalid calls are seen by what they retain.
function ask(label,f){try{OUT(label+' => '+String(f()));}catch(e){OUT(label+' => throw '+(e&&e.name)+' :: '+(e&&e.message));}}
function failure(f){try{f();return 'none';}catch(e){return e.name;}}
function dash(x){return x.getLineDash().map(function(v){return Object.is(v,-0)?'-0':String(v);}).join(',');}
function prior(x,v){x.setLineDash([7,8]);try{x.setLineDash(v);}catch(e){return 'throw '+e.name+' :: '+e.message+' | '+dash(x);}return dash(x);}
var W=document.getElementById('frame').contentWindow;
['html','off'].forEach(function(kind){
 var x=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');
 var C=kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D,p=C.prototype,fn=x.setLineDash;
 var other=kind==='html'?offscreenOther():new OffscreenCanvas(8,8).getContext('2d');
 function offscreenOther(){return document.createElement('canvas').getContext('2d');}
 function q(s,f){ask(kind+' '+s,f);}
 q('own',function(){return x.hasOwnProperty('setLineDash');});
 q('shared',function(){return fn===p.setLineDash&&fn===other.setLineDash;});
 q('descriptor',function(){var d=Object.getOwnPropertyDescriptor(p,'setLineDash');return [d.writable,d.enumerable,d.configurable,typeof d.value].join(',');});
 q('length name prototype',function(){return [fn.length,fn.name,fn.hasOwnProperty('prototype')].join(',');});
 q('construction',function(){return failure(function(){new fn([1]);});});
 q('different interface',function(){return fn!==(kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d')).setLineDash;});
 q('returns undefined',function(){return String(x.setLineDash([1,2]));});
 // Brand before arity and conversion.
 [undefined,null,{},p,Object.create(x),kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d'),x.canvas,42,'x',new Number(1)].forEach(function(receiver,i){
  q('receiver '+i,function(){var n=0;var e=failure(function(){fn.call(receiver,[{valueOf:function(){n++;throw 1;}}]);});return e+','+n;});
 });
 q('brand message',function(){try{fn.call({},[1]);return 'none';}catch(e){return e.name+' :: '+e.message;}});
 q('brand before arity',function(){try{fn.call({},);}catch(e){return e.name+' :: '+e.message;}return 'none';});
 q('arity zero',function(){x.setLineDash([7,8]);try{fn.call(x);}catch(e){return e.name+' :: '+e.message+' | '+dash(x);}return 'none';});
 q('extra ignored',function(){var n=0;fn.call(x,[9],{valueOf:function(){n++;return 1;}},Symbol());return dash(x)+','+n;});
 q('actual receiver',function(){other.setLineDash([3,4,5]);fn.call(other,[13,14]);return dash(other)+','+dash(x);});
 q('brand after prototype edit',function(){var proto=Object.getPrototypeOf(x),g=x.getLineDash;Object.setPrototypeOf(x,null);try{fn.call(x,[15,16]);return g.call(x).join(',');}finally{Object.setPrototypeOf(x,proto);}});
 // The sequence argument itself.
 q('seq null',function(){return prior(x,null);});
 q('seq undefined',function(){return prior(x,undefined);});
 q('seq number',function(){return prior(x,5);});
 q('seq string',function(){return prior(x,'34');});
 q('seq boolean',function(){return prior(x,true);});
 q('seq bigint',function(){return prior(x,1n);});
 q('seq symbol',function(){return prior(x,Symbol());});
 q('seq function',function(){return prior(x,function(){});});
 q('seq plain object',function(){return prior(x,{});});
 q('seq arraylike',function(){return prior(x,{0:3,1:4,length:2});});
 q('seq dataview',function(){return prior(x,new DataView(new ArrayBuffer(8)));});
 q('seq number object',function(){return prior(x,new Number(5));});
 q('seq set',function(){return prior(x,new Set([5,6]));});
 q('seq typed array',function(){return prior(x,new Uint8Array([7,8]));});
 q('seq float array',function(){return prior(x,new Float64Array([0.5,1.5]));});
 q('seq generator',function(){function* g(){yield 9;yield 10;}return prior(x,g());});
 q('seq arguments',function(){var r;arguments&&0;(function(){r=prior(x,arguments);})(11,12);return r;});
 q('seq string object',function(){return prior(x,new String('34'));});
 q('seq map items are arrays',function(){return prior(x,new Map([[1,2]]));});
 // Items.
 q('items valid types',function(){x.setLineDash(['3',true,null]);return dash(x);});
 q('items wrapper types',function(){x.setLineDash([new Number(6),new String('8')]);return dash(x);});
 q('items array values',function(){x.setLineDash([[5],[]]);return dash(x);});
 q('items date',function(){x.setLineDash([new Date(6),2]);return dash(x);});
 q('items object order',function(){var s='';x.setLineDash([{valueOf:function(){s+='a';return 1;}},{valueOf:function(){s+='b';return 2;}}]);return s+','+dash(x);});
 q('items toprim hint',function(){var h='';x.setLineDash([{ [Symbol.toPrimitive](hint){h=hint;return 7;} },2]);return h+','+dash(x);});
 q('items valueof object tostring',function(){x.setLineDash([{valueOf:function(){return {};},toString:function(){return '9';}},2]);return dash(x);});
 q('items valueof nonfunction',function(){x.setLineDash([{valueOf:5,toString:function(){return '9';}},2]);return dash(x);});
 q('item bigint',function(){return prior(x,[1,10n,3]);});
 q('item symbol',function(){return prior(x,[1,Symbol(),3]);});
 q('item wrapper symbol',function(){return prior(x,[1,Object(Symbol()),3]);});
 q('item wrapper bigint',function(){return prior(x,[1,Object(10n),3]);});
 q('item hole retained',function(){return prior(x,[1,,3]);});
 q('item undefined retained',function(){return prior(x,[3,undefined]);});
 q('item sparse retained',function(){return prior(x,new Array(3));});
 q('item unconvertible',function(){return prior(x,[{valueOf:function(){return {};} ,toString:function(){return {};} },2]);});
 q('item toprim object',function(){return prior(x,[{[Symbol.toPrimitive](){return {};} },2]);});
 q('item toprim nonfunction',function(){return prior(x,[{[Symbol.toPrimitive]:5,valueOf:function(){return 3;}},2]);});
 q('item authored throw',function(){var mm={tag:'item'};x.setLineDash([7,8]);try{x.setLineDash([1,{valueOf:function(){throw mm;}},3]);return 'none';}catch(e){return (e===mm)+','+dash(x);}});
 q('convert all before validity',function(){var s='';x.setLineDash([7,8]);x.setLineDash([{valueOf:function(){s+='a';return 'x';}},{valueOf:function(){s+='b';return 2;}}]);return s+','+dash(x);});
 q('negative then authored throw',function(){var mm={tag:'later'};x.setLineDash([7,8]);try{x.setLineDash([-1,{valueOf:function(){throw mm;}}]);return 'none';}catch(e){return (e===mm)+','+dash(x);}});
 // The iterator protocol, pulled one item at a time and never closed.
 q('iter normal no return',function(){var s='';var it={[Symbol.iterator](){var i=0;var vals=[1,4];return {next(){s+='n';return i<2?{value:vals[i++],done:false}:{done:true};},return(){s+='r';return {};}};}};x.setLineDash(it);return s+','+dash(x);});
 q('iter interleave',function(){var s='';var vals=[{valueOf:function(){s+='x';return 1;}},{valueOf:function(){s+='y';return 2;}}];var i=0;var it={[Symbol.iterator](){return {next(){s+='n';return i<2?{value:vals[i++],done:false}:{done:true};}};}};x.setLineDash(it);return s+','+dash(x);});
 q('iter item throw no return',function(){var s='';var mm={tag:'throw'};var it={[Symbol.iterator](){return {next(){return {value:{valueOf:function(){s+='x';throw mm;}},done:false};},return(){s+='r';return {};}};}};x.setLineDash([7,8]);try{x.setLineDash(it);}catch(e){return s+','+(e===mm)+','+dash(x);}return 'none';});
 q('iter generator finally not run',function(){var s='';function* g(){try{yield {valueOf:function(){s+='x';throw {tag:'gf'};}};}finally{s+='f';}}x.setLineDash([7,8]);try{x.setLineDash(g());}catch(e){return s+','+dash(x);}return 'none';});
 q('iter next throw no return',function(){var s='';var mm={tag:'next'};var it={[Symbol.iterator](){return {next(){throw mm;},return(){s+='r';}};}};x.setLineDash([7,8]);try{x.setLineDash(it);}catch(e){return (e===mm)+','+s+','+dash(x);}return 'none';});
 q('iter method getter throw',function(){var mm={tag:'get'};x.setLineDash([7,8]);try{x.setLineDash({get [Symbol.iterator](){throw mm;}});}catch(e){return (e===mm)+','+dash(x);}return 'none';});
 q('iter method call throw',function(){var mm={tag:'call'};x.setLineDash([7,8]);try{x.setLineDash({[Symbol.iterator](){throw mm;}});}catch(e){return (e===mm)+','+dash(x);}return 'none';});
 q('iter done getter throw',function(){var mm={tag:'done'};x.setLineDash([7,8]);try{x.setLineDash({[Symbol.iterator](){return {next(){return {get done(){throw mm;},value:1};}};}});}catch(e){return (e===mm)+','+dash(x);}return 'none';});
 q('iter value getter throw no return',function(){var s='';var mm={tag:'value'};var it={[Symbol.iterator](){return {next(){return {done:false,get value(){throw mm;}};},return(){s+='r';}};}};x.setLineDash([7,8]);try{x.setLineDash(it);}catch(e){return (e===mm)+','+s+','+dash(x);}return 'none';});
 q('iter method nonfunction',function(){return prior(x,{[Symbol.iterator]:5});});
 q('iter method null',function(){return prior(x,{[Symbol.iterator]:null});});
 q('iter method undefined',function(){return prior(x,{[Symbol.iterator]:undefined});});
 q('iter result nonobject',function(){return prior(x,{[Symbol.iterator](){return 5;}});});
 q('iter result null',function(){return prior(x,{[Symbol.iterator](){return null;}});});
 q('next missing',function(){return prior(x,{[Symbol.iterator](){return {};}});});
 q('next nonfunction',function(){return prior(x,{[Symbol.iterator](){return {next:5};}});});
 q('step nonobject',function(){return prior(x,{[Symbol.iterator](){return {next(){return 5;}};}});});
 q('done truthiness',function(){x.setLineDash({[Symbol.iterator](){var i=0;return {next(){return i++<1?{value:3,done:0}:{value:9,done:'yes'};}};}});return dash(x);});
 q('done symbol truthy',function(){x.setLineDash({[Symbol.iterator](){var i=0;return {next(){return i++<1?{value:3,done:false}:{value:9,done:Symbol()};}};}});return dash(x);});
 q('iter long',function(){var it={[Symbol.iterator](){var i=0;return {next(){return i++<5000?{value:1,done:false}:{done:true};}};}};x.setLineDash(it);return x.getLineDash().length;});
 // True arrays are read by index and length, never through @@iterator.
 q('array own iter ignored',function(){var a=[4,5];a[Symbol.iterator]=function*(){yield 6;yield 7;};x.setLineDash(a);return dash(x);});
 q('array iter nonfunction ignored',function(){var a=[4,5];a[Symbol.iterator]=5;x.setLineDash(a);return dash(x);});
 q('array iter null ignored',function(){var a=[4,5];a[Symbol.iterator]=null;x.setLineDash(a);return dash(x);});
 q('array iter getter ignored',function(){var a=[4,5];Object.defineProperty(a,Symbol.iterator,{get(){throw {tag:'arrget'};}});x.setLineDash(a);return dash(x);});
 q('array subclass iter ignored',function(){var a=Reflect.construct(Array,[6,7],function My(){});a[Symbol.iterator]=function*(){yield 8;};x.setLineDash(a);return dash(x);});
 q('array prototype null',function(){var a=[3,4];Object.setPrototypeOf(a,null);x.setLineDash(a);return dash(x);});
 q('array push during',function(){var a=[{valueOf:function(){a.push(99);return 1;}},2];x.setLineDash(a);return dash(x);});
 q('array pop during',function(){var a=[{valueOf:function(){a.pop();return 1;}},2,3];x.setLineDash(a);return dash(x);});
 q('array replace during',function(){var a=[{valueOf:function(){a[1]=77;return 1;}},2];x.setLineDash(a);return dash(x);});
 q('array shrink during',function(){var a=[{valueOf:function(){a.length=1;return 1;}},2,3];x.setLineDash(a);return dash(x);});
 q('array accessor indices',function(){var a=[0,0];var s='';Object.defineProperty(a,'0',{get(){s+='g';return 5;}});Object.defineProperty(a,'1',{get(){s+='h';return 6;}});x.setLineDash(a);return s+','+dash(x);});
 q('array foreign realm',function(){var a=W.Array.of(13,14);x.setLineDash(a);return dash(x);});
 q('typed array own iter used',function(){var a=new Uint8Array([3,4]);a[Symbol.iterator]=function*(){yield 9;};x.setLineDash(a);return dash(x);});
 // Values: doubles are validated as written, then narrowed to float.
 var cases=[[],[1],[1,2,3],[0,0],[0,2,0],[-0,2],[0.5,1.25],[0.1,0.2],[1e-40,2e-40],[1e-300,2],[5e-324,2],[1e30,2],[3e38,2],[1e40,2],[3.4028234663852886e38,2],[3.4028236e38,2],[Number.MAX_VALUE,2],[-1e-300,2],[-5e-324,2],[-1,2],[2,-1],[NaN,2],[Infinity,2],[1e309,2],[-1e40,2]];
 cases.forEach(function(d,i){
  q('value '+i,function(){x.setLineDash([7,8]);x.setLineDash(d);return dash(x);});
 });
 // State around the setter.
 q('own shadow restore',function(){fn.call(x,[1,2]);x.setLineDash=function(){return 7;};var first=x.setLineDash();delete x.setLineDash;return first===7&&dash(x)==='1,2'&&x.setLineDash===fn;});
 q('prototype replacement',function(){var d=Object.getOwnPropertyDescriptor(p,'setLineDash');try{Object.defineProperty(p,'setLineDash',{value:function(){return 123;},writable:true,enumerable:true,configurable:true});return x.setLineDash([1])===123&&other.setLineDash([1])===123;}finally{Object.defineProperty(p,'setLineDash',d);}});
 q('prototype deletion saved',function(){var d=Object.getOwnPropertyDescriptor(p,'setLineDash');try{delete p.setLineDash;fn.call(x,[15,16]);return dash(x);}finally{Object.defineProperty(p,'setLineDash',d);}});
 q('saved state',function(){x.setLineDash([2,3]);x.lineDashOffset=4;x.save();x.setLineDash([4,5,6]);x.lineDashOffset=7;return dash(x)+';'+x.lineDashOffset;});
 q('restored state',function(){x.restore();return dash(x)+';'+x.lineDashOffset;});
 q('offset unaffected',function(){x.lineDashOffset=11;x.setLineDash([1,2]);return x.lineDashOffset;});
 q('resized state',function(){x.canvas.width=9;return dash(x)+';'+x.lineDashOffset;});
 if(kind==='html') q('reset clears',function(){x.setLineDash([6,7]);x.reset();return dash(x);});
 // Foreign realms, both borrowing directions.
 var foreign=kind==='html'?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
 var foreignFn=foreign.setLineDash;
 q('local fn foreign receiver',function(){fn.call(foreign,[13,14]);return foreign.getLineDash().join(',');});
 q('foreign fn local receiver',function(){foreignFn.call(x,[17,18]);return dash(x);});
 q('foreign fn bad receiver realm',function(){try{foreignFn.call({});return 'none';}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
 q('local fn symbol item realm',function(){try{fn.call(x,[Symbol()]);return 'none';}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}return false;});
 q('foreign fn symbol item realm',function(){try{foreignFn.call(foreign,[Symbol()]);return 'none';}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
});
// A removed frame's retained contexts still take a dash in the browser,
// unlike the path-recording operations of Phases 1251-1318.
ask('lifetime removed frame',function(){
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var x=w.document.createElement('canvas').getContext('2d'),y=w.document.createElement('canvas').getContext('2d'),o=new w.OffscreenCanvas(8,8).getContext('2d');
 var saved=x.setLineDash;
 x.setLineDash([1,2]);y.setLineDash([1,2]);o.setLineDash([1,2]);f.remove();
 saved.call(x,[3,4]);CanvasRenderingContext2D.prototype.setLineDash.call(y,[5,6]);o.setLineDash([7,8]);
 return x.getLineDash().join(',')+','+y.getLineDash().join(',')+','+o.getLineDash().join(',');
});
ask('lifetime removal during conversion',function(){
 function trial(offscreen){
  var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
  var x=offscreen?new w.OffscreenCanvas(8,8).getContext('2d'):w.document.createElement('canvas').getContext('2d');
  x.setLineDash([1,2]);
  var vals=[{valueOf:function(){f.remove();return 9;}},{valueOf:function(){return 10;}}];var i=0;
  var it={[Symbol.iterator](){return {next(){return i<2?{value:vals[i++],done:false}:{done:true};}};}};
  x.setLineDash(it);return x.getLineDash().join(',');
 }
 return trial(false)+','+trial(true);
});
ask('dash setter end',function(){return 'reached';});
