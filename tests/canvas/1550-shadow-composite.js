function OUT(s) { console.log(s); }
(function () {
  var ops = ['copy', 'source-in', 'source-out', 'destination-in', 'destination-atop', 'source-over', 'destination-out'];
  var modes = ['offset', 'overlap', 'zero', 'transparent', 'clip', 'alpha', 'blur', 'offscreen'];
  function rgba(d, x, y) { var i=(y*8+x)*4; return [d[i],d[i+1],d[i+2],d[i+3]].join(','); }
  ops.forEach(function(op) { modes.forEach(function(mode) {
    var canvas = mode === 'offscreen' ? new OffscreenCanvas(8,8) : document.createElement('canvas');
    canvas.width=8; canvas.height=8;
    var c=canvas.getContext('2d');
    c.fillStyle='rgb(255,0,0)'; c.fillRect(0,0,8,8);
    if (mode === 'clip') { c.beginPath(); c.rect(1,1,5,5); c.clip(); }
    c.globalCompositeOperation=op; c.fillStyle=mode==='alpha' ? 'rgba(0,0,255,0.5)' : 'rgb(0,0,255)';
    c.shadowColor=mode==='transparent' ? 'transparent' : 'rgba(0,255,0,0.5)';
    c.shadowOffsetX=mode==='zero' ? 0 : mode==='overlap' ? 1 : 3;
    c.shadowBlur=mode==='blur' ? 2 : 0;
    c.fillRect(2,2,2,2);
    var d=c.getImageData(0,0,8,8).data, a=[];
    [[0,0],[1,1],[2,2],[3,2],[4,2],[5,2],[6,2],[7,7]].forEach(function(p){ a.push(rgba(d,p[0],p[1])); });
    OUT(op+' '+mode+' => '+a.join(' | '));
  }); });
})();
