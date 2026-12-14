function OUT(s) { console.log(s); }
// The coverage table: a rectangle whose LEFT edge stands at a known fraction of a
// pixel, on a fixed opaque ground, at full source alpha and full coverage
// otherwise. The covered share of the boundary pixel is (1 - f) for edge at
// x = k + f. No clip, no globalAlpha, no shape: the only unknown is how the
// browser folds a partial coverage into source-over.
//
// Every query is one line:  cov=<share 0..255> src=<v> a=<a> => r,g,b,alpha
var mk = function () { var c = document.createElement('canvas'); c.width = c.height = 4; return c; };
var px = function (x, X, Y) { var d = x.getImageData(X, Y, 1, 1).data; return [d[0], d[1], d[2], d[3]].join(','); };
var GROUND = 'rgb(200, 100, 50)';       // opaque, the same ground as the H page
var VALS = [0, 50, 100, 200, 255];
var ALPHAS = [1.0, 0.75, 0.5, 0.25];
var FRACS = [0.0, 0.125, 0.25, 0.375, 0.5, 0.625, 0.75, 0.875];
for (var fi = 0; fi < FRACS.length; fi++) {
  var f = FRACS[fi];
  var share = Math.round((1 - f) * 255);   // covered share of pixel 1 (edge at 1+f)
  for (var vi = 0; vi < VALS.length; vi++) {
    for (var ai = 0; ai < ALPHAS.length; ai++) {
      var v = VALS[vi], a = ALPHAS[ai];
      var x = mk().getContext('2d');
      x.fillStyle = GROUND; x.fillRect(0, 0, 4, 4);
      x.fillStyle = 'rgba(' + v + ',' + v + ',' + v + ',' + a + ')';
      // Left edge at 1+f, right edge well past the canvas: only the left boundary
      // is partial. Height is 4 (full rows), so the pixel read is (1,1).
      x.fillRect(1 + f, 0, 10, 4);
      OUT('cov=' + share + ' f=' + f + ' src=' + v + ' a=' + a + ' => ' + px(x, 1, 1) + '   |inner ' + px(x, 2, 1));
    }
  }
}
OUT('the end => reached');
