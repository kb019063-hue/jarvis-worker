function OUT(s) { console.log(s); }
// Phase 1401, finding 1401: shared receiver-checked reset on both context
// prototypes. State is set up dirty, reset, and read back field by field.
function ask(label,f){try{OUT(label+' => '+String(f()));}catch(e){OUT(label+' => throw '+(e&&e.name)+' :: '+(e&&e.message));}}
function failure(f){try{f();return 'none';}catch(e){return e.name;}}
var W=document.getElementById('frame').contentWindow;
['html','off'].forEach(function(kind){
 var x=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(16,16).getContext('2d');
 var C=kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D,p=C.prototype,fn=x.reset;
 var other=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');
 function q(s,f){ask(kind+' '+s,f);}
 q('own',function(){return x.hasOwnProperty('reset');});
 q('shared',function(){return fn===p.reset&&fn===other.reset;});
 q('descriptor',function(){var d=Object.getOwnPropertyDescriptor(p,'reset');return [typeof d.value,d.writable,d.enumerable,d.configurable,d.value.length,d.value.name,d.value.hasOwnProperty('prototype')].join(',');});
 q('construction',function(){return failure(function(){new fn();});});
 q('different interface',function(){var o=kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d');return fn!==o.reset;});
 q('returns undefined',function(){return String(fn.call(x));});
 [undefined,null,{},p,Object.create(x),kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d'),x.canvas,42,'x',new Number(1)].forEach(function(receiver,i){
  q('receiver '+i,function(){return failure(function(){fn.call(receiver);});});
 });
 q('brand message',function(){try{fn.call({});return 'none';}catch(e){return e.name+' :: '+e.message;}});
 q('brand leaves other interface untouched',function(){var o=kind==='html'?new OffscreenCanvas(8,8).getContext('2d'):document.createElement('canvas').getContext('2d');o.globalAlpha=0.5;try{fn.call(o);}catch(e){}return o.globalAlpha;});
 function dirty(){x.setLineDash([2,3]);x.lineDashOffset=4;x.globalAlpha=0.5;x.lineWidth=5;x.strokeStyle='#ff0000';x.fillStyle='#00ff00';x.lineCap='round';x.font='bold 20px serif';x.shadowBlur=7;x.shadowOffsetX=2;x.direction='rtl';x.globalCompositeOperation='multiply';x.beginPath();x.rect(1,1,4,4);}
 q('clears dash and offset',function(){dirty();x.reset();return x.getLineDash().join(',')+'|'+x.lineDashOffset;});
 q('clears alpha and width',function(){dirty();x.reset();return x.globalAlpha+','+x.lineWidth;});
 q('clears styles',function(){dirty();x.reset();return x.strokeStyle+','+x.fillStyle;});
 q('clears lineCap font direction composite',function(){dirty();x.reset();return [x.lineCap,x.font,x.direction,x.globalCompositeOperation].join(',');});
 q('clears shadow numbers',function(){dirty();x.reset();return x.shadowBlur+','+x.shadowOffsetX+','+x.shadowOffsetY;});
 q('clears path',function(){dirty();x.reset();return x.isPointInPath(2,2);});
 q('clears pixels',function(){x.fillStyle='#ff0000';x.fillRect(0,0,4,4);x.reset();return x.getImageData(1,1,1,1).data.join(',');});
 q('draws again after reset',function(){x.reset();x.fillStyle='#00ff00';x.fillRect(0,0,4,4);return x.getImageData(1,1,1,1).data.join(',');});
 q('clears clip and transform',function(){x.save();x.rect(0,0,2,2);x.clip();x.translate(3,3);x.reset();x.fillStyle='#0000ff';x.fillRect(0,0,4,4);return x.getImageData(0,0,1,1).data.join(',')+';'+x.getImageData(3,3,1,1).data.join(',');});
 q('stack discarded',function(){x.globalAlpha=0.3;x.save();x.globalAlpha=0.9;x.save();x.globalAlpha=0.5;x.reset();x.restore();x.restore();return x.globalAlpha;});
 q('gradient paint cleared',function(){var g=x.createLinearGradient(0,0,1,1);g.addColorStop(0,'#ff0000');x.fillStyle=g;x.reset();return String(x.fillStyle);});
 q('pattern paint cleared',function(){x.fillStyle=x.createPattern(document.createElement('canvas'),'repeat');x.reset();return String(x.fillStyle);});
 q('twice is fine and state lives',function(){x.reset();x.reset();x.setLineDash([1]);x.lineDashOffset=2;return x.getLineDash().join(',')+','+x.lineDashOffset;});
 // Prototype doors.
 q('own shadow then delete',function(){x.reset=function(){};var a=x.reset===p.reset;delete x.reset;return a+','+(x.reset===p.reset);});
 q('proto replace',function(){var d=Object.getOwnPropertyDescriptor(p,'reset');var n=0;Object.defineProperty(p,'reset',{value:function(){n++;return 123;},writable:true,enumerable:true,configurable:true});var a=x.reset();Object.defineProperty(p,'reset',d);x.globalAlpha=0.4;fn.call(x);return a+','+n+','+x.globalAlpha;});
 q('proto delete',function(){var d=Object.getOwnPropertyDescriptor(p,'reset');delete p.reset;var a=typeof x.reset;Object.defineProperty(p,'reset',d);return a+','+(x.reset===fn);});
 // Foreign realms.
 var foreign=kind==='html'?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
 var foreignFn=foreign.reset;
 q('local fn foreign receiver',function(){foreign.globalAlpha=0.4;foreign.fillStyle='#ff0000';foreign.fillRect(0,0,4,4);fn.call(foreign);return foreign.globalAlpha+','+foreign.getImageData(1,1,1,1).data.join(',');});
 q('foreign fn local receiver',function(){x.globalAlpha=0.4;foreignFn.call(x);return x.globalAlpha;});
 q('foreign bad receiver realm',function(){try{foreignFn.call({});return 'none';}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
 q('local bad receiver realm',function(){try{fn.call({});return 'none';}catch(e){return Object.getPrototypeOf(e)===TypeError.prototype;}return false;});
});
// A removed frame's retained contexts still reset in the browser, like the
// dash operations of Phases 1345 and 1359.
ask('lifetime removed frame',function(){
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var x=w.document.createElement('canvas').getContext('2d'),y=w.document.createElement('canvas').getContext('2d'),o=new w.OffscreenCanvas(8,8).getContext('2d');
 var saved=x.reset;
 x.fillStyle='#ff0000';x.fillRect(0,0,4,4);x.globalAlpha=0.5;
 y.fillStyle='#ff0000';y.fillRect(0,0,4,4);y.globalAlpha=0.5;
 o.fillStyle='#ff0000';o.fillRect(0,0,4,4);o.globalAlpha=0.5;
 f.remove();
 saved.call(x);CanvasRenderingContext2D.prototype.reset.call(y);o.reset();
 return x.globalAlpha+','+x.getImageData(1,1,1,1).data.join(',')+';'+y.globalAlpha+','+y.getImageData(1,1,1,1).data.join(',')+';'+o.globalAlpha+','+o.getImageData(1,1,1,1).data.join(',');
});
ask('reset end',function(){return 'reached';});
