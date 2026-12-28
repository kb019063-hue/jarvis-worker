// Run alone: bounded batches and explicit collections, all six factories.
var c=document.createElement('canvas');c.width=2;c.height=2;
var xs=[c.getContext('2d'),new OffscreenCanvas(2,2).getContext('2d')];
var names=['createLinearGradient','createRadialGradient','createConicGradient'];
var args=[[0,0,2,2],[1,1,0,1,1,2],[0,1,1]],sum=0;
for(var batch=0;batch<20;batch++){
 gc();
 for(var i=0;i<100;i++)for(var k=0;k<2;k++)for(var j=0;j<3;j++){
  var g=xs[k][names[j]].apply(xs[k],args[j]);g.addColorStop(0,'red');g.addColorStop(1,'red');
  xs[k].fillStyle=g;sum+=xs[k].fillStyle===g;
 }
}
console.log('factory checksum='+sum);
