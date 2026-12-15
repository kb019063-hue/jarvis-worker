function OUT(s) { console.log(s); }
// main 04a9c9e never finishes the native turn-subtraction loop on this ramp.
var x=document.createElement('canvas').getContext('2d');
var g=x.createConicGradient(1e10,2,2);g.addColorStop(0,'red');g.addColorStop(1,'red');
x.fillStyle=g;x.fillRect(0,0,4,4);
OUT('large conic pixel => '+x.getImageData(1,1,1,1).data.join(','));
OUT('large conic the end => reached');
