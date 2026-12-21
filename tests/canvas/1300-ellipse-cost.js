// Short bounded paths and explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0;
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   if(i%100===0)x.beginPath();
   x.ellipse(8,8,6,5,0,0,1,false);checksum++;
  }
 }
 gc();
}
console.log('path checksum='+checksum);
