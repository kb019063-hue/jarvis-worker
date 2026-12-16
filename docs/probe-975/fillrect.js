function OUT(s) { console.log(s); }
var mk=function(){var c=document.createElement('canvas');c.width=c.height=8;return c;};
var px=function(x,X,Y){var d=x.getImageData(X,Y,1,1).data;return [d[0],d[1],d[2],d[3]].join(',');};
var G='rgb(200,100,50)';
// Where does an opaque white fillRect with a fractional left edge actually start?
for (var k=0;k<5;k++){
  var x=mk().getContext('2d'); x.fillStyle=G; x.fillRect(0,0,8,8);
  x.fillStyle='rgb(255,255,255)';
  var f=0.25*k; x.fillRect(3+f,0,8,8);
  OUT('fillRect left='+(3+f)+' => col2 '+px(x,2,4)+' col3 '+px(x,3,4)+' col4 '+px(x,4,4));
}
// And a fractional top edge, to see if it is the left only or all edges
for (var k=0;k<5;k++){
  var y=mk().getContext('2d'); y.fillStyle=G; y.fillRect(0,0,8,8);
  y.fillStyle='rgb(255,255,255)';
  var f=0.25*k; y.fillRect(0,3+f,8,8);
  OUT('fillRect top='+(3+f)+' => row2 '+px(y,4,2)+' row3 '+px(y,4,3)+' row4 '+px(y,4,4));
}
