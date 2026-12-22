function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name);}}
function make(kind){var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,c=kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32);return {f:f,w:w,c:c,x:c.getContext('2d')};}
['html','off'].forEach(function(kind){
 var h=make(kind),x=h.x,p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype,fp=h.w[kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D'].prototype,fn=x.bezierCurveTo,other=make(kind).x,d=Object.getOwnPropertyDescriptor(fp,'bezierCurveTo');
 ask(kind+' shared descriptor',function(){return !x.hasOwnProperty('bezierCurveTo')&&fn===fp.bezierCurveTo&&fn!==p.bezierCurveTo&&d.writable&&d.enumerable&&d.configurable&&fn.name==='bezierCurveTo'&&fn.length===6&&!fn.hasOwnProperty('prototype');});
 ask(kind+' receiver isolation',function(){other.moveTo(2,2);fn.call(other,2,2,14,14,14,14);return x.isPointInStroke(8,8)+','+other.isPointInStroke(8,8);});
 ['kept','removed'].forEach(function(state){
  ['saved','local'].forEach(function(door){var a=make(kind),q=a.x,saved=q.bezierCurveTo,probe=q.isPointInStroke,E=a.w.TypeError,r=door==='saved'?saved:p.bezierCurveTo;q.moveTo(2,2);if(state==='removed')a.f.remove();
   ask(kind+' '+state+' '+door+' path',function(){r.call(q,2,2,14,14,14,14);return probe.call(q,8,8);});
   ask(kind+' '+state+' '+door+' conversion',function(){var seen='',vals=[];for(var i=0;i<6;i++)(function(n){vals.push({valueOf:function(){seen+=n;return n===0?NaN:n;}});})(i);r.apply(q,vals);return seen;});
   ask(kind+' '+state+' '+door+' brand first',function(){var seen='';try{r.call({}, {valueOf:function(){seen+='x';return 1;}},2,3,4,5,6);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
   ask(kind+' '+state+' '+door+' arity first',function(){var seen='';try{r.call(q,{valueOf:function(){seen+='x';return 1;}},2,3,4,5);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
   ask(kind+' '+state+' '+door+' throw order',function(){var seen='',marker={};try{r.call(q,{valueOf:function(){seen+='x';return 1;}},{valueOf:function(){seen+='y';throw marker;}},{valueOf:function(){seen+='w';return 1;}},1,1,1);}catch(e){return seen+':'+(e===marker);}return seen+':none';});
   ask(kind+' '+state+' '+door+' error realm',function(){try{r.call(q,Symbol(),2,3,4,5,6);}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  });
 });
 var b=make(kind),seen='';b.x.moveTo(2,2);var args=[];for(var i=0;i<6;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)b.f.remove();return n<2?2:14;}});})(i);b.x.bezierCurveTo.apply(b.x,args);
 ask(kind+' removal during conversion',function(){return seen+','+b.x.isPointInStroke(8,8);});
});
['before','after'].forEach(function(when){var h=make('html'),r=h.x.bezierCurveTo,probe=h.x.isPointInStroke;h.x.moveTo(2,2);if(when==='before')document.adoptNode(h.c);h.f.remove();if(when==='after')document.adoptNode(h.c);ask(when+' adoption',function(){r.call(h.x,2,2,14,14,14,14);return probe.call(h.x,8,8);});});
ask('bezier end',function(){return 'reached';});
