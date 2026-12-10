function OUT(s) { console.log(s); }
var mk = function (w,hh) { var c = document.createElement('canvas'); c.width = w; c.height = hh; return c; };
var _s = []; var ask = function (q, fn) { _s.push([q, fn]); };
// A **byte-exact** premultiplied destination: every channel a multiple of the
// alpha so `p*255/a` is a whole number, and the composite lands on a .5.
// Source rgba(17,34,51,a) over rgba(200,100,50,ga) on a clear canvas:
//   store = 17*sa + P*(1-sa)   with P = 200*ga the ground's own premultiplied red
// asked only where the final unpremultiply is an exact .5.
for (var ga = 1; ga <= 255; ga++) for (var gc = 1; gc <= 255; gc++) {
  var P = (gc * ga + 127) / 255;             // what the store holds for the ground
  if (P !== Math.round(P)) continue;
}
// Simpler and exact: paint the ground with **alpha 255** so its premultiplied
// channels are its own bytes, then composite rgba(17,34,51,a) with globalAlpha g.
var AS = [51, 64, 77, 102, 128, 153, 179, 204, 230];
var GS = [0.5, 0.6, 0.75, 0.8, 0.9, 1.0];
var GROUNDS = ['rgb(255,0,0)', 'rgb(0,255,0)', 'rgb(0,0,255)', 'rgb(200,100,50)'];
for (var i = 0; i < AS.length; i++) for (var j = 0; j < GS.length; j++) for (var k = 0; k < GROUNDS.length; k++) (function (a, g, un) {
  ask('T a=' + a + ' g=' + g + ' ' + un, function () {
    var x = mk(2, 2).getContext('2d');
    x.fillStyle = un; x.fillRect(0, 0, 2, 2);
    x.globalAlpha = g;
    x.fillStyle = 'rgba(17, 34, 51, ' + (a / 255) + ')';
    x.fillRect(0, 0, 2, 2);
    var d = x.getImageData(0, 0, 1, 1).data;
    return [d[0], d[1], d[2], d[3]].join(',');
  });
})(AS[i], GS[j], GROUNDS[k]);
for (var q = 0; q < _s.length; q++) OUT(_s[q][0] + ' => ' + _s[q][1]());
