function OUT(s) { console.log(s); }
// Phase 1139, finding 1139: shared read-only producer of ordinary dash arrays.
function ask(label,f){try{OUT(label+' => '+String(f()));}catch(e){OUT(label+' => throw '+e.name);}}
function failure(f){try{f();return 'none';}catch(e){return e.name;}}
var html=document.createElement('canvas').getContext('2d'),off=new OffscreenCanvas(8,8).getContext('2d');
['html','off'].forEach(function(kind){
 var x=kind==='html'?html:off,C=kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D,p=C.prototype,fn=x.getLineDash;
 var other=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');
 function q(s,f){ask(kind+' '+s,f);}
 q('own',function(){return x.hasOwnProperty('getLineDash');});
 q('shared',function(){return fn===p.getLineDash&&fn===other.getLineDash;});
 q('descriptor',function(){var d=Object.getOwnPropertyDescriptor(p,'getLineDash');return [d.writable,d.enumerable,d.configurable,typeof d.value].join(',');});
 q('length',function(){return fn.length;});q('name',function(){return fn.name;});
 q('construction',function(){return failure(function(){new fn();});});
 q('no function prototype',function(){return !fn.hasOwnProperty('prototype');});
 q('different interface methods',function(){return fn!==(kind==='html'?off:html).getLineDash;});
 [undefined,null,{},p,Object.create(x),kind==='html'?off:html,42,'x',x.canvas,new Number(1)].forEach(function(receiver,i){
  q('receiver '+i,function(){var n=0;var e=failure(function(){fn.call(receiver,{valueOf:function(){n++;throw 1;},toString:function(){n++;throw 1;}});});return e+','+n;});
 });
 q('ignore arguments',function(){var n=0;var v={toString:function(){n++;throw 1;},valueOf:function(){n++;throw 1;}};return Array.isArray(fn.call(x,v,Symbol()))&&n===0;});
 x.setLineDash([1,2]);other.setLineDash([3,4,5]);
 q('actual receiver',function(){return fn.call(other).join(',')==='3,4,5,3,4,5'&&fn.call(x).join(',')==='1,2';});
 q('native brand after prototype edit',function(){var proto=Object.getPrototypeOf(x);Object.setPrototypeOf(x,null);try{return fn.call(x).join(',');}finally{Object.setPrototypeOf(x,proto);}});
 q('prototype replacement',function(){var d=Object.getOwnPropertyDescriptor(p,'getLineDash');try{Object.defineProperty(p,'getLineDash',{value:function(){return 123;},writable:true,enumerable:true,configurable:true});return x.getLineDash()===123&&other.getLineDash()===123;}finally{if(d)Object.defineProperty(p,'getLineDash',d);else delete p.getLineDash;}});
 q('prototype deletion',function(){var d=Object.getOwnPropertyDescriptor(p,'getLineDash');try{delete p.getLineDash;return !('getLineDash' in x)&&!('getLineDash' in other)&&Array.isArray(fn.call(x));}finally{if(d)Object.defineProperty(p,'getLineDash',d);}});
 q('own shadow deletion',function(){x.getLineDash=function(){return 7;};try{var first=x.getLineDash();delete x.getLineDash;return first===7&&x.getLineDash().join(',')==='1,2';}finally{if(x.getLineDash!==fn)x.getLineDash=fn;}});
 var a=fn.call(x),b=fn.call(x);
 q('array interface',function(){return Array.isArray(a)&&Object.getPrototypeOf(a)===Array.prototype&&Object.prototype.toString.call(a)==='[object Array]';});
 q('fresh copies',function(){return a!==b&&a.join(',')===b.join(',');});
 q('ordinary own names',function(){return Object.getOwnPropertyNames(a).join(',');});
 q('ordinary index descriptor',function(){var d=Object.getOwnPropertyDescriptor(a,'0');return [d.value,d.writable,d.enumerable,d.configurable].join(',');});
 q('ordinary length descriptor',function(){var d=Object.getOwnPropertyDescriptor(a,'length');return [d.value,d.writable,d.enumerable,d.configurable].join(',');});
 q('copy independent',function(){a[0]=99;a.push(10);a.length=1;return fn.call(x).join(',')==='1,2'&&b.join(',')==='1,2';});
 q('cloneable',function(){var c=structuredClone(b);return c!==b&&c.join(',')===b.join(',');});
 q('freezing copy',function(){Object.freeze(b);x.setLineDash([6,7]);return b.join(',')==='1,2'&&fn.call(x).join(',')==='6,7';});
 q('snapshot survives reset',function(){var c=fn.call(x);x.reset();return c.join(',')==='6,7'&&fn.call(x).length===0;});
 var cases=[[],[1],[1,2],[1,2,3],[0,0],[0,2,0],[0.5,1.25],[-0,2],[0.1,0.2],[1e-40,2e-40],[1e30,2e30],[1e40,2],[-1,2],[NaN,2],[Infinity,2]];
 cases.forEach(function(d,i){
  x.setLineDash([8,9]);x.setLineDash(d);
  q('numeric '+i,function(){return fn.call(x).map(function(v){return Object.is(v,-0)?'-0':String(v);}).join(',');});
  q('numeric '+i+' repeated snapshot',function(){return fn.call(x)!==fn.call(x)&&fn.call(x).join(',')===fn.call(x).join(',');});
 });
 x.setLineDash([2,3]);x.lineDashOffset=4;x.save();x.setLineDash([4,5,6]);x.lineDashOffset=7;
 q('saved state active',function(){return fn.call(x).join(',')+';'+x.lineDashOffset;});
 x.restore();q('restored state',function(){return fn.call(x).join(',')+';'+x.lineDashOffset;});
 x.canvas.width=9;q('resized state',function(){return fn.call(x).join(',')+';'+x.lineDashOffset;});
 var W=document.getElementById('frame').contentWindow,foreign=kind==='html'?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
 foreign.setLineDash([3,7]);var foreignFn=foreign.getLineDash;
 q('local operation foreign receiver result realm',function(){var a=fn.call(foreign);return a.join(',')==='3,7'&&Object.getPrototypeOf(a)===W.Array.prototype&&Object.getPrototypeOf(a)!==Array.prototype;});
 q('foreign operation local receiver result realm',function(){var a=foreignFn.call(x);return Object.getPrototypeOf(a)===Array.prototype&&Object.getPrototypeOf(a)!==W.Array.prototype;});
 q('foreign invalid receiver error realm',function(){try{foreignFn.call({});}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
 q('cross realm primitive error realm',function(){try{foreignFn.call(1);}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
 q('foreign receiver without public prototype',function(){var proto=Object.getPrototypeOf(foreign);Object.setPrototypeOf(foreign,null);try{return Object.getPrototypeOf(fn.call(foreign))===W.Array.prototype;}finally{Object.setPrototypeOf(foreign,proto);}});
});
ask('dash read the end',function(){return 'reached';});
