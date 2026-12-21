function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name+':'+e.message);}}
function make(kind){var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,c=kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32);return {f:f,w:w,c:c,x:c.getContext('2d')};}
function begin(q){q.moveTo(2,2);}
function path(q,r){begin(q);r.call(q,16,2,16,16,5);return q.isPointInStroke(8,2);}
['html','off'].forEach(function(kind){
 var h=make(kind),x=h.x,p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype,fp=h.w[kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D'].prototype,fn=x.arcTo,other=make(kind).x,d=Object.getOwnPropertyDescriptor(fp,'arcTo');
 ask(kind+' descriptor',function(){return !x.hasOwnProperty('arcTo')&&fn===fp.arcTo&&fn!==p.arcTo&&d.writable&&d.enumerable&&d.configurable&&fn.name==='arcTo'&&fn.length===5&&!fn.hasOwnProperty('prototype');});
 ask(kind+' constructor',function(){try{new fn(1,2,3,4,5);return 'none';}catch(e){return e.name;}});
 ask(kind+' receiver isolation',function(){begin(other);fn.call(other,16,2,16,16,5);return x.isPointInStroke(8,2)+','+other.isPointInStroke(8,2);});
 ask(kind+' saved foreign op live receiver',function(){var a=make(kind),r=a.x.arcTo,q=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(32,32).getContext('2d');a.f.remove();return path(q,r);});
 ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
  var a=make(kind),q=a.x,r=door==='saved'?q.arcTo:p.arcTo,E=a.w.TypeError,D=a.w.DOMException;if(state==='removed')a.f.remove();
  var label=kind+' '+state+' '+door+' ';
  ask(label+'path',function(){return path(q,r);});
  ask(label+'all conversions',function(){var seen='',v=[];for(var i=0;i<5;i++)(function(n){v.push({valueOf:function(){seen+=n;return n===0?NaN:n;}});})(i);r.apply(q,v);return seen;});
  ask(label+'brand before conversion',function(){var seen='';try{r.call({}, {valueOf:function(){seen+='x';return 1;}},2,3,4,5);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
  ask(label+'arity before conversion',function(){var seen='';try{r.call(q,{valueOf:function(){seen+='x';return 1;}},2,3,4);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
  ask(label+'conversion throws',function(){var seen='',marker={};try{r.call(q,{valueOf:function(){seen+='x';return 1;}},{valueOf:function(){seen+='y';throw marker;}},3,4,5);}catch(e){return seen+':'+(e===marker);}return seen+':none';});
  ask(label+'symbol realm',function(){try{r.call(q,Symbol(),2,3,4,5);}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  ask(label+'brand realm',function(){try{r.call({});}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  ask(label+'arity realm',function(){try{r.call(q,1,2,3,4);}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  ask(label+'negative radius',function(){try{r.call(q,16,2,16,16,-1);}catch(e){return e.name+','+e.code+','+(e instanceof D)+','+(e instanceof DOMException)+','+e.message;}return 'none';});
  ask(label+'negative radius and NaN',function(){try{r.call(q,NaN,2,16,16,-1);}catch(e){return e.name;}return 'none';});
  ask(label+'negative radius and overflow',function(){try{r.call(q,1e40,2,16,16,-1);}catch(e){return e.name;}return 'none';});
  ask(label+'underflow radius',function(){try{r.call(q,16,2,16,16,-1e-300);}catch(e){return e.name;}return 'none';});
  ask(label+'negative tiny radius',function(){try{r.call(q,16,2,16,16,-1e-45);}catch(e){return e.name+','+e.message;}return 'none';});
  ask(label+'fractional negative radius',function(){try{r.call(q,16,2,16,16,-1.234567891);}catch(e){return e.name+','+e.message;}return 'none';});
  ask(label+'infinite radius',function(){try{r.call(q,16,2,16,16,-Infinity);}catch(e){return e.name;}return 'none';});
  ask(label+'radius conversion order',function(){var seen='',v=[];for(var i=0;i<5;i++)(function(n){v.push({valueOf:function(){seen+=n;return n===4?-1:n;}});})(i);try{r.apply(q,v);}catch(e){return seen+','+e.name;}return seen+',none';});
 });});
 var b=make(kind),seen='',args=[];begin(b.x);for(var i=0;i<5;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)b.f.remove();return [16,2,16,16,5][n];}});})(i);b.x.arcTo.apply(b.x,args);
 ask(kind+' removal during conversion',function(){return seen+','+b.x.isPointInStroke(8,2);});
 ['zero','normal','nonfinite','negative zero','strings','no current point','collinear'].forEach(function(v){var a=make(kind),q=a.x,r=p.arcTo,vals={zero:[16,2,16,16,0],normal:[16,2,16,16,5],nonfinite:[NaN,2,16,16,5],'negative zero':[16,2,16,16,-0],strings:['16','2','16','16','5'],'no current point':[16,2,16,16,5],collinear:[16,2,30,2,5]}[v];if(v!=='no current point')begin(q);ask(kind+' geometry '+v,function(){r.apply(q,vals);return q.isPointInStroke(8,2)+','+q.isPointInStroke(16,8);});});
 ask(kind+' null prototype',function(){var q=make(kind).x,r=q.arcTo;Object.setPrototypeOf(q,null);return r.call(q,16,2,16,16,5);});
 ask(kind+' own override delete',function(){var q=make(kind).x;q.arcTo=function(){return 7;};var result=q.arcTo();delete q.arcTo;return result+','+(q.arcTo===q.constructor.prototype.arcTo);});
});
['before','after'].forEach(function(when){var h=make('html'),r=h.x.arcTo;begin(h.x);if(when==='before')document.adoptNode(h.c);h.f.remove();if(when==='after')document.adoptNode(h.c);ask(when+' adoption',function(){r.call(h.x,16,2,16,16,5);return h.x.isPointInStroke(8,2);});});
ask('adopt into disposed document',function(){var h=make('html'),c=document.createElement('canvas'),q=c.getContext('2d'),r=q.arcTo;begin(q);h.w.document.adoptNode(c);h.f.remove();r.call(q,16,2,16,16,5);return q.isPointInStroke(8,2);});
ask('end',function(){return 'reached';});
