function OUT(s) { console.log(s); }
var c = document.createElement('canvas'); c.width = 200; c.height = 120;
var x = c.getContext('2d');
x.fillStyle = '#fff'; x.fillRect(0,0,200,120);
x.fillStyle = '#00ff00';
// the SVG's own flattening: centre (60,100) r40, half circle in 9 chords
x.beginPath(); x.moveTo(20,100);
for (var i=1;i<=9;i++){ var t=Math.PI + Math.PI*i/9; x.lineTo(60+40*Math.cos(t), 100+40*Math.sin(t)); }
x.lineTo(20,100);
x.fill();
function rd(px,py){var d=x.getImageData(px,py,1,1).data;return [d[0],d[1],d[2],d[3]].join(',');}
OUT('poly9 y=60 => ' + rd(60,60));
// and the same polygon closed by closePath
