function OUT(s) { console.log(s); }
var canvas = document.createElement('canvas');
canvas.width = 200; canvas.height = 120;
document.body.appendChild(canvas);
var c = canvas.getContext('2d');
var acc = 0;
for (var i = 0; i < 6000; i++) {
  c.shadowColor = 'rgba(255, 0, 0, 0.5)';
  c.shadowBlur = 6;
  c.shadowOffsetX = 10;
  c.shadowOffsetY = 4;
  c.fillStyle = '#0033cc';
  c.fillRect(10, 10, 40, 30);
  acc += c.shadowBlur * 3 + c.shadowOffsetX * 5 + c.shadowOffsetY * 7 + c.shadowColor.length;
}
OUT('shadow-members checksum=' + acc);
