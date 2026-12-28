function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name);}}
function make(kind){var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,c=kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32);return {f:f,w:w,c:c,x:c.getContext('2d')};}
['html','off'].forEach(function(kind){
 var h=make(kind),x=h.x,p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype,fp=h.w[kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D'].prototype,fn=x.arc,other=make(kind).x,d=Object.getOwnPropertyDescriptor(fp,'arc');
 ask(kind+' shared descriptor',function(){return !x.hasOwnProperty('arc')&&fn===fp.arc&&fn!==p.arc&&d.writable&&d.enumerable&&d.configurable&&fn.name==='arc'&&fn.length===5&&!fn.hasOwnProperty('prototype');});
 ask(kind+' construction',function(){try{new fn(1,2,3,4,5);return 'none';}catch(e){return e.name;}});
 ask(kind+' tiny representable negative radius message',function(){try{p.arc.call(x,8,8,-1e-45,0,1);}catch(e){return e.name+','+e.message;}return 'none';});
 ask(kind+' fractional negative radius message',function(){try{p.arc.call(x,8,8,-1.234567891,0,1);}catch(e){return e.name+','+e.message;}return 'none';});
 ask(kind+' receiver isolation',function(){fn.call(other,8,8,6,0,Math.PI*2);return x.isPointInStroke(14,8)+','+other.isPointInStroke(14,8);});
 ask(kind+' foreign operation on local after removal',function(){var f=make(kind),r=f.x.arc,q=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(32,32).getContext('2d');f.f.remove();r.call(q,8,8,6,0,Math.PI*2);return q.isPointInStroke(14,8);});
 ['kept','removed'].forEach(function(state){
  ['saved','local'].forEach(function(door){var a=make(kind),q=a.x,saved=q.arc,probe=q.isPointInStroke,E=a.w.TypeError,D=a.w.DOMException,r=door==='saved'?saved:p.arc;if(state==='removed')a.f.remove();
   ask(kind+' '+state+' '+door+' path',function(){r.call(q,8,8,6,0,Math.PI*2);return probe.call(q,14,8);});
   ask(kind+' '+state+' '+door+' conversion',function(){var seen='',vals=[];for(var i=0;i<5;i++)(function(n){vals.push({valueOf:function(){seen+=n;return n===0?NaN:n;}});})(i);r.apply(q,vals);return seen;});
   ask(kind+' '+state+' '+door+' brand first',function(){var seen='';try{r.call({}, {valueOf:function(){seen+='x';return 1;}},2,3,4,5);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
   ask(kind+' '+state+' '+door+' arity first',function(){var seen='';try{r.call(q,{valueOf:function(){seen+='x';return 1;}},2,3,4);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
   ask(kind+' '+state+' '+door+' throw order',function(){var seen='',marker={};try{r.call(q,{valueOf:function(){seen+='x';return 1;}},{valueOf:function(){seen+='y';throw marker;}},{valueOf:function(){seen+='r';return 1;}},0,1);}catch(e){return seen+':'+(e===marker);}return seen+':none';});
   ask(kind+' '+state+' '+door+' symbol error realm',function(){try{r.call(q,Symbol(),2,3,4,5);}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
   ask(kind+' '+state+' '+door+' brand error realm',function(){try{r.call({});}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
   ask(kind+' '+state+' '+door+' arity error realm',function(){try{r.call(q,1,2,3,4);}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
   ask(kind+' '+state+' '+door+' negative radius',function(){try{r.call(q,8,8,-1,0,1);}catch(e){return e.name+','+e.code+','+(e instanceof D)+','+(e instanceof DOMException);}return 'none';});
   ask(kind+' '+state+' '+door+' negative radius message',function(){try{r.call(q,8,8,-1,0,1);}catch(e){return e.message;}return 'none';});
   ask(kind+' '+state+' '+door+' nan and negative radius',function(){try{r.call(q,NaN,8,-1,0,1);}catch(e){return e.name;}return 'none';});
   ask(kind+' '+state+' '+door+' tiny negative radius',function(){try{r.call(q,8,8,-1e-300,0,1);}catch(e){return e.name;}return 'none';});
   ask(kind+' '+state+' '+door+' large finite x negative radius',function(){try{r.call(q,1e40,8,-1,0,1);}catch(e){return e.name;}return 'none';});
   ask(kind+' '+state+' '+door+' infinite radius',function(){try{r.call(q,8,8,-Infinity,0,1);}catch(e){return e.name;}return 'none';});
   ask(kind+' '+state+' '+door+' nan radius',function(){try{r.call(q,8,8,NaN,0,1);}catch(e){return e.name;}return 'none';});
   ask(kind+' '+state+' '+door+' negative radius conversion order',function(){var seen='',vals=[];for(var i=0;i<5;i++)(function(n){vals.push({valueOf:function(){seen+=n;return n===2?-1:n;}});})(i);try{r.apply(q,vals);}catch(e){return seen+','+e.name;}return seen+',none';});
  });
 });
 var b=make(kind),seen='',args=[];for(var i=0;i<5;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)b.f.remove();return [8,8,6,0,Math.PI*2][n];}});})(i);b.x.arc.apply(b.x,args);
 ask(kind+' removal during conversion',function(){return seen+','+b.x.isPointInStroke(14,8);});
 ['ordinary','negative zero radius','zero radius','nonfinite','overflow','string','clockwise','anticlockwise','truthy object','symbol boolean','undefined boolean'].forEach(function(v){var a=make(kind),q=a.x,seen='',direction=v==='anticlockwise'?true:v==='truthy object'?{valueOf:function(){seen+='v';throw 1;}}:v==='symbol boolean'?Symbol():undefined,vals={ordinary:[8,8,6,0,Math.PI*2], 'negative zero radius':[8,8,-0,0,Math.PI*2], 'zero radius':[8,8,0,0,Math.PI*2],nonfinite:[NaN,8,6,0,Math.PI*2],overflow:[1e40,8,6,0,Math.PI*2],string:['8','8','6','0',String(Math.PI*2)],clockwise:[10,10,6,0,Math.PI],anticlockwise:[10,10,6,0,Math.PI], 'truthy object':[10,10,6,0,Math.PI], 'symbol boolean':[10,10,6,0,Math.PI], 'undefined boolean':[10,10,6,0,Math.PI]}[v];if(direction!==undefined||v==='undefined boolean')vals.push(direction);ask(kind+' native '+v,function(){p.arc.apply(q,vals);return q.isPointInStroke(v==='ordinary'||v==='nonfinite'||v==='overflow'||v==='string'||v==='zero radius'||v==='negative zero radius'?14:10,v==='ordinary'||v==='nonfinite'||v==='overflow'||v==='string'||v==='zero radius'||v==='negative zero radius'?8:16)+','+q.isPointInStroke(10,4)+','+seen;});});
 ask(kind+' null prototype',function(){var q=make(kind).x,r=q.arc;Object.setPrototypeOf(q,null);return r.call(q,8,8,6,0,1);});
 ask(kind+' own override delete',function(){var q=make(kind).x;q.arc=function(){return 7;};var result=q.arc();delete q.arc;return result+','+(q.arc===q.constructor.prototype.arc);});
});
['before','after'].forEach(function(when){var h=make('html'),r=h.x.arc,probe=h.x.isPointInStroke;if(when==='before')document.adoptNode(h.c);h.f.remove();if(when==='after')document.adoptNode(h.c);ask(when+' adoption',function(){r.call(h.x,8,8,6,0,Math.PI*2);return probe.call(h.x,14,8);});});
ask('adopt into disposed document',function(){var h=make('html'),c=document.createElement('canvas'),q=c.getContext('2d'),r=q.arc,probe=q.isPointInStroke;h.w.document.adoptNode(c);h.f.remove();r.call(q,8,8,6,0,Math.PI*2);return probe.call(q,14,8);});
ask('arc end',function(){return 'reached';});
