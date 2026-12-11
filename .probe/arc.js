function OUT(s) { console.log(s); }
var c = document.createElement('canvas'); c.width = 200; c.height = 120;
var x = c.getContext('2d');
x.fillStyle = '#fff'; x.fillRect(0, 0, 200, 120);
x.fillStyle = '#00ff00';
x.beginPath(); x.moveTo(20, 100); x.arc(60, 100, 40, Math.PI, 0, false); x.closePath(); x.fill();
var d = x.getImageData(60, 58, 1, 4).data;
for (var i = 0; i < 4; i++) OUT('y=' + (58 + i) + ' => ' + [d[i*4],d[i*4+1],d[i*4+2],d[i*4+3]].join(','));
