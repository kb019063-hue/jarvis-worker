function OUT(s) { console.log(s); }
function answer(q,f){try{OUT(q+' => '+String(f()));}catch(e){OUT(q+' => threw '+e.name);}}
function error(f){try{f();return 'none';}catch(e){return e.name;}}
function desc(d){return !d?'none':('value' in d?'value:'+typeof d.value+':'+d.writable:'accessor')+':'+d.enumerable+':'+d.configurable;}
var factories=[['linear',[0,0,8,0],'createLinearGradient'],['radial',[4,4,0,4,4,4],'createRadialGradient'],['conic',[0,4,4],'createConicGradient']];
answer('interface typeof',function(){return typeof CanvasGradient;});
answer('interface name length',function(){return CanvasGradient.name+':'+CanvasGradient.length;});
answer('interface global descriptor',function(){return desc(Object.getOwnPropertyDescriptor(window,'CanvasGradient'));});
answer('interface prototype descriptor',function(){return desc(Object.getOwnPropertyDescriptor(CanvasGradient,'prototype'));});
answer('interface own statics',function(){return Object.getOwnPropertyNames(CanvasGradient).sort().join(',');});
answer('interface prototype names',function(){return Object.getOwnPropertyNames(CanvasGradient.prototype).sort().join(',');});
answer('interface prototype parent',function(){return Object.getPrototypeOf(CanvasGradient.prototype)===Object.prototype;});
answer('interface constructor',function(){return CanvasGradient.prototype.constructor===CanvasGradient;});
answer('interface call',function(){return error(function(){CanvasGradient();});});
answer('interface construct',function(){return error(function(){new CanvasGradient();});});
answer('interface method descriptor',function(){return desc(Object.getOwnPropertyDescriptor(CanvasGradient.prototype,'addColorStop'));});
answer('interface method metadata',function(){return CanvasGradient.prototype.addColorStop.name+':'+CanvasGradient.prototype.addColorStop.length;});
answer('interface tag descriptor',function(){return desc(Object.getOwnPropertyDescriptor(CanvasGradient.prototype,Symbol.toStringTag));});
for(var owner=0;owner<2;owner++){
 for(var kind=0;kind<factories.length;kind++){
  (function(owner,kind){
   var c=owner?new OffscreenCanvas(8,8):document.createElement('canvas');c.width=8;c.height=8;
   var ctx=c.getContext('2d'),factory=factories[kind],g=ctx[factory[2]].apply(ctx,factory[1]), q=(owner?'offscreen ':'html ')+factory[0];
   answer(q+' instanceof',function(){return g instanceof CanvasGradient;});
   answer(q+' prototype',function(){return Object.getPrototypeOf(g)===CanvasGradient.prototype;});
   answer(q+' tag',function(){return Object.prototype.toString.call(g);});
   answer(q+' own keys',function(){return Object.getOwnPropertyNames(g).join(',');});
   answer(q+' enumerable keys',function(){return Object.keys(g).join(',');});
   answer(q+' json',function(){return JSON.stringify(g);});
   answer(q+' shared method',function(){return g.addColorStop===CanvasGradient.prototype.addColorStop;});
   answer(q+' distinct instance',function(){return g!==ctx[factory[2]].apply(ctx,factory[1]);});
   answer(q+' structuredClone',function(){return error(function(){structuredClone(g);});});
   answer(q+' nested clone',function(){return error(function(){structuredClone({paint:[g]});});});
   answer(q+' map clone',function(){return error(function(){structuredClone(new Map([[g,1]]));});});
   answer(q+' set clone',function(){return error(function(){structuredClone(new Set([g]));});});
   answer(q+' clone before getter',function(){var read=0;Object.defineProperty(g,'probe',{enumerable:true,configurable:true,get:function(){read++;throw new RangeError();}});var result=error(function(){structuredClone(g);});delete g.probe;return result+':'+read;});
   answer(q+' clone after prototype removed',function(){var fresh=ctx[factory[2]].apply(ctx,factory[1]);Object.setPrototypeOf(fresh,null);return error(function(){structuredClone(fresh);});});
   answer(q+' inheriting ordinary clone',function(){return Object.keys(structuredClone(Object.create(g))).length;});
   answer(q+' prototype-only ordinary clone',function(){return Object.keys(structuredClone(Object.create(CanvasGradient.prototype))).length;});
   answer(q+' worker post',function(){var w=new Worker('data:text/javascript,');try{return error(function(){w.postMessage(g);});}finally{w.terminate();}});
   answer(q+' worker nested post',function(){var w=new Worker('data:text/javascript,');try{return error(function(){w.postMessage({paint:[g]});});}finally{w.terminate();}});
   answer(q+' message port post',function(){var ch=new MessageChannel();try{return error(function(){ch.port1.postMessage(g);});}finally{ch.port1.close();ch.port2.close();}});
   answer(q+' failed clone transfer atomicity',function(){var b=new ArrayBuffer(4);return error(function(){structuredClone({b:b,g:g},{transfer:[b]});})+':'+b.byteLength;});
   answer(q+' failed post transfer atomicity',function(){var b=new ArrayBuffer(4),w=new Worker('data:text/javascript,');try{return error(function(){w.postMessage({b:b,g:g},[b]);})+':'+b.byteLength;}finally{w.terminate();}});
   var args=[[],[0],[NaN,'red'],[Infinity,'red'],[-Infinity,'red'],[Symbol(),'red'],[0,Symbol()],[-.01,'red'],[1.01,'red'],[1e300,'red'],[-1e-300,'red'],[0,''],[0,'not-a-color'],[0,null],[0,undefined],[0,'rgb(broken)'],[0,'red'],[1,'blue'],[.5,'#00ff00'],['0.25','white'],[null,'black'],[true,'blue'],[.5,'currentColor'],[.5,'transparent'],[.5,'rebeccapurple'],[.5,' rgb(10 20 30 / 50%) '],[.5,'hsl(120 50% 50%)'],[.5,'color(display-p3 1 0 0)'],[.5,'CanvasText'],[.5,'inherit'],[.5,'initial'],[.5,'#abcd'],[.5,'color-mix(in srgb, red, blue)']];
   for(var i=0;i<args.length;i++)(function(i){answer(q+' stop '+i,function(){return error(function(){g.addColorStop.apply(g,args[i]);});});})(i);
   var receivers=[null,undefined,{},ctx,g,Object.create(g)];
   for(var ri=0;ri<receivers.length;ri++)(function(ri){answer(q+' direct receiver '+ri,function(){return error(function(){g.addColorStop.call(receivers[ri],0,'red');});});answer(q+' prototype receiver '+ri,function(){return error(function(){CanvasGradient.prototype.addColorStop.call(receivers[ri],0,'red');});});})(ri);
   answer(q+' conversion order',function(){var seq='';g.addColorStop({valueOf:function(){seq+='n';return .5;}},{toString:function(){seq+='s';return 'red';}});return seq;});
   answer(q+' conversion before range',function(){return error(function(){g.addColorStop(-1,{toString:function(){throw new RangeError();}});});});
   answer(q+' finite before string',function(){return error(function(){g.addColorStop(NaN,{toString:function(){throw new RangeError();}});});});
   // Ordinary valid factory / painting controls: the raw pixel questions must
   // stay exactly as main answers them, even where its rasterizer differs.
   var paint=ctx[factory[2]].apply(ctx,factory[1]);paint.addColorStop(0,'red');paint.addColorStop(1,'blue');
   ctx.fillStyle=paint;ctx.strokeStyle=paint;
   answer(q+' fill identity',function(){return ctx.fillStyle===paint;});
   answer(q+' stroke identity',function(){return ctx.strokeStyle===paint;});
   ctx.save();ctx.fillStyle='white';ctx.strokeStyle='black';ctx.restore();
   answer(q+' restored identity',function(){return ctx.fillStyle===paint&&ctx.strokeStyle===paint;});
   ctx.fillRect(0,0,8,8);
   for(var x=0;x<8;x++)(function(x){answer(q+' numeric ramp '+x,function(){return Array.from(ctx.getImageData(x,3,1,1).data).join(',');});})(x);
   answer(q+' own shadow',function(){var old=g.addColorStop;g.addColorStop=7;var yes=g.addColorStop===7;delete g.addColorStop;return yes&&g.addColorStop===old;});
   answer(q+' changed prototype brand',function(){var method=g.addColorStop;Object.setPrototypeOf(g,{});return error(function(){method.call(g,.5,'red');});});
  })(owner,kind);
 }
}
