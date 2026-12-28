// State synchronization cost, deliberately excluding rasterization.
var x=new OffscreenCanvas(2,2).getContext('2d'),g=x.createLinearGradient(0,0,2,0),checksum=0;
g.addColorStop(0,'red');g.addColorStop(1,'blue');x.fillStyle=g;x.strokeStyle=g;
for(var batch=0;batch<40;batch++) {
 gc();
 for(var i=0;i<1000;i++) {
  x.save();x.fillStyle='#000000';x.strokeStyle='#ffffff';
  checksum+=x.restore()===undefined;
 }
}
console.log('restore checksum='+checksum);
