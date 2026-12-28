function OUT(s) { console.log(s); }
function ask(q,f){try{OUT(q+' => '+f());}catch(e){OUT(q+' => '+e.name);}}
var c=document.createElement('canvas'),x=c.getContext('2d'),g=x.createLinearGradient(0,0,2,0);
g.addColorStop(0,'red');x.fillStyle=g;x.save();x.fillStyle='black';
Object.defineProperty(Object.getPrototypeOf(x),'fillStyle',{get:function(){return '#000000';},configurable:true});
ask('invalid receiver',function(){return x.restore.call({});});
ask('own after invalid receiver',function(){return Object.prototype.hasOwnProperty.call(x,'fillStyle');});
ask('value after invalid receiver',function(){return x.fillStyle;});
var c=document.createElement('canvas'),x=c.getContext('2d');
Object.defineProperty(Object.getPrototypeOf(x),'fillStyle',{get:function(){return '#000000';},configurable:true});
x.fillStyle='rgba(0, 0, 0, 0.5)';x.save();x.fillStyle='black';x.restore();
ask('prototype shadow alpha read',function(){return x.fillStyle;});
