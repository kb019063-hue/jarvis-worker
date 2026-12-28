// Measure creation plus the numeric fields a drawing library usually reads.
var c=document.createElement('canvas'),x=c.getContext('2d');
x.font='20px sans-serif';
var checksum=0;
for(var batch=0;batch<8;batch++) {
    gc();
    for(var i=0;i<1000;i++) {
        var m=x.measureText('Hello AV');
        checksum+=Math.round(m.width+m.actualBoundingBoxAscent+m.actualBoundingBoxDescent);
    }
}
console.log('measure checksum='+checksum);
