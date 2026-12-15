function OUT(s) { console.log(s); }
// Independent namespace/name neighbours of Lander's pat return.
function answer(f){try{var p=f();return p===null?'null':Object.prototype.toString.call(p);}catch(e){return e.name;}}
var namespaces=[['html','http://www.w3.org/1999/xhtml'],['svg','http://www.w3.org/2000/svg'],['math','http://www.w3.org/1998/Math/MathML'],['none',null],['other','urn:pattern-test']];
var names=['canvas','img','image','CANVAS','IMG','IMAGE'];
var repetitions=[['repeat','repeat'],['repeat-x','repeat-x'],['repeat-y','repeat-y'],['no-repeat','no-repeat'],['empty',''],['null',null],['undefined',undefined],['bad','bogus'],['symbol',Symbol('r')]];
var contexts=[['html',document.createElement('canvas').getContext('2d')],['offscreen',new OffscreenCanvas(2,2).getContext('2d')]];
contexts.forEach(function(c){namespaces.forEach(function(ns){names.forEach(function(name){
 var source=document.createElementNS(ns[1],name),key=c[0]+' '+ns[0]+' '+name;
 repetitions.forEach(function(rep){OUT(key+' '+rep[0]+' => '+answer(function(){return c[1].createPattern(source,rep[1]);}));});
 ['repeat','bogus','throw'].forEach(function(rep){var log='';var r=answer(function(){return c[1].createPattern(source,{toString:function(){log+='string';if(rep==='throw')throw new RangeError();return rep;}});});OUT(key+' coercion '+rep+' => '+r+':'+log);});
});});});
OUT('namespace the end => reached');
