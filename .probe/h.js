function OUT(s) { console.log(s); }
var mk = function () { var c = document.createElement('canvas'); c.width = c.height = 8; return c; };
var px = function (x, X, Y) { var d = x.getImageData(X, Y, 1, 1).data; return [d[0], d[1], d[2], d[3]].join(','); };
var fillAll = function (x, u) { x.fillStyle = u; x.fillRect(0, 0, 8, 8); };
var _saved = []; var ask = function (q, fn) { _saved.push([q, fn]); };
var HC = ['rgba(17, 34, 51, 0.75)', 'rgba(0, 0, 255, 0.5)', 'rgba(200, 100, 50, 0.5)', 'rgb(200, 100, 50)', 'rgba(255, 0, 0, 0.25)', 'rgba(0, 128, 255, 0.9)'];
var HU = [null, 'rgba(200, 100, 50, 0.5)', 'rgb(255, 255, 255)', 'rgba(0, 0, 255, 0.25)'];
var HS = [
  ['triangle 0,0 8,0 0,8', function (x) { x.beginPath(); x.moveTo(0, 0); x.lineTo(8, 0); x.lineTo(0, 8); x.closePath(); x.fill(); }, [[3, 4], [4, 3], [0, 7], [1, 1], [5, 2]]],
  ['triangle 8,8 0,8 8,0', function (x) { x.beginPath(); x.moveTo(8, 8); x.lineTo(0, 8); x.lineTo(8, 0); x.closePath(); x.fill(); }, [[3, 4], [4, 3], [7, 0], [6, 6]]],
  ['triangle 1,1 7,2 3,7', function (x) { x.beginPath(); x.moveTo(1, 1); x.lineTo(7, 2); x.lineTo(3, 7); x.closePath(); x.fill(); }, [[1, 1], [3, 3], [5, 2], [3, 6], [2, 4], [5, 4]]],
  ['circle r3 at 4,4', function (x) { x.beginPath(); x.arc(4, 4, 3, 0, Math.PI * 2); x.fill(); }, [[4, 4], [1, 4], [4, 1], [2, 2], [6, 6], [1, 3]]],
  ['line 1.5 wide 0,0 to 8,8', function (x) { x.lineWidth = 1.5; x.beginPath(); x.moveTo(0, 0); x.lineTo(8, 8); x.stroke(); }, [[3, 3], [3, 4], [4, 3], [2, 4]]],
  ['line 1 wide 0,4 to 8,4', function (x) { x.lineWidth = 1; x.beginPath(); x.moveTo(0, 4); x.lineTo(8, 4); x.stroke(); }, [[3, 3], [3, 4], [3, 5]]],
  ['line 2.5 wide 1,7 to 7,1', function (x) { x.lineWidth = 2.5; x.beginPath(); x.moveTo(1, 7); x.lineTo(7, 1); x.stroke(); }, [[4, 4], [3, 3], [5, 5], [2, 5], [6, 1]]],
  ['rect 1.25,1.25 4.5 by 4.5 as a path', function (x) { x.beginPath(); x.rect(1.25, 1.25, 4.5, 4.5); x.fill(); }, [[1, 1], [3, 3], [5, 5], [1, 3], [5, 1]]],
  ['quadratic 0,8 4,-4 8,8', function (x) { x.beginPath(); x.moveTo(0, 8); x.quadraticCurveTo(4, -4, 8, 8); x.closePath(); x.fill(); }, [[4, 4], [2, 4], [4, 2], [1, 6], [6, 5]]],
  ['strokeRect 1.5,1.5 5 by 5, 1 wide', function (x) { x.lineWidth = 1; x.strokeRect(1.5, 1.5, 5, 5); }, [[1, 1], [2, 2], [1, 3], [3, 3], [6, 6]]],
  ['clip triangle then fillRect', function (x) { x.beginPath(); x.moveTo(0, 0); x.lineTo(8, 0); x.lineTo(0, 8); x.closePath(); x.clip(); x.fillRect(0, 0, 8, 8); }, [[3, 4], [4, 3], [0, 7], [1, 1]]],
  ['clip circle then fillRect', function (x) { x.beginPath(); x.arc(4, 4, 3, 0, Math.PI * 2); x.clip(); x.fillRect(0, 0, 8, 8); }, [[4, 4], [1, 4], [2, 2], [6, 6]]],
  ['clip rect 0.5,0.5 4 by 4 then triangle', function (x) { x.beginPath(); x.rect(0.5, 0.5, 4, 4); x.clip(); x.beginPath(); x.moveTo(0, 0); x.lineTo(8, 0); x.lineTo(0, 8); x.closePath(); x.fill(); }, [[0, 0], [2, 2], [3, 4], [4, 3], [1, 4]]]
];
var HA = [1, 0.5, 0.75];
for (i = 0; i < HS.length; i++) for (j = 0; j < HC.length; j++) for (var hu = 0; hu < HU.length; hu++) for (var ha = 0; ha < HA.length; ha++) (function (s, c, u, a) {
  if (a !== 1 && (j > 2 || hu > 1)) return;
  for (var p = 0; p < s[2].length; p++) (function (P) {
    ask('H ' + s[0] + ' in ' + c + (a !== 1 ? ' globalAlpha ' + a : '') + ' over ' + (u || 'nothing') + ' at ' + P[0] + ',' + P[1], function () {
      var x = mk().getContext('2d'); if (u) fillAll(x, u); x.globalAlpha = a; x.fillStyle = c; x.strokeStyle = c; s[1](x); return px(x, P[0], P[1]); });
  })(s[2][p]);
})(HS[i], HC[j], HU[hu], HA[ha]);
for (var q = 0; q < _saved.length; q++) { try { OUT(_saved[q][0] + ' => ' + _saved[q][1]()); } catch (e) { OUT(_saved[q][0] + ' => ERR ' + e); } }
OUT('the end => reached');
