function OUT(s) { console.log(s); }
function ask(k,f){try{OUT(k+' => '+String(f()));}catch(e){OUT(k+' => throw '+e.name);}}
function make(kind){var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;var c=kind==='html'?w.document.createElement('canvas'):new w.OffscreenCanvas(32,32);return {f:f,w:w,c:c,x:c.getContext('2d')};}
function path(){var p=new Path2D();p.rect(2,2,12,12);p.rect(5,5,3,3);return p;}
['html','off'].forEach(function(kind){['kept','removed','adopt-before','adopt-after'].forEach(function(state){['direct','saved'].forEach(function(door){
 var h=make(kind),x=h.x,p=path(),fn=x.isPointInPath;
 if(state==='adopt-before'&&kind==='html')document.adoptNode(h.c);
 if(state!=='kept')h.f.remove();
 if(state==='adopt-after'&&kind==='html')document.adoptNode(h.c);
 function hit(){return door==='saved'?fn.apply(x,arguments):x.isPointInPath.apply(x,arguments);}
 var label=kind+' '+state+' '+door+' ';
 ask(label+'nonzero inside',function(){return hit(p,6,6,'nonzero');});
 ask(label+'evenodd hole',function(){return hit(p,6,6,'evenodd');});
 ask(label+'evenodd inside',function(){return hit(p,3,3,'evenodd');});
 ask(label+'outside',function(){return hit(p,20,20);});
 ask(label+'nonfinite',function(){return hit(p,NaN,3);});
 ask(label+'transform',function(){x.translate(5,0);var v=hit(p,8,3);x.resetTransform();return v;});
 ask(label+'number conversion order',function(){var seen='';var a={valueOf:function(){seen+='x';return 3;}},b={valueOf:function(){seen+='y';return 3;}};var value=hit(p,a,b);return seen+','+value;});
 ask(label+'conversion throws',function(){var seen='',marker={};try{hit(p,{valueOf:function(){seen+='x';throw marker;}},{valueOf:function(){seen+='y';return 3;}});}catch(e){return seen+','+(e===marker);}return seen+',none';});
 ask(label+'symbol',function(){try{hit(p,Symbol(),3);}catch(e){return e.name;}return 'none';});
 ask(label+'symbol realm',function(){try{hit(p,Symbol(),3);}catch(e){return (e instanceof h.w.TypeError)+','+(e instanceof TypeError);}return 'none';});
 ask(label+'bad rule',function(){try{return hit(p,3,3,'invalid');}catch(e){return e.name;}});
 ask(label+'y conversion throws',function(){var seen='',marker={};try{hit(p,{valueOf:function(){seen+='x';return 3;}},{valueOf:function(){seen+='y';throw marker;}});}catch(e){return seen+','+(e===marker);}return seen+',none';});
 ask(label+'infinity',function(){return hit(p,Infinity,3);});
 ask(label+'missing coordinate',function(){try{return hit(p,3);}catch(e){return e.name;}});
 });});
 ['x','y'].forEach(function(which){var h=make(kind),x=h.x,p=path(),seen='';var a={valueOf:function(){seen+='x';if(which==='x')h.f.remove();return 3;}},b={valueOf:function(){seen+='y';if(which==='y')h.f.remove();return 3;}};ask(kind+' removal during '+which,function(){var value=x.isPointInPath(p,a,b);return seen+','+value;});});
 var h=make(kind),x=h.x,p=path();h.f.remove();h.c.width=40;ask(kind+' resize after removal',function(){return x.isPointInPath(p,3,3);});
});
ask('end',function(){return 'reached';});
