function OUT(s) { console.log(s); }
(function () {
  var ops = ['copy', 'source-in', 'source-out', 'destination-in', 'destination-atop', 'source-over', 'destination-out'];
  var modes = ['offset', 'overlap', 'zero', 'transparent', 'clip', 'alpha', 'blur', 'offscreen', 'global-alpha', 'translucent-destination', 'outside', 'fractional-clip', 'filter', 'transparent-source', 'shadow-off-canvas', 'fractional-no-shadow'];
  function rgba(d, x, y) { var i=(y*8+x)*4; return [d[i],d[i+1],d[i+2],d[i+3]].join(','); }
  ops.forEach(function(op) { modes.forEach(function(mode) {
    var canvas = mode === 'offscreen' ? new OffscreenCanvas(8,8) : document.createElement('canvas');
    canvas.width=8; canvas.height=8;
    var c=canvas.getContext('2d');
    c.fillStyle=mode==='translucent-destination' ? 'rgba(255,0,0,0.5)' : 'rgb(255,0,0)'; c.fillRect(0,0,8,8);
    if (mode === 'clip' || mode === 'fractional-clip' || mode === 'fractional-no-shadow') { c.beginPath(); c.rect(mode==='clip' ? 1 : 1.5,1,5,5); c.clip(); }
    c.globalCompositeOperation=op; c.fillStyle=mode==='alpha' ? 'rgba(0,0,255,0.5)' : 'rgb(0,0,255)';
    if (mode==='global-alpha') c.globalAlpha=0.5;
    if (mode==='filter') c.filter='opacity(50%)';
    if (mode==='transparent-source') c.fillStyle='transparent';
    c.shadowColor=(mode==='transparent' || mode==='fractional-no-shadow') ? 'transparent' : 'rgba(0,255,0,0.5)';
    c.shadowOffsetX=mode==='zero' ? 0 : mode==='overlap' ? 1 : 3;
    c.shadowBlur=mode==='blur' ? 2 : 0;
    if (mode==='shadow-off-canvas') c.shadowOffsetX=50;
    c.fillRect(mode==='outside' ? 20 : 2,2,2,2);
    var d=c.getImageData(0,0,8,8).data, a=[];
    [[0,0],[1,1],[2,2],[3,2],[4,2],[5,2],[6,2],[7,7]].forEach(function(p){ a.push(rgba(d,p[0],p[1])); });
    OUT(op+' '+mode+' => '+a.join(' | '));
  }); });
})();
