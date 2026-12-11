function OUT(s) { console.log(s); }
var mk = function () { var c = document.createElement('canvas'); c.width = c.height = 8; return c; };
var _s = []; var ask = function (q, fn) { _s.push([q, fn]); };
// The quadratic, filled opaque WHITE on BLACK: white-on-black with alpha 255
// leaves the channel equal to the coverage of the pixel, so Chromium's own
// coverage can be read off directly at every pixel the shape touches.
ask('Q white on black quadratic 0,8 4,-4 8,8', function () {
  var x = mk().getContext('2d');
  x.fillStyle = 'rgb(0,0,0)'; x.fillRect(0, 0, 8, 8);
  x.fillStyle = 'rgb(255,255,255)';
  x.beginPath(); x.moveTo(0, 8); x.quadraticCurveTo(4, -4, 8, 8); x.closePath(); x.fill();
  var d = x.getImageData(0, 0, 8, 8).data; var rows = [];
  for (var yy = 0; yy < 8; yy++) { var r = []; for (var xx = 0; xx < 8; xx++) r.push(d[(yy*8+xx)*4]); rows.push('y' + yy + ' ' + r.join(' ')); }
  return '\n' + rows.join('\n');
});
// the same for the two triangles and the line, so every lost pixel can be read
ask('Q2 white on black triangle 1,1 7,2 3,7', function () {
  var x = mk().getContext('2d');
  x.fillStyle = 'rgb(0,0,0)'; x.fillRect(0, 0, 8, 8);
  x.fillStyle = 'rgb(255,255,255)';
  x.beginPath(); x.moveTo(1, 1); x.lineTo(7, 2); x.lineTo(3, 7); x.closePath(); x.fill();
  var d = x.getImageData(0, 0, 8, 8).data; var rows = [];
  for (var yy = 0; yy < 8; yy++) { var r = []; for (var xx = 0; xx < 8; xx++) r.push(d[(yy*8+xx)*4]); rows.push('y' + yy + ' ' + r.join(' ')); }
  return '\n' + rows.join('\n');
});
ask('Q3 white on black line 1 wide 0,4 to 8,4', function () {
  var x = mk().getContext('2d');
  x.fillStyle = 'rgb(0,0,0)'; x.fillRect(0, 0, 8, 8);
  x.fillStyle = 'rgb(255,255,255)'; x.lineWidth = 1;
  x.beginPath(); x.moveTo(0, 4); x.lineTo(8, 4); x.stroke();
  var d = x.getImageData(0, 0, 8, 8).data; var rows = [];
  for (var yy = 0; yy < 8; yy++) { var r = []; for (var xx = 0; xx < 8; xx++) r.push(d[(yy*8+xx)*4]); rows.push('y' + yy + ' ' + r.join(' ')); }
  return '\n' + rows.join('\n');
});
for (var q = 0; q < _s.length; q++) OUT(_s[q][0] + ' => ' + _s[q][1]());
