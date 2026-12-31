// Bounded assignment cycles on both interfaces, explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0,sym=Symbol();
var vals=['left','center','bogus','right',{toString:function(){return 'end';}},{[Symbol.toPrimitive]:function(){return 'start';}}];
var bvals=['top','middle','bogus','alphabetic',{toString:function(){return 'bottom';}}];
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   try{x.textAlign=sym;}catch(e){}
   x.textAlign=vals[i%vals.length];
   x.textBaseline=bvals[i%bvals.length];
   checksum++;
  }
 }
 gc();
}
console.log('text-align-baseline checksum='+checksum);
