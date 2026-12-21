function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name+':'+e.message);}}
function make(kind){var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,c=kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32);return {f:f,w:w,c:c,x:c.getContext('2d')};}
function path(x,r){r.call(x,8,8,6,6,0,0,Math.PI*2);return x.isPointInStroke(14,8);}
['html','off'].forEach(function(kind){
 var h=make(kind),x=h.x,p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype,fp=h.w[kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D'].prototype,fn=x.ellipse,other=make(kind).x,d=Object.getOwnPropertyDescriptor(fp,'ellipse');
 ask(kind+' descriptor',function(){return !x.hasOwnProperty('ellipse')&&fn===fp.ellipse&&fn!==p.ellipse&&d.writable&&d.enumerable&&d.configurable&&fn.name==='ellipse'&&fn.length===7&&!fn.hasOwnProperty('prototype');});
 ask(kind+' constructor',function(){try{new fn(1,2,3,4,5,6,7);return 'none';}catch(e){return e.name;}});
 ask(kind+' receiver isolation',function(){fn.call(other,8,8,6,6,0,0,Math.PI*2);return x.isPointInStroke(14,8)+','+other.isPointInStroke(14,8);});
 ask(kind+' saved foreign op live receiver',function(){var a=make(kind),r=a.x.ellipse,q=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(32,32).getContext('2d');a.f.remove();return path(q,r);});
 ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
  var a=make(kind),q=a.x,r=door==='saved'?q.ellipse:p.ellipse,E=a.w.TypeError,D=a.w.DOMException;if(state==='removed')a.f.remove();var label=kind+' '+state+' '+door+' ';
  ask(label+'path',function(){return path(q,r);});
  ask(label+'all conversions',function(){var seen='',v=[];for(var i=0;i<7;i++)(function(n){v.push({valueOf:function(){seen+=n;return n===0?NaN:n;}});})(i);r.apply(q,v);return seen;});
  ask(label+'brand before conversion',function(){var seen='';try{r.call({}, {valueOf:function(){seen+='x';return 1;}},2,3,4,5,6,7);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
  ask(label+'arity before conversion',function(){var seen='';try{r.call(q,{valueOf:function(){seen+='x';return 1;}},2,3,4,5,6);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
  ask(label+'conversion throws',function(){var seen='',marker={};try{r.call(q,{valueOf:function(){seen+='x';return 1;}},{valueOf:function(){seen+='y';throw marker;}},3,4,5,6,7);}catch(e){return seen+':'+(e===marker);}return seen+':none';});
  ask(label+'symbol realm',function(){try{r.call(q,Symbol(),2,3,4,5,6,7);}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  ask(label+'brand realm',function(){try{r.call({});}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  ask(label+'arity realm',function(){try{r.call(q,1,2,3,4,5,6);}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  [[-1,6], [6,-1], [-1,-2],[-1e-45,6],[6,-1e-45],[-1.234567891,6],[6,-1.234567891],[-1e-300,6],[6,-1e-300],[NaN,-1],[-1,NaN],[-Infinity,6],[6,-Infinity]].forEach(function(pair){ask(label+'radii '+pair.join(','),function(){try{r.call(q,8,8,pair[0],pair[1],0,0,1);}catch(e){return e.name+','+e.code+','+(e instanceof D)+','+(e instanceof DOMException)+','+e.message;}return 'none';});});
  ask(label+'negative radius and NaN x',function(){try{r.call(q,NaN,8,-1,6,0,0,1);}catch(e){return e.name;}return 'none';});
  ask(label+'negative radius and overflow',function(){try{r.call(q,1e40,8,-1,6,0,0,1);}catch(e){return e.name;}return 'none';});
  ask(label+'negative radius conversion order',function(){var seen='',v=[];for(var i=0;i<7;i++)(function(n){v.push({valueOf:function(){seen+=n;return n===2?-1:n;}});})(i);try{r.apply(q,v);}catch(e){return seen+','+e.name;}return seen+',none';});
  ask(label+'truthy optional object',function(){var seen='',v={valueOf:function(){seen+='v';throw 1;}};r.call(q,10,10,6,6,0,0,Math.PI,v);return seen;});
 });});
 var b=make(kind),seen='',args=[];for(var i=0;i<7;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)b.f.remove();return [8,8,6,6,0,0,Math.PI*2][n];}});})(i);b.x.ellipse.apply(b.x,args);
 ask(kind+' removal during conversion',function(){return seen+','+b.x.isPointInStroke(14,8);});
 ['normal','zero-x','zero-y','string','nonfinite','overflow','clockwise','anticlockwise','truthy object','symbol boolean'].forEach(function(v){var a=make(kind),q=a.x,seen='',direction=v==='anticlockwise'?true:v==='truthy object'?{valueOf:function(){seen+='v';throw 1;}}:v==='symbol boolean'?Symbol():undefined,vals={normal:[8,8,6,6,0,0,Math.PI*2],'zero-x':[8,8,0,6,0,0,Math.PI*2],'zero-y':[8,8,6,0,0,0,Math.PI*2],string:['8','8','6','6','0','0',String(Math.PI*2)],nonfinite:[NaN,8,6,6,0,0,Math.PI*2],overflow:[1e40,8,6,6,0,0,Math.PI*2],clockwise:[10,10,6,6,0,0,Math.PI],anticlockwise:[10,10,6,6,0,0,Math.PI],'truthy object':[10,10,6,6,0,0,Math.PI],'symbol boolean':[10,10,6,6,0,0,Math.PI]}[v];if(direction!==undefined)vals.push(direction);ask(kind+' geometry '+v,function(){p.ellipse.apply(q,vals);return q.isPointInStroke(v==='normal'||v==='zero-x'||v==='zero-y'||v==='string'||v==='nonfinite'||v==='overflow'?14:10,v==='normal'||v==='zero-x'||v==='zero-y'||v==='string'||v==='nonfinite'||v==='overflow'?8:16)+','+q.isPointInStroke(10,4)+','+seen;});});
 ask(kind+' null prototype',function(){var q=make(kind).x,r=q.ellipse;Object.setPrototypeOf(q,null);return r.call(q,8,8,6,6,0,0,1);});
 ask(kind+' own override delete',function(){var q=make(kind).x;q.ellipse=function(){return 7;};var result=q.ellipse();delete q.ellipse;return result+','+(q.ellipse===q.constructor.prototype.ellipse);});
});
['before','after'].forEach(function(when){var h=make('html'),r=h.x.ellipse;if(when==='before')document.adoptNode(h.c);h.f.remove();if(when==='after')document.adoptNode(h.c);ask(when+' adoption',function(){return path(h.x,r);});});
ask('adopt into disposed document',function(){var h=make('html'),c=document.createElement('canvas'),q=c.getContext('2d'),r=q.ellipse;h.w.document.adoptNode(c);h.f.remove();return path(q,r);});
ask('end',function(){return 'reached';});
