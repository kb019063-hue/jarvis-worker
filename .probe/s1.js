function OUT(s) { console.log(s); }
var mk = function () { var c = document.createElement('canvas'); c.width = c.height = 4; return c; };
var _s = []; var ask = function (q, fn) { _s.push([q, fn]); };
// One fully-covered opaque-shape pixel: fillStyle rgba(17,34,51,a) as a fillRect
// over a ground rgba(200,100,50,ga). Alpha and colour both vary; the shape
// covers the pixel exactly, so coverage plays no part.
var AS = [0.1, 0.2, 0.25, 0.4, 0.5, 0.6, 0.75, 0.8, 0.9, 1.0];
var AG = [0.1, 0.25, 0.5, 0.75, 1.0];
for (var i = 0; i < AS.length; i++) for (var j = 0; j < AG.length; j++) (function (sa, ga) {
  ask('S a=' + sa + ' g=' + ga, function () {
    var x = mk().getContext('2d');
    x.fillStyle = 'rgba(200, 100, 50, ' + ga + ')'; x.fillRect(0, 0, 4, 4);
    x.fillStyle = 'rgba(17, 34, 51, ' + sa + ')'; x.fillRect(0, 0, 4, 4);
    var d = x.getImageData(1, 1, 1, 1).data;
    return [d[0], d[1], d[2], d[3]].join(',');
  });
})(AS[i], AG[j]);
// The same with the ground on a clear canvas (no ground at all).
for (var i = 0; i < AS.length; i++) (function (sa) {
  ask('S a=' + sa + ' g=none', function () {
    var x = mk().getContext('2d');
    x.fillStyle = 'rgba(17, 34, 51, ' + sa + ')'; x.fillRect(0, 0, 4, 4);
    var d = x.getImageData(1, 1, 1, 1).data;
    return [d[0], d[1], d[2], d[3]].join(',');
  });
})(AS[i]);
for (var q = 0; q < _s.length; q++) OUT(_s[q][0] + ' => ' + _s[q][1]());
