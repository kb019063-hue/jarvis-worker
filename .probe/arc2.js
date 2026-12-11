function OUT(s) { console.log(s); }
// 1. arc alone, closed (no chord line)
var a = document.createElement('canvas'); a.width = a.height = 200;
var x = a.getContext('2d');
x.fillStyle = '#fff'; x.fillRect(0,0,200,200);
x.fillStyle = '#00ff00';
x.beginPath(); x.moveTo(20,100); x.arc(60,100,40,Math.PI,0,false); x.closePath(); x.fill();
var d = x.getImageData(60,60,1,1).data;
OUT('arc+closePath => ' + [d[0],d[1],d[2],d[3]].join(','));
// 2. same, no closePath
var b = document.createElement('canvas'); b.width = b.height = 200;
var y = b.getContext('2d');
y.fillStyle = '#fff'; y.fillRect(0,0,200,200);
y.fillStyle = '#00ff00';
y.beginPath(); y.moveTo(20,100); y.arc(60,100,40,Math.PI,0,false); y.fill();
var e = y.getImageData(60,60,1,1).data;
OUT('arc, no close => ' + [e[0],e[1],e[2],e[3]].join(','));
// 3. a rectangle with a fractional edge at y=60 to test the plain rasteriser
var c = document.createElement('canvas'); c.width = c.height = 200;
var z = c.getContext('2d');
z.fillStyle = '#fff'; z.fillRect(0,0,200,200);
z.fillStyle = '#00ff00';
z.beginPath(); z.rect(60, 60.0, 1, 40); z.fill();
var f = z.getImageData(60,60,1,1).data;
OUT('rect y=60.0 => ' + [f[0],f[1],f[2],f[3]].join(','));
var g2 = z.getImageData(61,60,1,1).data;
OUT('rect y=60.0 at 61,60 => ' + [g2[0],g2[1],g2[2],g2[3]].join(','));
