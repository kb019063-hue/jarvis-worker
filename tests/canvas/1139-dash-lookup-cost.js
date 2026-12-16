// Changed operation lookup, distinct from array allocation or native stroking.
var c=document.createElement('canvas');c.width=2;c.height=2;
var xs=[c.getContext('2d'),new OffscreenCanvas(2,2).getContext('2d')],sum=0;
for(var batch=0;batch<8;batch++){
 gc();
 for(var i=0;i<50000;i++)for(var k=0;k<2;k++)sum+=xs[k].getLineDash===xs[k].getLineDash;
}
console.log('lookup checksum='+sum);
