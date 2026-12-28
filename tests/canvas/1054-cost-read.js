// Ordinary HTML restoration overhead, excluding rasterization.
var c=document.createElement('canvas');c.width=2;c.height=2;
var x=c.getContext('2d'),g=x.createLinearGradient(0,0,2,0),checksum=0;
g.addColorStop(0,'red');g.addColorStop(1,'blue');x.fillStyle=g;x.strokeStyle=g;
for(var batch=0;batch<40;batch++) {
 gc();
 for(var i=0;i<1000;i++) {
  x.save();x.fillStyle='#000000';x.strokeStyle='#ffffff';
  checksum+=x.restore()===undefined;
 }
}
console.log('restore checksum='+checksum);
