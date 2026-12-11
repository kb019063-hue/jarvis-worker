function OUT(s) { console.log(s); }
function ask(q,f){try{OUT(q+' => '+String(f()));}catch(e){OUT(q+' => throws '+e.name);}}
function C(){var c=document.createElement('canvas');c.width=8;c.height=8;return c.getContext('2d');}
function tile(){var s=document.createElement('canvas');s.width=2;s.height=2;var x=s.getContext('2d');x.fillStyle='#ff0000';x.fillRect(0,0,1,2);x.fillStyle='#0000ff';x.fillRect(1,0,1,2);return s;}
function P(){return C().createPattern(tile(),'repeat');}
function desc(d){return d?('value' in d?'value:'+typeof d.value+':'+d.writable:'get:'+typeof d.get+':set:'+typeof d.set)+':'+d.enumerable+':'+d.configurable:'none';}
function pixels(p){var x=C();x.imageSmoothingEnabled=false;x.fillStyle=p;x.fillRect(0,0,8,8);return Array.prototype.join.call(x.getImageData(0,0,8,1).data,',');}
ask('interface typeof',function(){return typeof CanvasPattern;});
ask('interface name/length',function(){return CanvasPattern.name+'/'+CanvasPattern.length;});
ask('interface global descriptor',function(){return desc(Object.getOwnPropertyDescriptor(window,'CanvasPattern'));});
ask('interface prototype descriptor',function(){return desc(Object.getOwnPropertyDescriptor(CanvasPattern,'prototype'));});
ask('interface call',function(){return CanvasPattern();});ask('interface construct',function(){return new CanvasPattern();});
ask('prototype parent',function(){return Object.getPrototypeOf(CanvasPattern.prototype)===Object.prototype;});
ask('prototype names',function(){return Object.getOwnPropertyNames(CanvasPattern.prototype).sort().join(',');});
ask('prototype tag',function(){return Object.prototype.toString.call(CanvasPattern.prototype);});
ask('prototype tag descriptor',function(){return desc(Object.getOwnPropertyDescriptor(CanvasPattern.prototype,Symbol.toStringTag));});
ask('prototype method descriptor',function(){return desc(Object.getOwnPropertyDescriptor(CanvasPattern.prototype,'setTransform'));});
ask('prototype constructor descriptor',function(){return desc(Object.getOwnPropertyDescriptor(CanvasPattern.prototype,'constructor'));});
var repetitions=['repeat','repeat-x','repeat-y','no-repeat'];
for(var ri=0;ri<repetitions.length;ri++)(function(rep){
 var p=C().createPattern(tile(),rep),q='instance/'+rep;
 ask(q+'/tag',function(){return Object.prototype.toString.call(p);});ask(q+'/brand',function(){return p instanceof CanvasPattern;});
 ask(q+'/prototype',function(){return Object.getPrototypeOf(p)===CanvasPattern.prototype;});ask(q+'/constructor',function(){return p.constructor===CanvasPattern;});
 ask(q+'/keys',function(){return Object.keys(p).join(',');});ask(q+'/names',function(){return Object.getOwnPropertyNames(p).join(',');});
 ask(q+'/json',function(){return JSON.stringify(p);});ask(q+'/shared',function(){return p.setTransform===P().setTransform;});
 ask(q+'/method name-length',function(){return p.setTransform.name+'/'+p.setTransform.length;});
 ask(q+'/pixels',function(){return pixels(p);});
 ask(q+'/clone',function(){return structuredClone(p);});ask(q+'/nested clone',function(){return structuredClone({nested:[p]});});
})(repetitions[ri]);
var inits=[undefined,null,{}, {a:2,d:2}, {m11:2,m22:2}, {e:1}, {m41:1}, {a:0,d:0}, {a:-1,e:2}, {b:1}, {c:1}, {f:1}, {a:2,m11:2}, {a:1,m11:2}, {e:1,m41:2}, {a:NaN}, {a:NaN,m11:NaN}, {a:Infinity}, {a:-Infinity}, {a:'2',d:'2'}, {a:null}, {a:undefined,m11:2}, {is2D:false,m33:2}, [], [1,0,0,1,2,3], function(){}, 2,'2',true,Symbol()];
for(var ii=0;ii<inits.length;ii++)(function(i){
 var p=P(),q='matrix/'+i;p.setTransform({e:1});
 ask(q+'/call',function(){return p.setTransform(inits[i]);});ask(q+'/pixels',function(){return pixels(p);});
})(ii);
ask('matrix/no-argument',function(){var p=P();p.setTransform({e:1});p.setTransform();return pixels(p);});
ask('matrix/extra arguments',function(){var p=P();p.setTransform({e:1},Symbol());return pixels(p);});
ask('matrix/six numeric arguments',function(){return P().setTransform(1,0,0,1,1,0);});
var members=['a','b','c','d','e','f','m11','m12','m21','m22','m41','m42'];
for(var fail=-1;fail<members.length;fail++)(function(fail){
 ask('conversion/order/'+fail,function(){var log='',o={};members.forEach(function(n,i){Object.defineProperty(o,n,{get:function(){log+=n+' ';if(i===fail)throw new RangeError();return {valueOf:function(){log+='number ';return n==='a'||n==='d'||n==='m11'||n==='m22'?1:0;}};}});});try{P().setTransform(o);}catch(e){log+=e.name;}return log;});
})(fail);
for(var mi=0;mi<members.length;mi++)(function(member){
 ask('conversion/symbol/'+member,function(){var p=P(),o={};o[member]=Symbol();return p.setTransform(o);});
 ask('conversion/nonfinite/'+member,function(){var p=P(),o={};p.setTransform({e:1});o[member]=Infinity;p.setTransform(o);return pixels(p);});
})(members[mi]);
var receivers=[null,undefined,{},12,'x',C(),new OffscreenCanvas(2,2).getContext('2d')];
for(var rr=0;rr<receivers.length;rr++)(function(i){
 ask('receiver/'+i,function(){var p=P();return p.setTransform.call(receivers[i],{get a(){throw new RangeError();}});});
})(rr);
ask('receiver/prototype',function(){return P().setTransform.call(CanvasPattern.prototype);});
ask('receiver/inherited',function(){var p=P();return p.setTransform.call(Object.create(p));});
ask('receiver/borrowed',function(){var p=P(),q=P();p.setTransform.call(q,{e:1});return pixels(p)+'|'+pixels(q);});
ask('receiver/prototype removed',function(){var p=P(),f=p.setTransform;Object.setPrototypeOf(p,null);f.call(p,{e:1});return pixels(p);});
ask('receiver/own shadow',function(){var p=P();p.setTransform='author';CanvasPattern.prototype.setTransform.call(p,{e:1});return p.setTransform+'|'+pixels(p);});
var edits=['none','delete','prototype-null','getter','freeze','seal'];
for(var ee=0;ee<edits.length;ee++)(function(edit){
 var p=P(),hits=0;if(edit==='delete')delete p.setTransform;if(edit==='prototype-null')Object.setPrototypeOf(p,null);
 if(edit==='getter')Object.defineProperty(p,'probe',{enumerable:true,get:function(){hits++;throw new RangeError();}});
 if(edit==='freeze')Object.freeze(p);if(edit==='seal')Object.seal(p);
 ask('clone/'+edit,function(){return structuredClone(p);});ask('clone/'+edit+'/getter hits',function(){return hits;});
})(edits[ee]);
ask('clone/ordinary child',function(){return Object.keys(structuredClone(Object.create(P()))).join(',');});
ask('saved paint identity',function(){var x=C(),p=P();x.fillStyle=p;x.strokeStyle=p;x.save();x.fillStyle='#000000';x.strokeStyle='#000000';x.restore();return x.fillStyle===p&&x.strokeStyle===p;});
ask('offscreen saved paint',function(){var x=new OffscreenCanvas(8,8).getContext('2d'),p=P();x.fillStyle=p;x.save();x.fillStyle='#000000';x.restore();return x.fillStyle===p;});
OUT('the end => reached');
