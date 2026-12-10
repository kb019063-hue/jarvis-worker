// Method lookup upper bound, separate from creating/painting gradients.
var c=document.createElement('canvas'),x=c.getContext('2d'),g=x.createLinearGradient(0,0,8,0),checksum=0;
for(var batch=0;batch<32;batch++) {
    gc();
    for(var i=0;i<20000;i++) {
        checksum+=(g.addColorStop===g.addColorStop);
        checksum+=(typeof g.addColorStop==='function');
    }
}
console.log('lookup checksum='+checksum);
