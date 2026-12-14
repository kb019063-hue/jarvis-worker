function OUT(s) { console.log(s); }
// The table the 49 live in: partial coverage over a TRANSLUCENT ground.
// A triangle's edge pixel, swept over a ground that is itself half-transparent.
var mk=function(){var c=document.createElement('canvas');c.width=c.height=8;return c;};
var px=function(x,X,Y){var d=x.getImageData(X,Y,1,1).data;return [d[0],d[1],d[2],d[3]].join(',');};
// Ground: rgba(200,100,50,0.5) -- the H page's ground.
// Source: rgba(17,34,51,0.75) -- the H page's source. Sweep coverage by moving a
// triangle's vertical edge across pixel column 3.
for (var k=0;k<9;k++){
  var e=2.5+0.25*k;                    // edge between x=2.5 and 4.5
  var x=mk().getContext('2d');
  x.fillStyle='rgba(200,100,50,0.5)'; x.fillRect(0,0,8,8);
  x.fillStyle='rgba(17,34,51,0.75)';
  x.beginPath(); x.moveTo(e,0); x.lineTo(8,0); x.lineTo(e,8); x.closePath(); x.fill();
  OUT('edge='+e.toFixed(2)+' col3 => '+px(x,3,1));
}
// Same, source opaque (no source alpha), to separate the two alphas.
for (var k=0;k<9;k++){
  var e=2.5+0.25*k;
  var x=mk().getContext('2d');
  x.fillStyle='rgba(200,100,50,0.5)'; x.fillRect(0,0,8,8);
  x.fillStyle='rgb(17,34,51)';
  x.beginPath(); x.moveTo(e,0); x.lineTo(8,0); x.lineTo(e,8); x.closePath(); x.fill();
  OUT('OPAQUE edge='+e.toFixed(2)+' col3 => '+px(x,3,1));
}
OUT('the end => reached');
