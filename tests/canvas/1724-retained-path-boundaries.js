function OUT(s) { console.log(s); }
function ask(k,f) { try { OUT(k+' => '+String(f())); } catch (e) { OUT(k+' => throw '+e.name+':'+e.message); } }
function make(kind) {
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var c=kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32);
 return {f:f,w:w,c:c,x:c.getContext('2d')};
}
function initPath(x) {x.beginPath();x.moveTo(2,2);x.lineTo(12,2);x.lineTo(12,12);}
function probe(x) {return x.isPointInStroke(7,2)+','+x.isPointInStroke(7,7)+','+x.isPointInStroke(12,7);}
['html','off'].forEach(function(kind){
 var name=kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D';
 var local=window[name].prototype;
 ['beginPath','closePath'].forEach(function(op){
  var d=make(kind), fn=d.x[op], p=d.w[name].prototype, desc=Object.getOwnPropertyDescriptor(p,op);
  ask(kind+' '+op+' descriptor',function(){return !d.x.hasOwnProperty(op)&&fn===p[op]&&fn!==local[op]&&desc.writable&&desc.enumerable&&desc.configurable&&fn.name===op&&fn.length===0&&!fn.hasOwnProperty('prototype');});
  ask(kind+' '+op+' brand',function(){try{fn.call({});return 'none';}catch(e){return e.name+','+(e instanceof d.w.TypeError)+','+(e instanceof TypeError);}});
  ask(kind+' '+op+' constructor',function(){try{new fn();return 'none';}catch(e){return e.name;}});
  ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
   var a=make(kind),x=a.x,method=door==='saved'?x[op]:local[op];initPath(x);
   if(state==='removed')a.f.remove();
   ask(kind+' '+op+' '+state+' '+door+' path',function(){var value=method.call(x);return String(value)+','+probe(x);});
   ask(kind+' '+op+' '+state+' '+door+' bad receiver',function(){try{method.call({});return 'none';}catch(e){return e.name;}});
  });});
  ask(kind+' '+op+' saved foreign on live receiver',function(){var a=make(kind),method=a.x[op];a.f.remove();var x=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(32,32).getContext('2d');initPath(x);method.call(x);return probe(x);});
  ask(kind+' '+op+' receiver isolation',function(){var a=make(kind),b=make(kind);initPath(a.x);initPath(b.x);a.x[op].call(b.x);return probe(a.x)+';'+probe(b.x);});
 });
});
['html','off'].forEach(function(kind){var a=make(kind),x=a.x;initPath(x);ask(kind+' before removal existing path',function(){return probe(x);});a.f.remove();ask(kind+' after removal existing path',function(){return probe(x);});});
['html','off'].forEach(function(kind){['kept','removed','adopt-before','adopt-after'].forEach(function(state){
 var a=make(kind),x=a.x;x.beginPath();x.rect(2,2,12,12);x.save();var path=new Path2D();path.rect(2,2,12,12);
 if(state==='adopt-before'&&kind==='html')document.adoptNode(a.c);if(state!=='kept')a.f.remove();if(state==='adopt-after'&&kind==='html')document.adoptNode(a.c);
 ask(kind+' '+state+' existing fill/stroke',function(){return x.isPointInPath(6,6)+','+x.isPointInStroke(8,2);});
 ask(kind+' '+state+' supplied Path2D',function(){return x.isPointInPath(path,6,6);});
 ask(kind+' '+state+' restore existing path',function(){x.restore();return x.isPointInPath(6,6)+','+x.isPointInStroke(8,2);});
});});
['before','after'].forEach(function(when){['beginPath','closePath'].forEach(function(op){var a=make('html'),x=a.x,method=x[op];initPath(x);if(when==='before')document.adoptNode(a.c);a.f.remove();if(when==='after')document.adoptNode(a.c);ask(when+' adoption '+op,function(){method.call(x);return probe(x);});});});
ask('end',function(){return 'reached';});
