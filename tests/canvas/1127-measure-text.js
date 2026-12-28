function OUT(s) { console.log(s); }
// Phase 1127, finding 1127: actual receiver, conversion order and result realm.
function answer(label, f) { try { OUT(label+' => '+String(f())); } catch(e) { OUT(label+' => throw '+e.name); } }
function fails(f) { try { f(); return 'none'; } catch(e) { return e.name; } }
var fields=['width','actualBoundingBoxLeft','actualBoundingBoxRight','actualBoundingBoxAscent','actualBoundingBoxDescent','fontBoundingBoxAscent','fontBoundingBoxDescent','hangingBaseline','alphabeticBaseline','ideographicBaseline'];
var html=document.createElement('canvas').getContext('2d'),off=new OffscreenCanvas(8,8).getContext('2d');
['html','off'].forEach(function(kind) {
    var ctx=kind==='html'?html:off, C=kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D;
    var proto=C.prototype, method=ctx.measureText, other=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');
    function q(s,f) { answer(kind+' '+s,f); }
    q('own',function(){return ctx.hasOwnProperty('measureText');});
    q('shared',function(){return method===other.measureText&&method===proto.measureText;});
    q('descriptor',function(){var d=Object.getOwnPropertyDescriptor(proto,'measureText');return [d.writable,d.enumerable,d.configurable,typeof d.value].join(',');});
    q('name',function(){return method.name;});q('length',function(){return method.length;});
    q('construct',function(){return fails(function(){new method('x');});});
    q('no function prototype',function(){return !method.hasOwnProperty('prototype');});
    [undefined,null,{},proto,Object.create(ctx),kind==='html'?off:html,42,'text'].forEach(function(receiver,i){
        q('receiver '+i,function(){var n=0;var err=fails(function(){method.call(receiver,{toString:function(){n++;return 'x';}});});return err+','+n;});
        q('receiver missing '+i,function(){return fails(function(){method.call(receiver);});});
    });
    q('missing',function(){return fails(function(){method.call(ctx);});});
    q('symbol',function(){return fails(function(){method.call(ctx,Symbol('x'));});});
    ['undefined','null','true','123','-0','NaN','Infinity','12n'].forEach(function(source){
        q('stringify '+source,function(){var value=eval(source),a=method.call(ctx,value),b=method.call(ctx,String(value));return fields.every(function(k){return Object.is(a[k],b[k]);});});
    });
    q('to primitive string',function(){var trace='';var value={};value[Symbol.toPrimitive]=function(hint){trace+=hint;return 'AV';};return method.call(ctx,value).width===ctx.measureText('AV').width&&trace==='string';});
    q('fallback string first',function(){var trace='';var value={toString:function(){trace+='s';return {};},valueOf:function(){trace+='v';return 'AV';}};return method.call(ctx,value).width===ctx.measureText('AV').width&&trace==='sv';});
    q('conversion throw identity',function(){var marker={};try{method.call(ctx,{toString:function(){throw marker;}});}catch(e){return e===marker;}return false;});
    q('conversion returns symbol',function(){return fails(function(){method.call(ctx,{toString:function(){return Symbol();}});});});
    q('conversion mutation before measure',function(){ctx.font='10px sans-serif';var m=method.call(ctx,{toString:function(){ctx.font='30px sans-serif';return 'AV';}});return m.width===ctx.measureText('AV').width;});
    q('conversion recursive',function(){var n=0;var m=method.call(ctx,{toString:function(){n++;method.call(ctx,'inner');return 'outer';}});return n===1&&m.width===ctx.measureText('outer').width;});
    q('extra not converted',function(){return method.call(ctx,'AV',{toString:function(){throw 1;}}).width===ctx.measureText('AV').width;});
    ctx.font='20px sans-serif';other.font='40px sans-serif';
    q('borrow actual owner',function(){return method.call(other,'AV').width===other.measureText('AV').width&&method.call(other,'AV').width!==ctx.measureText('AV').width;});
    q('native brand without prototype',function(){var p=Object.getPrototypeOf(ctx);Object.setPrototypeOf(ctx,null);try{return method.call(ctx,'AV') instanceof TextMetrics;}finally{Object.setPrototypeOf(ctx,p);}});
    q('prototype replacement',function(){var d=Object.getOwnPropertyDescriptor(proto,'measureText');try{Object.defineProperty(proto,'measureText',{value:function(){return 123;},writable:true,enumerable:true,configurable:true});return ctx.measureText()===123&&other.measureText()===123;}finally{if(d)Object.defineProperty(proto,'measureText',d);else delete proto.measureText;}});
    q('prototype deletion',function(){var d=Object.getOwnPropertyDescriptor(proto,'measureText');try{delete proto.measureText;return !('measureText' in ctx)&&!('measureText' in other)&&method.call(ctx,'AV') instanceof TextMetrics;}finally{if(d)Object.defineProperty(proto,'measureText',d);}});
    var m=method.call(ctx,'AV'),values=fields.map(function(k){return m[k];});
    q('snapshot interface',function(){return Object.getPrototypeOf(m)===TextMetrics.prototype&&m instanceof TextMetrics&&Object.prototype.toString.call(m)==='[object TextMetrics]';});
    q('snapshot own',function(){return Object.getOwnPropertyNames(m).length===0&&JSON.stringify(m)==='{}';});
    q('snapshot fresh',function(){return method.call(ctx,'AV')!==m;});
    fields.forEach(function(k){
        q('snapshot '+k+' readonly',function(){return (function(){'use strict';return fails(function(){m[k]=7;});})()==='TypeError'&&m[k]===values[fields.indexOf(k)];});
        q('snapshot '+k+' forged',function(){var get=Object.getOwnPropertyDescriptor(TextMetrics.prototype,k).get;return fails(function(){get.call(Object.create(m));});});
    });
    ctx.font='60px serif';ctx.textAlign='right';ctx.textBaseline='top';ctx.canvas.width=10;
    q('snapshot retained',function(){return fields.every(function(k,i){return Object.is(m[k],values[i]);});});
    q('clone refusal',function(){return fails(function(){structuredClone(m);});});
    q('clone altered prototype',function(){Object.setPrototypeOf(m,null);return fails(function(){structuredClone(m);});});
    var W=document.getElementById('frame').contentWindow,foreign=kind==='html'?W.document.createElement('canvas').getContext('2d'):new W.OffscreenCanvas(8,8).getContext('2d');
    q('local method foreign result',function(){return Object.getPrototypeOf(method.call(foreign,'x'))===W.TextMetrics.prototype;});
    q('foreign method local result',function(){return Object.getPrototypeOf(foreign.measureText.call(ctx,'x'))===TextMetrics.prototype;});
    q('foreign invalid error realm',function(){try{foreign.measureText.call({},{toString:function(){throw 1;}});}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
    q('foreign missing error realm',function(){try{foreign.measureText.call(ctx);}catch(e){return Object.getPrototypeOf(e)===W.TypeError.prototype;}return false;});
    q('receiver intrinsic after prototype edit',function(){var p=Object.getPrototypeOf(foreign);Object.setPrototypeOf(foreign,{});try{return Object.getPrototypeOf(method.call(foreign,'x'))===W.TextMetrics.prototype;}finally{Object.setPrototypeOf(foreign,p);}});
});
answer('measure text the end',function(){return 'reached';});
