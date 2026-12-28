// Bounded dirty-then-reset cycles on both interfaces, explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0;
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   x.globalAlpha=0.5;x.setLineDash([2,3]);x.fillStyle='#ff0000';x.fillRect(0,0,32,32);
   if(typeof x.reset==='function')x.reset();
   checksum++;
  }
 }
 gc();
}
console.log('reset checksum='+checksum);
