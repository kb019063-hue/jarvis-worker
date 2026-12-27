function OUT(s) { console.log(s); }
function ask(q,f){try{OUT(q+' => '+String(f()));}catch(e){OUT(q+' => throws '+e.name);}}
function fresh(){var c=document.createElement('canvas');c.width=8;c.height=8;return c.getContext('2d');}
function picture(x,prop){x.clearRect(0,0,8,8);if(prop==='fillStyle')x.fillRect(0,0,8,8);else{x.lineWidth=4;x.strokeRect(2,2,4,4);}return Array.prototype.join.call(x.getImageData(2,2,1,1).data,',');}
function descriptor(x,prop){var d=Object.getOwnPropertyDescriptor(x,prop);return d?('value' in d?'value:'+typeof d.value:'get:'+typeof d.get+':set:'+typeof d.set)+':'+d.writable+':'+d.enumerable+':'+d.configurable:'none';}
var colours=['#ff0000','red','#f00','rgba(255, 0, 0, 0.5)','rgba(0, 0, 0, 0)','rgba(12, 34, 56, 0.123)','rgba(12, 34, 56, 0.333)','rgba(12, 34, 56, 0.999)','#ff000080','transparent','color(display-p3 1 0 0)','color(srgb 1 0 0)','oklch(50% 0.1 20)','not-a-colour'];
var props=['fillStyle','strokeStyle'];
for(var pi=0;pi<props.length;pi++)for(var ci=0;ci<colours.length;ci++)for(var op=0;op<3;op++)(function(prop,ci,op){
 var x=fresh(),q=prop+'/colour/'+ci+'/'+op;x[prop]=colours[ci];
 ask(q+'/before',function(){return x[prop];});
 if(op){x.save();x[prop]='#0000ff';if(op===2){x.save();x[prop]='#00ff00';x.restore();}}
 ask(q+'/restore',function(){return x.restore();});
 ask(q+'/after',function(){return x[prop];});
 ask(q+'/descriptor',function(){return descriptor(x,prop);});
 ask(q+'/picture',function(){return picture(x,prop);});
})(props[pi],ci,op);
for(var pi=0;pi<props.length;pi++)for(var kind=0;kind<4;kind++)for(var edit=0;edit<7;edit++)(function(prop,kind,edit){
 var x=fresh(),q=prop+'/paint/'+kind+'/'+edit,src=fresh();src.fillStyle='#ff0000';src.fillRect(0,0,8,8);
 var g=kind===0?x.createLinearGradient(0,0,8,0):kind===1?x.createRadialGradient(4,4,0,4,4,4):kind===2?x.createConicGradient(0,4,4):src.createPattern(src.canvas,'repeat');
 if(kind<3){g.addColorStop(0,'red');g.addColorStop(1,'red');}
 x[prop]=g;x.save();x[prop]='#000000';var calls=0;
 if(edit===1)Object.defineProperty(x,prop,{value:'author',writable:true,configurable:true,enumerable:false});
 if(edit===2)Object.defineProperty(x,prop,{get:function(){calls++;return 'author';},configurable:true});
 if(edit===3)Object.defineProperty(x,prop,{set:function(){calls++;},configurable:true});
 if(edit===4)Object.defineProperty(x,prop,{value:'author',writable:false,configurable:false});
 if(edit===5)delete x[prop];
 if(edit===6){Object.defineProperty(x,prop,{value:'author',configurable:true});delete x[prop];x[prop]='#000000';}
 ask(q+'/restore',function(){return x.restore();});
 ask(q+'/calls-before',function(){return calls;});
 ask(q+'/identity',function(){return x[prop]===g;});
 ask(q+'/value',function(){return typeof x[prop]==='string'?x[prop]:Object.prototype.toString.call(x[prop]);});
 ask(q+'/descriptor',function(){return descriptor(x,prop);});
 ask(q+'/calls-after',function(){return calls;});
 ask(q+'/picture',function(){return picture(x,prop);});
})(props[pi],kind,edit);
for(var pi=0;pi<props.length;pi++)for(var which=0;which<4;which++)(function(prop,which){
 var x=fresh(),q=prop+'/boundary/'+which,g=x.createLinearGradient(0,0,8,0);g.addColorStop(0,'red');g.addColorStop(1,'red');x[prop]=g;x.save();x[prop]='#000000';
 if(which===0)x.canvas.width=8;if(which===1)x.canvas.height=8;if(which===2)x.reset();if(which===3)x.canvas.setAttribute('width','8');
 x.restore();ask(q+'/value',function(){return x[prop];});ask(q+'/picture',function(){return picture(x,prop);});
})(props[pi],which);
// Foreign/prototype paths are compared with both main and Chromium. Phase
// 1454 repairs their receiver and live-property semantics without lowering
// either control's expectations.
for(var op=0;op<3;op++)(function(op){
 var x=fresh(),g=x.createLinearGradient(0,0,8,0);g.addColorStop(0,'red');x.fillStyle=g;x.save();x.fillStyle='black';
 var proto=Object.getPrototypeOf(x),old=Object.getOwnPropertyDescriptor(proto,'fillStyle');
 Object.defineProperty(proto,'fillStyle',{get:function(){return '#000000';},configurable:true});
 ask('prototype/'+op+'/restore',function(){return op===0?x.restore():x.restore.call(op===1?{}:new OffscreenCanvas(8,8).getContext('2d'));});
 ask('prototype/'+op+'/own',function(){return Object.prototype.hasOwnProperty.call(x,'fillStyle');});
 ask('prototype/'+op+'/value',function(){return x.fillStyle;});
 ask('prototype/'+op+'/picture',function(){return picture(x,'fillStyle');});
 if(old)Object.defineProperty(proto,'fillStyle',old);else delete proto.fillStyle;
})(op);
for(var propIndex=0;propIndex<4;propIndex++)for(var shadow=0;shadow<4;shadow++)(function(prop,shadow){
 var x=fresh(),q='four-state/'+prop+'/'+shadow,calls=0;
 x.fillStyle='rgba(255, 0, 0, 0.5)';x.strokeStyle='rgba(255, 0, 0, 0.5)';x.lineWidth=4;x.globalCompositeOperation='copy';x.save();
 x.fillStyle='#000000';x.strokeStyle='#000000';x.lineWidth=2;x.globalCompositeOperation='source-over';
 if(shadow===0)Object.defineProperty(x,prop,{value:'author',writable:true,configurable:true});
 if(shadow===1)Object.defineProperty(x,prop,{get:function(){calls++;return 'author';},configurable:true});
 if(shadow===2)Object.defineProperty(x,prop,{set:function(){calls++;},configurable:true});
 if(shadow===3)delete x[prop];
 ask(q+'/restore',function(){return x.restore();});ask(q+'/calls',function(){return calls;});
 ask(q+'/value',function(){return x[prop];});ask(q+'/descriptor',function(){return descriptor(x,prop);});
})(['fillStyle','strokeStyle','lineWidth','globalCompositeOperation'][propIndex],shadow);
OUT('the end => reached');
