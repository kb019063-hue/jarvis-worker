function OUT(s) { console.log(s); }
var mk = function () { var c = document.createElement('canvas'); c.width = c.height = 8; return c; };
var px = function (x, X, Y) { var d = x.getImageData(X, Y, 1, 1).data; return [d[0], d[1], d[2], d[3]].join(','); };
var fillAll = function (x, u) { x.fillStyle = u; x.fillRect(0, 0, 8, 8); };
var _saved = []; var ask = function (q, fn) { _saved.push([q, fn]); };
// D: one translucent colour over another (the 9 December page, group D)
var DC = ['rgba(200, 100, 50, 0.5)', 'rgba(17, 34, 51, 0.75)', 'rgba(255, 0, 0, 0.25)', 'rgb(255, 255, 255)'];
var DU = [null, 'rgba(200, 100, 50, 0.5)', 'rgb(255, 255, 255)', 'rgb(0, 0, 0)', 'rgba(0, 0, 255, 0.25)'];
var DS = [
  ['fillRect 0,0 8x8', function (x) { x.fillRect(0, 0, 8, 8); }, [[3, 3], [0, 0], [7, 7]]],
  ['fillRect 0.5,0.5 4x4', function (x) { x.fillRect(0.5, 0.5, 4, 4); }, [[0, 0], [2, 2], [4, 4], [1, 1]]],
  ['triangle 0,0 8,0 0,8', function (x) { x.beginPath(); x.moveTo(0, 0); x.lineTo(8, 0); x.lineTo(0, 8); x.closePath(); x.fill(); }, [[3, 4], [4, 3], [1, 1]]],
  ['circle r3 at 4,4', function (x) { x.beginPath(); x.arc(4, 4, 3, 0, Math.PI * 2); x.fill(); }, [[4, 4], [1, 4], [2, 2]]],
  ['line 1.5 wide 0,0 to 8,8', function (x) { x.lineWidth = 1.5; x.beginPath(); x.moveTo(0, 0); x.lineTo(8, 8); x.stroke(); }, [[3, 3], [3, 4], [4, 3]]],
  ['strokeRect 1.5,1.5 5x5', function (x) { x.lineWidth = 1; x.strokeRect(1.5, 1.5, 5, 5); }, [[1, 1], [2, 2], [3, 3]]],
  ['clip tri then fillRect', function (x) { x.beginPath(); x.moveTo(0, 0); x.lineTo(8, 0); x.lineTo(0, 8); x.closePath(); x.clip(); x.fillRect(0, 0, 8, 8); }, [[3, 4], [4, 3], [1, 1]]],
  ['clip rect .5,.5 4x4 then fillRect', function (x) { x.beginPath(); x.rect(0.5, 0.5, 4, 4); x.clip(); x.fillRect(0, 0, 8, 8); }, [[0, 0], [2, 2], [1, 4]]]
];
var DA = [1, 0.5, 0.75];
for (var i = 0; i < DS.length; i++) for (var j = 0; j < DC.length; j++) for (var u = 0; u < DU.length; u++) for (var ai = 0; ai < DA.length; ai++) (function (s, c, un, a) {
  if (a !== 1 && (j > 1 || u > 1)) return;
  for (var p = 0; p < s[2].length; p++) (function (P) {
    ask('D ' + s[0] + ' in ' + c + (a !== 1 ? ' globalAlpha ' + a : '') + ' over ' + (un || 'nothing') + ' at ' + P[0] + ',' + P[1], function () {
      var x = mk().getContext('2d'); if (un) fillAll(x, un); x.globalAlpha = a; x.fillStyle = c; x.strokeStyle = c; s[1](x); return px(x, P[0], P[1]); });
  })(s[2][p]);
})(DS[i], DC[j], DU[u], DA[ai]);
for (var q = 0; q < _saved.length; q++) { try { OUT(_saved[q][0] + ' => ' + _saved[q][1]()); } catch (e) { OUT(_saved[q][0] + ' => ERR ' + e); } }
