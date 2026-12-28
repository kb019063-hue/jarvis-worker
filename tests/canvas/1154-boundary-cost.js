// 160,000 boundary pairs through the normal instance door, both interfaces.
var c=document.createElement('canvas');c.width=2;c.height=2;
var xs=[c.getContext('2d'),new OffscreenCanvas(2,2).getContext('2d')],sum=0;
for(var batch=0;batch<8;batch++){
 gc();
 for(var i=0;i<10000;i++)for(var k=0;k<2;k++){
  var x=xs[k];x.beginPath();x.moveTo(0,0);x.lineTo(1,1);x.closePath();sum++;
 }
}
console.log('boundary checksum='+sum);
