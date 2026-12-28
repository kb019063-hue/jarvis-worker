function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name);}}
['html','off'].forEach(function(kind){
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(20,20).getContext('2d');
 var begin=x.beginPath,close=x.closePath,measure=x.measureText,probe=x.isPointInPath,stroke=x.isPointInStroke;
 x.moveTo(2,2);x.lineTo(14,2);x.lineTo(14,14);
 f.remove();
 ask(kind+' removed control measure type',function(){return typeof measure.call(x,'x');});
 ask(kind+' removed before close',function(){return stroke.call(x,8,8);});
 ask(kind+' removed saved close result',function(){return close.call(x);});
 ask(kind+' removed after close',function(){return stroke.call(x,8,8);});
 ask(kind+' removed before begin',function(){return probe.call(x,12,4);});
 ask(kind+' removed saved begin result',function(){return begin.call(x);});
 ask(kind+' removed after begin',function(){return probe.call(x,12,4);});
 // A live operation still acts on the retained native receiver.
 var local=kind==='html'?CanvasRenderingContext2D.prototype:OffscreenCanvasRenderingContext2D.prototype;
 ask(kind+' removed local begin',function(){return local.beginPath.call(x);});
 ask(kind+' removed after local begin',function(){return probe.call(x,12,4);});
});
ask('removed frame the end',function(){return 'reached';});
