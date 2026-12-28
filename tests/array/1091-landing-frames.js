function OUT(s) { console.log(s); }
function T(label, f) { var t = Date.now(), r; try { r = f(); } catch (e) { r = "threw " + e.name; } OUT("f1091 " + label + " => " + r + " in " + (Date.now() - t) + " ms"); }
var frames = [];
[0, 50].forEach(function (nf) {
  while (frames.length < nf) { var f = document.createElement("iframe"); document.body.appendChild(f); frames.push(f); }
  var tag = nf + " frames alive: ";
  T(tag + "200,000 arrays of sixteen, none kept", function () { var n = 0; for (var i = 0; i < 200000; i++) { var t = [i, i, i, i, i, i, i, i, i, i, i, i, i, i, i, i]; n += t[5] & 1; } return n; });
  T(tag + "one array pushed to 500,000", function () { var a = []; for (var i = 0; i < 500000; i++) a.push(i); return a.length; });
  T(tag + "100,000 arrays of three, all kept", function () { var a = []; for (var i = 0; i < 100000; i++) a.push([i, i + 1, i + 2]); return a.length; });
  T(tag + "map and filter of 100,000, three times", function () { var a = []; for (var i = 0; i < 100000; i++) a.push(i); var n = 0; for (var k = 0; k < 3; k++) n += a.map(function (v) { return v + 1; }).filter(function (v) { return v & 1; }).length; return n; });
  T(tag + "20,000 splits of a short string", function () { var n = 0; for (var i = 0; i < 20000; i++) n += "a b c d e f g h".split(" ").length; return n; });
  T(tag + "querySelectorAll listed into an array 2,000 times", function () { var n = 0; for (var i = 0; i < 2000; i++) n += Array.from(document.querySelectorAll("iframe")).length; return n; });
});
OUT("f1091 the end => reached");
