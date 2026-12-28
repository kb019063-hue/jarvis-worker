function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name);}}
function make(kind){var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,c=kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32);return {f:f,w:w,c:c,x:c.getContext('2d')};}
['html','off'].forEach(function(kind){
 var h=make(kind),x=h.x,p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype,fp=h.w[kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D'].prototype,fn=x.rect,other=make(kind).x,d=Object.getOwnPropertyDescriptor(fp,'rect');
 ask(kind+' shared descriptor',function(){return !x.hasOwnProperty('rect')&&fn===fp.rect&&fn!==p.rect&&d.writable&&d.enumerable&&d.configurable&&fn.name==='rect'&&fn.length===4&&!fn.hasOwnProperty('prototype');});
 ask(kind+' receiver isolation',function(){fn.call(other,2,2,8,8);return x.isPointInStroke(6,2)+','+other.isPointInStroke(6,2);});
 ask(kind+' live-local foreign',function(){p.rect.call(x,2,2,8,8);return x.isPointInStroke(6,2);});
 ['ordinary','negative width','negative height','zero width','zero height','fraction','nonfinite','overflow'].forEach(function(v){
  var q=make(kind).x,args={ordinary:[2,2,8,8],'negative width':[10,2,-8,8],'negative height':[2,10,8,-8],'zero width':[2,2,0,8],'zero height':[2,2,8,0],fraction:[2.5,2,8,8],nonfinite:[NaN,2,8,8],overflow:[1e40,2,8,8]}[v];
  ask(kind+' native '+v,function(){p.rect.apply(q,args);return q.isPointInStroke(6,2)+','+q.isPointInStroke(2,6);});
 });
 ['kept','removed'].forEach(function(state){
  var a=make(kind),q=a.x,saved=q.rect,probe=q.isPointInStroke,E=a.w.TypeError;if(state==='removed')a.f.remove();
  ['saved','local'].forEach(function(door){var r=door==='saved'?saved:p.rect;
   ask(kind+' '+state+' '+door+' path',function(){r.call(q,2,2,8,8);return probe.call(q,6,2);});
   ask(kind+' '+state+' '+door+' conversion',function(){var seen='';r.call(q,{valueOf:function(){seen+='x';return NaN;}},{valueOf:function(){seen+='y';return 2;}},{valueOf:function(){seen+='w';return 8;}},{valueOf:function(){seen+='h';return 8;}});return seen;});
   ask(kind+' '+state+' '+door+' brand first',function(){var seen='';try{r.call({}, {valueOf:function(){seen+='x';return 1;}},2,3,4);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
   ask(kind+' '+state+' '+door+' arity first',function(){var seen='';try{r.call(q,{valueOf:function(){seen+='x';return 1;}},2,3);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
   ask(kind+' '+state+' '+door+' throw order',function(){var seen='',marker={};try{r.call(q,{valueOf:function(){seen+='x';return 1;}},{valueOf:function(){seen+='y';throw marker;}},{valueOf:function(){seen+='w';return 1;}},1);}catch(e){return seen+':'+(e===marker);}return seen+':none';});
   ask(kind+' '+state+' '+door+' error realm',function(){try{r.call(q,Symbol(),2,3,4);}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  });
 });
 var b=make(kind),seen='';b.x.rect({valueOf:function(){seen+='x';b.f.remove();return 2;}},{valueOf:function(){seen+='y';return 2;}},{valueOf:function(){seen+='w';return 8;}},{valueOf:function(){seen+='h';return 8;}});
 ask(kind+' removal during conversion',function(){return seen+','+b.x.isPointInStroke(6,2);});
});
['before','after'].forEach(function(when){var h=make('html'),r=h.x.rect,probe=h.x.isPointInStroke;if(when==='before')document.adoptNode(h.c);h.f.remove();if(when==='after')document.adoptNode(h.c);ask(when+' adoption',function(){r.call(h.x,2,2,8,8);return probe.call(h.x,6,2);});});
ask('rect end',function(){return 'reached';});
