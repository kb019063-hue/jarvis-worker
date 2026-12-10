// A deliberately read-heavy upper-bound cost, distinct from measuring text.
var c=document.createElement('canvas'),x=c.getContext('2d'),m=x.measureText('Hello AV');
var checksum=0;
for(var batch=0;batch<8;batch++) {
    gc();
    for(var i=0;i<20000;i++) checksum+=m.width+m.actualBoundingBoxAscent+m.actualBoundingBoxDescent;
}
console.log('read checksum='+Math.round(checksum));
