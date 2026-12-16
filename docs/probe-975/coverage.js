function OUT(s) { console.log(s); }
var mk=function(){var c=document.createElement('canvas');c.width=c.height=8;return c;};
var px=function(x,X,Y){var d=x.getImageData(X,Y,1,1).data;return [d[0],d[1],d[2],d[3]].join(',');};
// The exact family of the 49: triangle, translucent source, translucent ground,
// globalAlpha, reading the half-covered edge pixel. Sweep the edge finely so the
// engine's mask takes every value from 0 to 255.
for (var gi=0; gi<2; gi++) {
  var g = gi? 0.75 : 0.5;
  var line=[];
  for (var k=0;k<64;k++){
    var e = 3.0 + k*0.015625;      // 3.0000 .. 3.9844
    var x=mk().getContext('2d');
    x.globalAlpha=g; x.fillStyle='rgba(17,34,51,0.75)';
    x.beginPath(); x.moveTo(e,0); x.lineTo(8,0); x.lineTo(e,8); x.closePath(); x.fill();
    var d=x.getImageData(3,1,1,1).data;
    line.push(d[0]+','+d[1]+','+d[2]+','+d[3]);
  }
  OUT('g='+g+' => '+line.join(' '));
}
