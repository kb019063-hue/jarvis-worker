// Bounded save/restore cycles on both interfaces, explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0;
var vals=['#ff0000','#00ff00','rgba(255,0,0,0.5)','rgb(1,2,3)','#123456'];
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   x.save();
   x.fillStyle=vals[i%vals.length];
   x.lineWidth=(i%17)+1;
   x.restore();
   checksum++;
  }
 }
 gc();
}
console.log('save-restore checksum='+checksum);
