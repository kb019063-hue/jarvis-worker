function OUT(s) { console.log(s); }
var keys=['1','2','5','4294967294','4294967295','01','-1','label'];
var types=['missing','own-data','own-setter','inherited-data','inherited-setter','inherited-getter','inherited-readonly'];
var closures=['open','prevent','seal','freeze'];
var receivers=['self','object','closed-object','closed-array'];
function close(o,s){if(s==='prevent')Object.preventExtensions(o);if(s==='seal')Object.seal(o);if(s==='freeze')Object.freeze(o);}
function one(key,type,closed,receiver){var a=[4,,6], log=[], p=Object.create(Array.prototype),r;
 if(type==='own-data')Object.defineProperty(a,key,{value:7,writable:true,enumerable:true,configurable:true});
 if(type==='own-setter')Object.defineProperty(a,key,{set:function(v){log.push('own:'+v+':'+(this===a));},configurable:true});
 if(type==='inherited-data')Object.defineProperty(p,key,{value:7,writable:true,configurable:true});
 if(type==='inherited-readonly')Object.defineProperty(p,key,{value:7,writable:false,configurable:true});
 if(type==='inherited-setter')Object.defineProperty(p,key,{set:function(v){log.push('proto:'+v+':'+(this===a));},configurable:true});
 if(type==='inherited-getter')Object.defineProperty(p,key,{get:function(){return 7;},configurable:true});
 Object.setPrototypeOf(a,p);close(a,closed);
 if(receiver==='self')r=a;else if(receiver==='object')r={};else if(receiver==='closed-object')r=Object.preventExtensions({});else r=Object.preventExtensions([0,,2]);
 var answer='';try{answer=String(Reflect.set(a,key,9,r));}catch(e){answer=e.name;}
 var d=Object.getOwnPropertyDescriptor(a,key), rd=Object.getOwnPropertyDescriptor(r,key);
 function show(x){return x?('value' in x?'data:'+String(x.value):'accessor'):'missing';}
 return answer+';a='+show(d)+';r='+show(rd)+';len='+a.length+';log='+log.join(',');}
for(var i=0;i<keys.length;i++)for(var j=0;j<types.length;j++)for(var k=0;k<closures.length;k++)for(var z=0;z<receivers.length;z++)OUT(keys[i]+' '+types[j]+' '+closures[k]+' '+receivers[z]+' => '+one(keys[i],types[j],closures[k],receivers[z]));
