// Measurement and common numeric reads, both context interfaces.
var c=document.createElement('canvas');c.width=2;c.height=2;
var xs=[c.getContext('2d'),new OffscreenCanvas(2,2).getContext('2d')];
xs.forEach(function(x){x.font='20px sans-serif';});
var sum=0;
for(var batch=0;batch<8;batch++){
 gc();
 for(var i=0;i<500;i++)for(var k=0;k<2;k++){
  var m=xs[k].measureText('Hello AV');
  sum+=Math.round(m.width+m.actualBoundingBoxAscent+m.actualBoundingBoxDescent);
 }
}
console.log('measure checksum='+sum);
