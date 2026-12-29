// Bounded assignment cycles on both interfaces, explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0,sym=Symbol();
var cvals=['round','bogus','square',{toString:function(){return 'butt';}}, {[Symbol.toPrimitive]:function(){return 'round';}}];
var jvals=['bevel','bogus','round',{toString:function(){return 'miter';}}, {[Symbol.toPrimitive]:function(){return 'bevel';}}];
var nvals=[2.5,-1,Infinity,'4.25',{valueOf:function(){return 3.5;}}, {[Symbol.toPrimitive]:function(){return 6;}}];
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   try{x.lineCap=sym;}catch(e){}
   try{x.miterLimit=sym;}catch(e){}
   x.lineCap=cvals[i%cvals.length];
   x.lineJoin=jvals[i%jvals.length];
   x.miterLimit=nvals[i%nvals.length];
   checksum++;
  }
 }
 gc();
}
console.log('line-cap-join-miter checksum='+checksum);
