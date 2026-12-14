function OUT(s) { console.log(s); }
var mk=function(){var c=document.createElement('canvas');c.width=c.height=8;return c;};
var px=function(x,X,Y){var d=x.getImageData(X,Y,1,1).data;return [d[0],d[1],d[2],d[3]].join(',');};
// The exact lost-family setup: triangle in rgba(17,34,51,0.75) at globalAlpha g
// over ground rgba(200,100,50,0.5). Sweep the edge so coverage takes every value.
for (var gi=0; gi<2; gi++) {
  var g = gi? 0.75 : 0.5;
  for (var k=0;k<17;k++){
    var e = 3.0 + k*0.0625;   // edge from 3.00 to 4.00 in 1/16 steps
    var x=mk().getContext('2d');
    x.fillStyle='rgba(200,100,50,0.5)'; x.fillRect(0,0,8,8);
    x.globalAlpha=g; x.fillStyle='rgba(17,34,51,0.75)';
    x.beginPath(); x.moveTo(e,0); x.lineTo(8,0); x.lineTo(e,8); x.closePath(); x.fill();
    OUT('g='+g+' e='+e.toFixed(4)+' col3 => '+px(x,3,1));
  }
}
OUT('the end => reached');
