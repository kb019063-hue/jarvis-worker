// Gradient creation plus the two stops needed for an ordinary fill. Allocating
// loops stay short, with GC between each batch; no unbounded stop lists.
var c=document.createElement('canvas'),x=c.getContext('2d'),checksum=0;
for(var batch=0;batch<80;batch++) {
    gc();
    for(var i=0;i<1000;i++) {
        var g=x.createLinearGradient(0,0,8,0);
        g.addColorStop(0,'red');g.addColorStop(1,'blue');
        x.fillStyle=g;
        checksum+=x.fillStyle===g;
    }
}
console.log('gradient checksum='+checksum);
