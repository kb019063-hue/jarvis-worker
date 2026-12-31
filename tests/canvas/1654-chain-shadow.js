function OUT(s) { console.log(s); }
(function(){
  var ops=['copy','source-in','source-out','destination-in','destination-atop','source-over','destination-out'];
  var filters=['brightness(0%) invert(100%)','invert(100%) brightness(0%)','invert(100%) invert(100%)','contrast(200%) brightness(200%)','grayscale(100%) sepia(100%)','hue-rotate(180deg) saturate(0%)','saturate(0%) grayscale(100%) invert(100%)','brightness(200%) contrast(200%) sepia(100%)','opacity(50%) invert(100%)','invert(100%) opacity(50%)','blur(1px) invert(100%)','invert(100%) drop-shadow(2px 0 0 rgb(255,255,0))','none','invert(100%)'];
  var modes=['offset','overlap','zero','no-shadow','clip','fractional-clip','offscreen','outside-left','outside-right','alpha-source','global-alpha'];
  ops.forEach(function(op){filters.forEach(function(filter){modes.forEach(function(mode){
    var canvas=mode==='offscreen' ? new OffscreenCanvas(10,8) : document.createElement('canvas');
    canvas.width=10; canvas.height=8;
    var c=canvas.getContext('2d'); c.fillStyle='rgb(255,0,0)';c.fillRect(0,0,10,8);
    if(mode==='clip'||mode==='fractional-clip'){c.beginPath();c.rect(mode==='clip'?1:1.5,1,7,6);c.clip();}
    c.globalCompositeOperation=op;c.fillStyle=mode==='alpha-source'?'rgba(0,0,255,0.5)':'rgb(0,0,255)';
    if(mode==='global-alpha')c.globalAlpha=0.5;
    c.shadowColor=mode==='no-shadow' ? 'rgba(0,0,0,0)' : 'rgba(0,255,0,0.5)';
    c.shadowOffsetX=mode==='zero' ? 0 : mode==='overlap' ? 1 : mode==='outside-right' ? -3 : 3;
    c.filter=filter; c.fillRect(mode==='outside-left' ? -2 : mode==='outside-right' ? 11 : 2,2,2,2);
    var d=c.getImageData(0,0,10,8).data;
    function px(x,y){var i=(y*10+x)*4;return [d[i],d[i+1],d[i+2],d[i+3]].join(',');}
    OUT(op+' '+filter+' '+mode+' => '+[[0,0],[1,1],[2,2],[3,2],[4,2],[5,2],[6,2],[7,2],[8,2],[9,7]].map(function(p){return px(p[0],p[1]);}).join(' | '));
  });});});
})();
