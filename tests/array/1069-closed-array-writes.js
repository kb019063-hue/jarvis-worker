function OUT(s) { console.log(s); }
var closers=['none','prevent','seal','freeze'];
var shapes=['literal-hole','deleted-hole','dense-undefined','past-end','sparse-map','own-data','own-setter','proto-setter','proto-getter','proto-readonly','proto-writable'];
var operations=['sloppy','strict','reflect','fill','sort','reverse','copyWithin','splice'];
function own(a,k){return Object.prototype.hasOwnProperty.call(a,k);}
function make(shape){
 var a=[5,,3], log=[], p;
 if(shape==='deleted-hole'){a=[5,6,3];delete a[1];}
 if(shape==='dense-undefined')a=[5,undefined,3];
 if(shape==='sparse-map'){a[60000]=7;}
 if(shape==='own-data')Object.defineProperty(a,'1',{value:8,writable:true,configurable:true,enumerable:true});
 if(shape==='own-setter')Object.defineProperty(a,'1',{set:function(v){log.push('own:'+v+':'+(this===a));},get:function(){return 9;},configurable:true,enumerable:true});
 if(shape.indexOf('proto-')===0){p=Object.create(Array.prototype);if(shape==='proto-setter')Object.defineProperty(p,'1',{set:function(v){log.push('proto:'+v+':'+(this===a));},configurable:true});if(shape==='proto-getter')Object.defineProperty(p,'1',{get:function(){return 17;},configurable:true});if(shape==='proto-readonly')Object.defineProperty(p,'1',{value:18,writable:false,configurable:true});if(shape==='proto-writable')Object.defineProperty(p,'1',{value:19,writable:true,configurable:true});Object.setPrototypeOf(a,p);}
 return {a:a, log:log};
}
function summary(a,log){var s='len:'+a.length;for(var i=0;i<4;i++){var d=Object.getOwnPropertyDescriptor(a,String(i));s+='|'+i+':'+(d?(('value' in d)?String(d.value):'accessor'):'hole');}return s+'|far:'+own(a,'60000')+'|log:'+log.join(',');}
function run(shape,closed,op){
 var o=make(shape), a=o.a, index=shape==='past-end'?5:shape==='sparse-map'?60000:1, answer='ok';
 if(closed==='prevent')Object.preventExtensions(a);if(closed==='seal')Object.seal(a);if(closed==='freeze')Object.freeze(a);
 try{if(op==='sloppy')a[index]=11;else if(op==='strict')(function(){'use strict';a[index]=11;})();else if(op==='reflect')answer=String(Reflect.set(a,String(index),11));else if(op==='fill')a.fill(11,1,2);else if(op==='sort'){if(shape==='sparse-map')return 'skip';a.sort();}else if(op==='reverse'){if(shape==='sparse-map')return 'skip';a.reverse();}else if(op==='copyWithin')a.copyWithin(1,0,1);else if(op==='splice'){if(shape==='sparse-map')return 'skip';a.splice(1,1,11);}}catch(e){answer=e.name;}
 return answer+'|'+summary(a,o.log);
}
for(var i=0;i<shapes.length;i++)for(var j=0;j<closers.length;j++)for(var k=0;k<operations.length;k++){OUT(shapes[i]+' '+closers[j]+' '+operations[k]+' => '+run(shapes[i],closers[j],operations[k]));}
