function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name);}}
function trial(label,make,dispose){
 var holder=make(),x=holder.x,move=x.moveTo,line=x.lineTo,rect=x.rect,probe=x.isPointInStroke;
 var P=holder.off?OffscreenCanvasRenderingContext2D.prototype:CanvasRenderingContext2D.prototype;
 dispose(holder);
 ['saved','local'].forEach(function(door){
  var m=door==='saved'?move:P.moveTo,l=door==='saved'?line:P.lineTo;
  ask(label+' '+door+' ordered',function(){var seen='';m.call(x,{valueOf:function(){seen+='x';return 2;}},{valueOf:function(){seen+='y';return 2;}});return seen;});
  ask(label+' '+door+' line path',function(){m.call(x,2,2);l.call(x,14,14);return probe.call(x,8,8);});
  ask(label+' '+door+' receiver first',function(){var seen='';try{m.call({}, {valueOf:function(){seen+='x';return 2;}},2);}catch(e){return e.name+':'+seen;}return 'none:'+seen;});
  ask(label+' '+door+' arity',function(){try{l.call(x,1);return 'none';}catch(e){return e.name;}});
  ask(label+' '+door+' throw identity',function(){var marker={};try{m.call(x,{valueOf:function(){throw marker;}},2);}catch(e){return e===marker;}return false;});
 });
}
trial('attached html',function(){return {x:document.createElement('canvas').getContext('2d')};},function(){});
trial('windowless html',function(){return {x:document.implementation.createHTMLDocument('').createElement('canvas').getContext('2d')};},function(){});
['html','off'].forEach(function(kind){
 ['kept','removed','conversion removed'].forEach(function(action){
  trial(kind+' '+action,function(){var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;return {f:f,off:kind==='off',x:kind==='off'?new w.OffscreenCanvas(32,32).getContext('2d'):w.document.createElement('canvas').getContext('2d')};},function(h){
   if(action==='removed')h.f.remove();
   if(action==='conversion removed'){
    ask(kind+' conversion removal',function(){var seen='';h.x.moveTo({valueOf:function(){seen+='x';h.f.remove();return 2;}},{valueOf:function(){seen+='y';return 2;}});return seen;});
   }
  });
 });
});
['before','after'].forEach(function(when){
 var f=document.createElement('iframe');document.body.appendChild(f);var c=f.contentDocument.createElement('canvas'),x=c.getContext('2d'),m=x.moveTo,l=x.lineTo,probe=x.isPointInStroke;
 if(when==='before')document.adoptNode(c);f.remove();if(when==='after')document.adoptNode(c);
 ask(when+' adoption path',function(){m.call(x,2,2);l.call(x,14,14);return probe.call(x,8,8);});
});
['html','off'].forEach(function(kind){
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,E=w.TypeError,x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d'),m=x.moveTo;
 ['live','removed'].forEach(function(phase){
  if(phase==='removed')f.remove();
  ['brand','arity','symbol','object','hook callable','hook result'].forEach(function(test){
   ask(kind+' '+phase+' '+test+' error realm',function(){
    try{
     if(test==='brand')m.call({});
     if(test==='arity')m.call(x);
     if(test==='symbol')m.call(x,Symbol(),1);
     if(test==='object')m.call(x,{valueOf:function(){return {};},toString:function(){return {};}},1);
     if(test==='hook callable'){var a={};a[Symbol.toPrimitive]=1;m.call(x,a,1);}
     if(test==='hook result'){var a={};a[Symbol.toPrimitive]=function(){return {};};m.call(x,a,1);}
    }catch(e){return (e instanceof E)+':'+(e instanceof TypeError);}
    return 'none';
   });
  });
  ask(kind+' '+phase+' authored error identity',function(){var marker=new TypeError('marker');try{m.call(x,{valueOf:function(){throw marker;}},1);}catch(e){return e===marker&&e instanceof TypeError&&!(e instanceof E);}return false;});
 });
});
ask('coordinate lifetime end',function(){return 'reached';});
