function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name+':'+e.message);}}
function make(kind){var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,c=kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32);return {f:f,w:w,c:c,x:c.getContext('2d')};}
function path(x,r){r.call(x,2,2,12,12,2);return x.isPointInStroke(8,2);}
['html','off'].forEach(function(kind){
 var h=make(kind),x=h.x,p=(kind==='html'?CanvasRenderingContext2D:OffscreenCanvasRenderingContext2D).prototype,fp=h.w[kind==='html'?'CanvasRenderingContext2D':'OffscreenCanvasRenderingContext2D'].prototype,fn=x.roundRect,other=make(kind).x,d=Object.getOwnPropertyDescriptor(fp,'roundRect');
 ask(kind+' descriptor',function(){return !x.hasOwnProperty('roundRect')&&fn===fp.roundRect&&fn!==p.roundRect&&d.writable&&d.enumerable&&d.configurable&&fn.name==='roundRect'&&fn.length===4&&!fn.hasOwnProperty('prototype');});
 ask(kind+' constructor',function(){try{new fn(1,2,3,4);return 'none';}catch(e){return e.name;}});
 ask(kind+' receiver isolation',function(){fn.call(other,2,2,12,12,2);return x.isPointInStroke(8,2)+','+other.isPointInStroke(8,2);});
 ask(kind+' saved foreign op live receiver',function(){var a=make(kind),r=a.x.roundRect,q=kind==='html'?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(32,32).getContext('2d');a.f.remove();return path(q,r);});
 ['kept','removed'].forEach(function(state){['saved','local'].forEach(function(door){
  var a=make(kind),q=a.x,r=door==='saved'?q.roundRect:p.roundRect,E=a.w.TypeError,R=a.w.RangeError;if(state==='removed')a.f.remove();var label=kind+' '+state+' '+door+' ';
  ask(label+'path',function(){return path(q,r);});
  ask(label+'all numeric conversions',function(){var seen='',v=[];for(var i=0;i<4;i++)(function(n){v.push({valueOf:function(){seen+=n;return n===0?NaN:n;}});})(i);v.push({get x(){seen+='x';return 2;},get y(){seen+='y';return 2;}});r.apply(q,v);return seen;});
  ask(label+'brand before conversion',function(){var seen='';try{r.call({}, {valueOf:function(){seen+='x';return 1;}},2,3,4,5);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
  ask(label+'arity before conversion',function(){var seen='';try{r.call(q,{valueOf:function(){seen+='x';return 1;}},2,3);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
  ask(label+'conversion throws',function(){var seen='',marker={};try{r.call(q,{valueOf:function(){seen+='x';return 1;}},{valueOf:function(){seen+='y';throw marker;}},3,4,5);}catch(e){return seen+':'+(e===marker);}return seen+':none';});
  ask(label+'symbol realm',function(){try{r.call(q,Symbol(),2,3,4,5);}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  ask(label+'brand realm',function(){try{r.call({});}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  ask(label+'arity realm',function(){try{r.call(q,1,2,3);}catch(e){return (e instanceof E)+','+(e instanceof TypeError);}return 'none';});
  var cases=[['negative',-1],['tiny',-1e-45],['underflow',-1e-300],['negative array',[1,-1,3]],['empty',[]],['five',[1,2,3,4,5]],['point x',{x:-1,y:2}],['point y',{x:1,y:-2}],['point both',{x:-1,y:-2}],['null',null],['undefined',undefined],['nan',NaN],['inf',Infinity],['negative infinity',-Infinity],['point nan',{x:NaN,y:1}],['point infinity',{x:Infinity,y:1}],['nested array',[[2,3]]],['boolean',true],['string','2'],['symbol',Symbol()]];
  cases.forEach(function(entry){ask(label+'radius '+entry[0],function(){try{r.call(q,2,2,12,12,entry[1]);}catch(e){return e.name+','+(e instanceof R)+','+(e instanceof RangeError)+','+(e instanceof E)+','+(e instanceof TypeError)+','+e.message;}return 'none';});});
  ask(label+'nonfinite coordinate negative',function(){try{r.call(q,NaN,2,12,12,-1);}catch(e){return e.name+','+e.message;}return 'none';});
  ask(label+'nonfinite coordinate empty',function(){try{r.call(q,NaN,2,12,12,[]);}catch(e){return e.name+','+e.message;}return 'none';});
  ask(label+'range conversion order',function(){var seen='',v=[];for(var i=0;i<4;i++)(function(n){v.push({valueOf:function(){seen+=n;return n;}});})(i);v.push([{get x(){seen+='x';return -1;},get y(){seen+='y';return 2;}},{get x(){seen+='X';return 1;},get y(){seen+='Y';return 2;}}]);try{r.apply(q,v);}catch(e){return seen+','+e.name;}return seen+',none';});
 });});
 var b=make(kind),seen='',args=[];for(var i=0;i<4;i++)(function(n){args.push({valueOf:function(){seen+=n;if(n===1)b.f.remove();return [2,2,12,12][n];}});})(i);args.push(2);b.x.roundRect.apply(b.x,args);ask(kind+' removal during coordinates',function(){return seen+','+b.x.isPointInStroke(8,2);});
 var c=make(kind),r=c.x.roundRect,seen2='',rad={get x(){seen2+='x';c.f.remove();return 2;},get y(){seen2+='y';return 2;}};r.call(c.x,2,2,12,12,rad);ask(kind+' removal during radius',function(){return seen2+','+c.x.isPointInStroke(8,2);});
 ['omitted','undefined','number','one','two','three','four','point','nested array','negative width','negative height'].forEach(function(v){var a=make(kind),q=a.x,vals={omitted:[2,2,12,12],undefined:[2,2,12,12,undefined],number:[2,2,12,12,2],one:[2,2,12,12,[2]],two:[2,2,12,12,[2,4]],three:[2,2,12,12,[2,4,1]],four:[2,2,12,12,[2,4,1,3]],point:[2,2,12,12,{x:2,y:4}],'nested array':[2,2,12,12,[[2,3]]],'negative width':[14,2,-12,12,[2,4]],'negative height':[2,14,12,-12,[2,4]]}[v];ask(kind+' geometry '+v,function(){p.roundRect.apply(q,vals);return q.isPointInStroke(8,2)+','+q.isPointInStroke(2,8)+','+q.isPointInStroke(3,3);});});
 ask(kind+' null prototype',function(){var q=make(kind).x,r=q.roundRect;Object.setPrototypeOf(q,null);return r.call(q,2,2,12,12,2);});
 ask(kind+' own override delete',function(){var q=make(kind).x;q.roundRect=function(){return 7;};var result=q.roundRect();delete q.roundRect;return result+','+(q.roundRect===q.constructor.prototype.roundRect);});
});
['before','after'].forEach(function(when){var h=make('html'),r=h.x.roundRect;if(when==='before')document.adoptNode(h.c);h.f.remove();if(when==='after')document.adoptNode(h.c);ask(when+' adoption',function(){return path(h.x,r);});});
ask('adopt into disposed document',function(){var h=make('html'),c=document.createElement('canvas'),q=c.getContext('2d'),r=q.roundRect;h.w.document.adoptNode(c);h.f.remove();return path(q,r);});
ask('end',function(){return 'reached';});
function RR(r){var x=document.createElement('canvas').getContext('2d');return x.roundRect(2,2,12,12,r);}
ask('dictionary order',function(){var seen='',p={};['x','y','z','w'].forEach(function(k){Object.defineProperty(p,k,{get:function(){seen+=k;return {valueOf:function(){seen+=k.toUpperCase();return 1;}};}});});RR(p);return seen;});
ask('dictionary iterable lookup order',function(){var seen='',p={};Object.defineProperty(p,Symbol.iterator,{get:function(){seen+='i';return undefined;}});['x','y','z','w'].forEach(function(k){Object.defineProperty(p,k,{get:function(){seen+=k;return 1;}});});RR(p);return seen;});
ask('custom iterable conversion order',function(){var seen='',p={};p[Symbol.iterator]=function(){seen+='i';var n=0;return {next:function(){seen+='n';return n++<2?{value:{get x(){seen+='x';return 2;},get y(){seen+='y';return 3;}}}:{done:true};},return:function(){seen+='r';return {};}};};RR(p);return seen;});
ask('too many iterator conversion order',function(){var seen='',p={};p[Symbol.iterator]=function(){seen+='i';var n=0;return {next:function(){seen+='n';return n++<5?{value:{get x(){seen+='x';return 2;},get y(){seen+='y';return 3;}}}:{done:true};},return:function(){seen+='r';return {};}};};try{RR(p);}catch(e){return seen+','+e.name;}return seen+',none';});
ask('radius conversion throw closes iterator',function(){var seen='',p={};p[Symbol.iterator]=function(){return {next:function(){seen+='n';return {value:Symbol()};},return:function(){seen+='r';return {};}};};try{RR(p);}catch(e){return seen+','+e.name;}return seen+',none';});
ask('point getters conversion order',function(){var seen='',p={get x(){seen+='x';return {valueOf:function(){seen+='X';return 1;}};},get y(){seen+='y';return {valueOf:function(){seen+='Y';return 1;}};}};RR(p);return seen;});
ask('negative then nan',function(){try{RR([-1,NaN]);}catch(e){return e.name;}return 'none';});
ask('nan then negative',function(){try{RR([NaN,-1]);}catch(e){return e.name;}return 'none';});
ask('radius overflow negative',function(){try{RR([1e40,-1]);}catch(e){return e.name;}return 'none';});
ask('radius string object',function(){var p={valueOf:function(){throw 'v';}};try{RR(p);return 'ok';}catch(e){return String(e);}});
ask('radius nested array dictionary',function(){var x=document.createElement('canvas').getContext('2d');x.roundRect(2,2,12,12,[[2,3]]);return x.isPointInStroke(2,2);});
ask('dictionary z and w nonfinite',function(){var x=document.createElement('canvas').getContext('2d');x.roundRect(2,2,12,12,{x:2,y:2,z:NaN,w:Infinity});return x.isPointInStroke(8,2);});
ask('nonfinite x negative y',function(){try{RR({x:NaN,y:-1});}catch(e){return e.name;}return 'none';});
ask('negative x nonfinite y',function(){try{RR({x:-1,y:NaN});}catch(e){return e.name;}return 'none';});
ask('nonfinite coord conversion throws',function(){try{RR({get x(){throw 'marker';}});}catch(e){return e;}return 'none';});
ask('bad iterator property',function(){var p={};p[Symbol.iterator]=3;try{RR(p);}catch(e){return e.name+','+e.message;}return 'none';});
ask('false iterator property',function(){var p={};p[Symbol.iterator]=null;try{RR(p);}catch(e){return e.name;}return 'none';});
ask('radius omitted and undefined',function(){var x=document.createElement('canvas').getContext('2d');x.roundRect(2,2,12,12,undefined);return x.isPointInStroke(2,2);});
