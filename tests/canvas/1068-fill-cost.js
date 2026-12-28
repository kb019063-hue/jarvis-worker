function OUT(s) { console.log(s); }
function C(w, h) { var c = document.createElement("canvas"); c.width = w; c.height = h; return c.getContext("2d"); }
var src = C(4, 4); for (var j = 0; j < 4; j++) for (var i = 0; i < 4; i++) { src.fillStyle = "rgb(" + (40 + 60 * i) + "," + (40 + 60 * j) + ",100)"; src.fillRect(i, j, 1, 1); }
var big = C(64, 64); for (var j = 0; j < 64; j += 8) for (var i = 0; i < 64; i += 8) { big.fillStyle = "rgb(" + (i * 3) + "," + (j * 3) + ",100)"; big.fillRect(i, j, 8, 8); }
function T(label, f) { var t = Date.now(), r = f(); OUT("t1068 " + label + " => " + r + " in " + (Date.now() - t) + " ms"); }
[200, 400, 800].forEach(function (n) {
  var x = C(n, n), p = x.createPattern(src.canvas, "repeat"), q = x.createPattern(big.canvas, "repeat");
  T(n + " squared, nearest, no transform, 10 fills", function () { x.setTransform(1, 0, 0, 1, 0, 0); x.imageSmoothingEnabled = false; x.fillStyle = p; for (var k = 0; k < 10; k++) x.fillRect(0, 0, n, n); return x.getImageData(n - 1, n - 1, 1, 1).data[0]; });
  T(n + " squared, nearest, the context scaled by 3, 10 fills", function () { x.setTransform(3, 0, 0, 3, 0.5, 0); x.imageSmoothingEnabled = false; x.fillStyle = p; for (var k = 0; k < 10; k++) x.fillRect(0, 0, n, n); return x.getImageData(n - 1, n - 1, 1, 1).data[0]; });
  T(n + " squared, nearest, the context sheared, 10 fills", function () { x.setTransform(1, 0, 1, 1, 0, 0); x.imageSmoothingEnabled = false; x.fillStyle = p; for (var k = 0; k < 10; k++) x.fillRect(-n, 0, 2 * n, n); return x.getImageData(n - 1, n - 1, 1, 1).data[0]; });
  T(n + " squared, nearest, a tile of 64, 10 fills", function () { x.setTransform(1, 0, 0, 1, 0, 0); x.imageSmoothingEnabled = false; x.fillStyle = q; for (var k = 0; k < 10; k++) x.fillRect(0, 0, n, n); return x.getImageData(n - 1, n - 1, 1, 1).data[0]; });
  T(n + " squared, smoothed, the context scaled by 3, 10 fills", function () { x.setTransform(3, 0, 0, 3, 0.5, 0); x.imageSmoothingEnabled = true; x.fillStyle = q; for (var k = 0; k < 10; k++) x.fillRect(0, 0, n, n); return x.getImageData(n - 1, n - 1, 1, 1).data[3]; });
  T(n + " squared, a plain colour, 10 fills", function () { x.setTransform(1, 0, 0, 1, 0, 0); x.fillStyle = "#123456"; for (var k = 0; k < 10; k++) x.fillRect(0, 0, n, n); return x.getImageData(n - 1, n - 1, 1, 1).data[0]; });
});
T("20000 patterns made", function () { var x = C(8, 8), k = 0; for (var i = 0; i < 20000; i++) { if (x.createPattern(src.canvas, "repeat")) k++; } return k; });
