// Raster cost of the changed nearest-pattern sample path, no transform change.
var c=document.createElement('canvas');c.width=64;c.height=64;
var x=c.getContext('2d'),t=document.createElement('canvas');t.width=2;t.height=2;
var s=t.getContext('2d');s.fillStyle='red';s.fillRect(0,0,1,2);s.fillStyle='blue';s.fillRect(1,0,1,2);
x.fillStyle=x.createPattern(t,'repeat');x.imageSmoothingEnabled=false;var checksum=0;
for(var batch=0;batch<20;batch++){gc();for(var i=0;i<10;i++){x.fillRect(0,0,64,64);checksum++;}}
console.log('render checksum='+checksum);
