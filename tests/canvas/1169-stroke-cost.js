// Drawing neighbour: 16,000 native closed-rectangle strokes, both interfaces.
var c=document.createElement('canvas');c.width=20;c.height=20;
var xs=[c.getContext('2d'),new OffscreenCanvas(20,20).getContext('2d')],sum=0;
for(var batch=0;batch<8;batch++){
 gc();
 for(var i=0;i<1000;i++)for(var k=0;k<2;k++){
  var x=xs[k];x.beginPath();x.moveTo(2,2);x.lineTo(2,18);x.lineTo(18,18);x.lineTo(18,2);x.closePath();x.stroke();sum++;
 }
}
console.log('stroke checksum='+sum);
