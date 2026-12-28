function OUT(s) { console.log(s); }
// Control page: the SAME fractional coverage the H page's 49 hit, asked two ways,
// through a door main already has (fillRect at a fractional edge, and a clip),
// with no shape arithmetic and no clip-lerp to argue about.
var mk = function () { var c = document.createElement('canvas'); c.width = c.height = 8; return c; };
var px = function (x, X, Y) { var d = x.getImageData(X, Y, 1, 1).data; return [d[0], d[1], d[2], d[3]].join(','); };
var G = 'rgb(200, 100, 50)';
var run = function (label, fn) {
  var x = mk().getContext('2d');
  x.fillStyle = G; x.fillRect(0, 0, 8, 8);
  fn(x);
  OUT(label + ' => ' + px(x, 3, 4));
};
// A: fillRect with its left edge at 3.5 -- half a pixel of coverage on column 3.
run('A fillRect x=3.5 opaque', function (x) { x.fillStyle = 'rgb(255,255,255)'; x.fillRect(3.5, 0, 8, 8); });
run('A fillRect x=3.5 a=0.5', function (x) { x.fillStyle = 'rgba(255,255,255,0.5)'; x.fillRect(3.5, 0, 8, 8); });
run('A fillRect x=3.5 a=0.75', function (x) { x.fillStyle = 'rgba(255,255,255,0.75)'; x.fillRect(3.5, 0, 8, 8); });
run('A fillRect x=3.25 opaque', function (x) { x.fillStyle = 'rgb(255,255,255)'; x.fillRect(3.25, 0, 8, 8); });
run('A fillRect x=3.75 opaque', function (x) { x.fillStyle = 'rgb(255,255,255)'; x.fillRect(3.75, 0, 8, 8); });
// B: the same coverage via a clip, filled opaque -- the H page's clip rows' door.
run('B clip x=3.5 opaque', function (x) { x.beginPath(); x.rect(3.5, 0, 8, 8); x.clip(); x.fillStyle = 'rgb(255,255,255)'; x.fillRect(0, 0, 8, 8); });
run('B clip x=3.5 a=0.5', function (x) { x.beginPath(); x.rect(3.5, 0, 8, 8); x.clip(); x.fillStyle = 'rgba(255,255,255,0.5)'; x.fillRect(0, 0, 8, 8); });
run('B clip x=3.5 a=0.75', function (x) { x.beginPath(); x.rect(3.5, 0, 8, 8); x.clip(); x.fillStyle = 'rgba(255,255,255,0.75)'; x.fillRect(0, 0, 8, 8); });
run('B clip x=3.25 opaque', function (x) { x.beginPath(); x.rect(3.25, 0, 8, 8); x.clip(); x.fillStyle = 'rgb(255,255,255)'; x.fillRect(0, 0, 8, 8); });
// C: a triangle edge at the same place -- the H page's triangle rows.
run('C tri edge x=3.5 opaque', function (x) { x.beginPath(); x.moveTo(3.5, 0); x.lineTo(8, 0); x.lineTo(3.5, 8); x.closePath(); x.fillStyle = 'rgb(255,255,255)'; x.fill(); });
OUT('the end => reached');
