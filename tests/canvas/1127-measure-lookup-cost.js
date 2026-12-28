// Isolate changed operation lookup from snapshot creation/numeric getters.
var c=document.createElement('canvas');c.width=2;c.height=2;
var xs=[c.getContext('2d'),new OffscreenCanvas(2,2).getContext('2d')],sum=0;
for(var batch=0;batch<8;batch++){
 gc();
 for(var i=0;i<5000;i++)for(var k=0;k<2;k++)sum+=xs[k].measureText===xs[k].measureText;
}
console.log('lookup checksum='+sum);
