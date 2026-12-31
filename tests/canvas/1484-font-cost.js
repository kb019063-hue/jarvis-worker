// Bounded assignment cycles on both interfaces, explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0,sym=Symbol();
var vals=['20px serif','italic bold 12px Georgia, serif','garbage','12pt serif','larger serif','12px "Times New Roman", serif',{toString:function(){return '22px serif';}},{[Symbol.toPrimitive]:function(){return '33px monospace';}}];
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   try{x.font=sym;}catch(e){}
   x.font=vals[i%vals.length];
   checksum++;
  }
 }
 gc();
}
console.log('font checksum='+checksum);
