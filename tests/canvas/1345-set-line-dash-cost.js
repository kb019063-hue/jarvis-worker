// Bounded conversions on both interfaces, explicit GC between batches.
var contexts=[document.createElement('canvas').getContext('2d'),new OffscreenCanvas(32,32).getContext('2d')],checksum=0;
function gen(){return (function*(){yield 2;yield 4;})();}
for(var b=0;b<20;b++){
 for(var j=0;j<contexts.length;j++){
  var x=contexts[j];
  for(var i=0;i<2000;i++){
   var pick=i%5;
   if(pick===0)x.setLineDash([i%7,3]);
   else if(pick===1)x.setLineDash(new Set([2,4]));
   else if(pick===2)x.setLineDash(gen());
   else if(pick===3)x.setLineDash(['3','4']);
   else x.setLineDash([0.5,1.25]);
   checksum++;
  }
 }
 gc();
}
console.log('dash checksum='+checksum);
