// The changed lookup, context.factory, not the unchanged gradient.addColorStop.
var c=document.createElement('canvas');c.width=2;c.height=2;
var xs=[c.getContext('2d'),new OffscreenCanvas(2,2).getContext('2d')];
var names=['createLinearGradient','createRadialGradient','createConicGradient'],sum=0;
for(var batch=0;batch<8;batch++){
 gc();
 for(var i=0;i<5000;i++)for(var k=0;k<2;k++)for(var j=0;j<3;j++){
  sum+=xs[k][names[j]]===xs[k][names[j]];
 }
}
console.log('lookup checksum='+sum);
