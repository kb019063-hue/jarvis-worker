function OUT(s) { console.log(s); }
function answer(q, f) { try { OUT(q+' => '+String(f())); } catch(e) { OUT(q+' => throws '+e.name); } }
function make(off) {var c=off?new OffscreenCanvas(8,8):document.createElement('canvas');c.width=8;c.height=8;return c.getContext('2d');}
var source=make(false);source.fillStyle='#ff0000';source.fillRect(0,0,8,8);
for(var off=0;off<2;off++) {
 var tag=off?'offscreen':'html';
 for(var kind=0;kind<4;kind++) {
  var x=make(off), g=kind===0?x.createLinearGradient(0,0,8,0):kind===1?x.createRadialGradient(4,4,0,4,4,4):kind===2?x.createConicGradient(0,4,4):source.createPattern(source.canvas,'repeat');
  if(kind<3){g.addColorStop(0,'red');g.addColorStop(1,'red');}
  for(var style=0;style<2;style++) {
   var prop=style?'strokeStyle':'fillStyle';
   x[prop]=g;x.save();x[prop]='#00ff00';x.restore();
   answer(tag+'/'+kind+'/'+prop+'/identity',function(){return x[prop]===g;});
   x.clearRect(0,0,8,8);if(style){x.lineWidth=4;x.strokeRect(2,2,4,4);}else{x.fillRect(0,0,8,8);}
   answer(tag+'/'+kind+'/'+prop+'/pixel',function(){return Array.prototype.join.call(x.getImageData(2,2,1,1).data,',');});
   x.save();x[prop]='#0000ff';x.save();x[prop]='#00ff00';x.restore();x.restore();
   answer(tag+'/'+kind+'/'+prop+'/nested',function(){return x[prop]===g;});
  }
 }
 for(var empty=0;empty<2;empty++) {
  var a=make(off);a.fillStyle='rgba(255, 0, 0, 0.5)';a.strokeStyle='rgba(255, 0, 0, 0.5)';
  if(!empty)a.save(); a.restore();a.fillRect(0,0,8,8);
  answer(tag+'/alpha/'+empty+'/read',function(){return a.fillStyle;});
  answer(tag+'/alpha/'+empty+'/pixel',function(){return Array.prototype.join.call(a.getImageData(2,2,1,1).data,',');});
 }
 for(var shadow=0;shadow<3;shadow++){
  var a=make(off),g=a.createLinearGradient(0,0,8,0);g.addColorStop(0,'red');g.addColorStop(1,'red');a.fillStyle=g;a.save();
  if(shadow===0)Object.defineProperty(a,'fillStyle',{value:'author',writable:true,configurable:true});
  if(shadow===1)Object.defineProperty(a,'fillStyle',{get:function(){return 'author';},configurable:true});
  if(shadow===2)Object.defineProperty(a,'fillStyle',{value:'author',writable:false,configurable:false});
  a.restore();answer(tag+'/shadow/'+shadow,function(){return a.fillStyle;});
 }
 var a=make(off);a.fillStyle='#ff0000';a.save();a.fillStyle='#00ff00';a.canvas.width=8;a.restore();
 answer(tag+'/resize/read',function(){return a.fillStyle;});
 answer(tag+'/resize/pixel',function(){return a.getImageData(0,0,1,1).data[3];});
}
// Saved colour / inner colour cross-product catches right-by-coincidence
// reads, not only obvious gradient identity errors.
var colours=['red','#ff0000','#f00','rgb(255, 0, 0)','rgba(255, 0, 0, 0.5)','#ff000080','transparent','rgba(10, 20, 30, 0.123)','rgba(10, 20, 30, 0.333)','rgba(10, 20, 30, 0.999)'];
for(var si=0;si<colours.length;si++)for(var ii=0;ii<colours.length;ii++){
 var a=make(true);a.fillStyle=colours[si];a.strokeStyle=colours[si];a.save();a.fillStyle=colours[ii];a.strokeStyle=colours[ii];a.restore();
 answer('colour/'+si+'/'+ii+'/fill',function(){return a.fillStyle;});
 answer('colour/'+si+'/'+ii+'/stroke',function(){return a.strokeStyle;});
 a.fillRect(0,0,8,8);answer('colour/'+si+'/'+ii+'/pixel',function(){return Array.prototype.join.call(a.getImageData(2,2,1,1).data,',');});
}
// Right-by-coincidence controls: do not expand an object-paint repair into
// synchronizing unrelated native fields whose setters already differ.
var a=make(true);a.fillStyle='red';a.fillStyle='not-a-colour';a.save();a.fillStyle='#ff0000';a.restore();
answer('invalid saved colour/coincidental read',function(){return a.fillStyle;});
var a=make(true);a.lineWidth=0;a.save();a.lineWidth=1;a.restore();
answer('invalid saved width/coincidental read',function(){return a.lineWidth;});
var a=make(true);a.globalCompositeOperation='not-an-operation';a.save();a.globalCompositeOperation='source-over';a.restore();
answer('invalid saved composite/coincidental read',function(){return a.globalCompositeOperation;});
