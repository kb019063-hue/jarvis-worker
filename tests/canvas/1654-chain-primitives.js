function OUT(s) { console.log(s); }
(function(){
  var ops=['copy','source-in','source-out','destination-in','destination-atop','source-over'];
  var kinds=['fill','stroke','strokeRect','image','text'];
  var scopes=['whole','clipped','offscreen'];
  ops.forEach(function(op){ kinds.forEach(function(kind){ scopes.forEach(function(scope){
    var canvas=scope==='offscreen' ? new OffscreenCanvas(12,8) : document.createElement('canvas');
    canvas.width=12; canvas.height=8; var c=canvas.getContext('2d');
    c.fillStyle='red'; c.fillRect(0,0,12,8);
    if(scope==='clipped'){c.beginPath();c.rect(1,1,7,6);c.clip();}
    c.globalCompositeOperation=op; c.shadowColor='rgba(0,255,0,0.5)'; c.shadowOffsetX=4;
    c.filter='invert(100%) brightness(0%)'; c.fillStyle='blue'; c.strokeStyle='blue'; c.lineWidth=2;
    if(kind==='fill'){c.beginPath();c.rect(2,2,2,2);c.fill();}
    if(kind==='stroke'){c.beginPath();c.rect(2,2,2,2);c.stroke();}
    if(kind==='strokeRect')c.strokeRect(2,2,2,2);
    if(kind==='image'){var im=document.createElement('canvas'); im.width=2;im.height=2;var x=im.getContext('2d');x.fillStyle='blue';x.fillRect(0,0,2,2);c.drawImage(im,2,2);}
    if(kind==='text'){c.font='6px sans-serif'; c.fillText('x',2,6);}
    var d=c.getImageData(0,0,12,8).data;
    function pixel(x,y){var n=(y*12+x)*4;return [d[n],d[n+1],d[n+2],d[n+3]].join(',');}
    OUT(op+' '+kind+' '+scope+' => '+[pixel(0,0),pixel(1,1),pixel(2,2),pixel(3,2),pixel(6,2),pixel(7,2),pixel(10,2),pixel(11,7)].join(' | '));
  }); }); });
})();
