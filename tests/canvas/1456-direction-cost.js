// Bounded assignment cycles on both interfaces, explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0,sym=Symbol();
var vals=['ltr','rtl','inherit','LTR','',4,null,{toString:function(){return 'ltr';}},{[Symbol.toPrimitive]:function(){return 'rtl';}}];
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   try{x.direction=sym;}catch(e){}
   x.direction=vals[i%vals.length];
   checksum++;
  }
 }
 gc();
}
console.log('direction checksum='+checksum);
