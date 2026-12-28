function OUT(s) { console.log(s); }
function answer(q,f) { try { OUT(q+' => '+String(f())); } catch(e) { OUT(q+' => throws '+e.name); } }
function make() { return new OffscreenCanvas(8,8).getContext('2d'); }
function pixel(x) { x.fillRect(0,0,8,8); return Array.prototype.join.call(x.getImageData(3,3,1,1).data,','); }
var colors=['#ff0000','#00ff00','red','rgba(255, 0, 0, 0.5)','transparent','rgba(10, 20, 30, 0.123)'];
for(var s=0;s<colors.length;s++)for(var t=0;t<colors.length;t++){
 var x=make();x.fillStyle=colors[s];x.strokeStyle=colors[s];x.save();x.fillStyle=colors[t];x.strokeStyle=colors[t];x.restore();
 answer('color/'+s+'/'+t+'/fill',function(){return x.fillStyle;});
 answer('color/'+s+'/'+t+'/stroke',function(){return x.strokeStyle;});
 answer('color/'+s+'/'+t+'/pixel',function(){return pixel(x);});
}
var widths=[1,2,0.5,7];
for(var s=0;s<widths.length;s++)for(var t=0;t<widths.length;t++){
 var x=make();x.lineWidth=widths[s];x.save();x.lineWidth=widths[t];x.restore();answer('width/'+s+'/'+t,function(){return x.lineWidth;});
}
var ops=['source-over','copy','destination-over','xor','multiply'];
for(var s=0;s<ops.length;s++)for(var t=0;t<ops.length;t++){
 var x=make();x.globalCompositeOperation=ops[s];x.save();x.globalCompositeOperation=ops[t];x.restore();answer('composite/'+s+'/'+t,function(){return x.globalCompositeOperation;});
}
for(var p=0;p<4;p++){
 var prop=['fillStyle','strokeStyle','lineWidth','globalCompositeOperation'][p];
 var first=['#ff0000','#ff0000',2,'copy'][p], second=['#00ff00','#00ff00',3,'xor'][p];
 for(var mode=0;mode<5;mode++){
  var x=make();x[prop]=first;x.save();x[prop]=second;
  if(mode===0)Object.defineProperty(x,prop,{value:'author',writable:true,configurable:true});
  if(mode===1)Object.defineProperty(x,prop,{get:function(){return 'getter';},configurable:true});
  if(mode===2)Object.defineProperty(x,prop,{value:'fixed',writable:false,configurable:false});
  if(mode===3)delete x[prop];
  if(mode===4){Object.defineProperty(x,prop,{value:'author',configurable:true});delete x[prop];}
  x.restore();answer('shadow/'+p+'/'+mode,function(){return x[prop];});
 }
}
var invalid=['not-a-colour',0,'bogus'];
for(var p=0;p<3;p++){
 var prop=['fillStyle','lineWidth','globalCompositeOperation'][p], a=['#ff0000',2,'copy'][p], b=['#00ff00',3,'xor'][p];
 for(var pos=0;pos<3;pos++){
  var x=make();x[prop]=a;if(pos===0)x[prop]=invalid[p];x.save();if(pos===1)x[prop]=invalid[p];else x[prop]=b;x.restore();if(pos===2)x[prop]=invalid[p];
  answer('invalid/'+p+'/'+pos,function(){return x[prop];});
 }
}
var a=make(), b=make();a.fillStyle='#ff0000';b.fillStyle='#00ff00';a.save();b.save();a.fillStyle='#000000';b.fillStyle='#000000';a.restore.call(b);
answer('borrowed/first',function(){return a.fillStyle;});answer('borrowed/second',function(){return b.fillStyle;});
var x=make();x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.save();x.fillStyle='#0000ff';x.restore();answer('nested/inner',function(){return x.fillStyle;});x.restore();answer('nested/outer',function(){return x.fillStyle;});
OUT('end => reached');
