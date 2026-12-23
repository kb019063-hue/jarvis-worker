// Short bounded paths and explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0;
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   if(i%100===0)x.beginPath();
   x.roundRect(8,8,40,30,[6,{x:10,y:5},4,3]);checksum++;
  }
 }
 gc();
}
console.log('path checksum='+checksum);
