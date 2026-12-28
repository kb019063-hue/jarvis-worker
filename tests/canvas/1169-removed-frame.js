function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name);}}
['html','off'].forEach(function(kind){
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');
 var move=x.moveTo,line=x.lineTo,rect=x.rect,curve=x.bezierCurveTo,probe=x.isPointInStroke,measure=x.measureText;
 f.remove();
 ask(kind+' removed measure control',function(){return typeof measure.call(x,'x');});
 rect.call(x,2,2,4,4);
 ask(kind+' saved move result',function(){return move.call(x,14,2);});
 curve.call(x,14,6,14,10,14,14);
 ask(kind+' saved move path',function(){return probe.call(x,14,8);});
 rect.call(x,2,20,4,4);
 ask(kind+' saved line result',function(){return line.call(x,14,30);});
 ask(kind+' saved line path',function(){return probe.call(x,8,25);});
 var local=kind==='html'?CanvasRenderingContext2D.prototype:OffscreenCanvasRenderingContext2D.prototype;
 ask(kind+' local move result',function(){return local.moveTo.call(x,20,2);});
 ask(kind+' local line result',function(){return local.lineTo.call(x,20,14);});
 ask(kind+' local path',function(){return probe.call(x,20,8);});
});
ask('removed coordinates the end',function(){return 'reached';});
