function OUT(s) { console.log(s); }
function mk(w, h) { var c = document.createElement('canvas'); c.width = w || 8; c.height = h || 8; return c; }
function px(x, X, Y) { var d = x.getImageData(X, Y, 1, 1).data; return [d[0], d[1], d[2], d[3]].join(','); }
function ask(q, f) { var a; try { a = f(); } catch (e) { a = 'threw ' + e.name; } OUT(q + ' => ' + a); }
function fillAll(x, col) { x.fillStyle = col; x.fillRect(0, 0, 8, 8); }
var U3 = ['255, 0, 0', '0, 128, 255', '200, 100, 50'], UA = [0.1, 0.25, 0.5, 0.75, 1];
var O3 = ['0, 0, 255', '17, 34, 51', '255, 255, 255'], OA = [0.1, 0.2, 0.4, 0.5, 0.6, 0.9];
var i, j, k, l, m;
// A: one translucent colour over another
for (i = 0; i < U3.length; i++) for (j = 0; j < UA.length; j++) for (k = 0; k < O3.length; k++) for (l = 0; l < OA.length; l++) (function (u, o) {
  ask('A two ' + o + ' over ' + u, function () { var x = mk().getContext('2d'); fillAll(x, u); fillAll(x, o); return px(x, 1, 1); });
})('rgba(' + U3[i] + ', ' + UA[j] + ')', 'rgba(' + O3[k] + ', ' + OA[l] + ')');
// B: globalAlpha
var BU = ['', 'rgba(255, 0, 0, 0.5)', 'rgb(255, 255, 255)', 'rgba(0, 128, 255, 0.25)'];
var BO = ['rgb(200, 100, 50)', 'rgb(1, 2, 3)', 'rgb(255, 255, 255)', 'rgba(17, 34, 51, 0.75)', 'rgb(50, 50, 50)', 'rgba(0, 255, 0, 0.5)'];
var GA = [0.1, 0.25, 0.3, 0.5, 0.75, 0.9, 0.99];
for (i = 0; i < BU.length; i++) for (j = 0; j < BO.length; j++) for (k = 0; k < GA.length; k++) (function (u, o, g) {
  ask('B globalAlpha ' + g + ' ' + o + ' over ' + (u || 'nothing'), function () { var x = mk().getContext('2d'); if (u) fillAll(x, u); x.globalAlpha = g; fillAll(x, o); return px(x, 1, 1); });
})(BU[i], BO[j], GA[k]);
// C: three layers, and one layer many times
var T = [['rgba(255, 0, 0, 0.1)', 'rgba(0, 255, 0, 0.1)', 'rgba(0, 0, 255, 0.1)'], ['rgba(255, 0, 0, 0.5)', 'rgba(0, 255, 0, 0.5)', 'rgba(0, 0, 255, 0.5)'], ['rgba(200, 100, 50, 0.3)', 'rgba(17, 34, 51, 0.6)', 'rgba(255, 255, 255, 0.2)'], ['rgb(255, 255, 255)', 'rgba(0, 0, 0, 0.5)', 'rgba(255, 0, 0, 0.25)'], ['rgba(1, 2, 3, 0.9)', 'rgba(250, 251, 252, 0.05)', 'rgba(128, 128, 128, 0.5)']];
for (i = 0; i < T.length; i++) (function (t) {
  ask('C three ' + t.join(' then '), function () { var x = mk().getContext('2d'); fillAll(x, t[0]); fillAll(x, t[1]); fillAll(x, t[2]); return px(x, 1, 1); });
  ask('C three backwards ' + t.join(' then '), function () { var x = mk().getContext('2d'); fillAll(x, t[2]); fillAll(x, t[1]); fillAll(x, t[0]); return px(x, 1, 1); });
})(T[i]);
var R = ['rgba(255, 0, 0, 0.1)', 'rgba(200, 100, 50, 0.05)', 'rgba(17, 34, 51, 0.3)', 'rgba(255, 255, 255, 0.02)'], RN = [2, 3, 5, 10, 20];
for (i = 0; i < R.length; i++) for (j = 0; j < RN.length; j++) (function (c, n) {
  ask('C ' + n + ' times ' + c, function () { var x = mk().getContext('2d'); for (var q = 0; q < n; q++) fillAll(x, c); return px(x, 1, 1); });
})(R[i], RN[j]);
// D: a pixel that is covered in part
var DC = ['rgb(200, 100, 50)', 'rgba(17, 34, 51, 0.75)', 'rgba(0, 0, 255, 0.5)'], DU = ['', 'rgba(200, 100, 50, 0.5)', 'rgb(255, 255, 255)'];
var OFF = [0.5, 0.25, 0.75];
for (i = 0; i < DC.length; i++) for (j = 0; j < DU.length; j++) for (k = 0; k < OFF.length; k++) (function (c, u, o) {
  var x; function draw() { x = mk().getContext('2d'); if (u) fillAll(x, u); x.fillStyle = c; x.fillRect(o, o, 4, 4); }
  ask('D rect at ' + o + ' ' + c + ' over ' + (u || 'nothing') + ' corner', function () { draw(); return px(x, 0, 0); });
  ask('D rect at ' + o + ' ' + c + ' over ' + (u || 'nothing') + ' edge', function () { draw(); return px(x, 2, 0); });
  ask('D rect at ' + o + ' ' + c + ' over ' + (u || 'nothing') + ' inside', function () { draw(); return px(x, 2, 2); });
  ask('D rect at ' + o + ' ' + c + ' over ' + (u || 'nothing') + ' far edge', function () { draw(); return px(x, 4, 2); });
})(DC[i], DU[j], OFF[k]);
for (i = 0; i < DC.length; i++) for (j = 0; j < DU.length; j++) (function (c, u) {
  var x; function tri() { x = mk().getContext('2d'); if (u) fillAll(x, u); x.fillStyle = c; x.beginPath(); x.moveTo(0, 0); x.lineTo(8, 0); x.lineTo(0, 8); x.closePath(); x.fill(); }
  var P = [[3, 4], [4, 3], [3, 3], [4, 4], [0, 7], [1, 1]];
  for (var q = 0; q < P.length; q++) (function (p) { ask('D triangle ' + c + ' over ' + (u || 'nothing') + ' at ' + p, function () { tri(); return px(x, p[0], p[1]); }); })(P[q]);
  function arc() { x = mk().getContext('2d'); if (u) fillAll(x, u); x.fillStyle = c; x.beginPath(); x.arc(4, 4, 3, 0, 2 * Math.PI); x.fill(); }
  var Q = [[4, 4], [1, 4], [4, 1], [2, 2], [6, 4], [5, 6]];
  for (q = 0; q < Q.length; q++) (function (p) { ask('D arc ' + c + ' over ' + (u || 'nothing') + ' at ' + p, function () { arc(); return px(x, p[0], p[1]); }); })(Q[q]);
  function line(w) { x = mk().getContext('2d'); if (u) fillAll(x, u); x.strokeStyle = c; x.lineWidth = w; x.beginPath(); x.moveTo(0, 4); x.lineTo(8, 4); x.stroke(); }
  var W = [1, 1.5, 2, 3];
  for (q = 0; q < W.length; q++) (function (w) {
    ask('D line ' + w + ' wide ' + c + ' over ' + (u || 'nothing') + ' at 3,3', function () { line(w); return px(x, 3, 3); });
    ask('D line ' + w + ' wide ' + c + ' over ' + (u || 'nothing') + ' at 3,2', function () { line(w); return px(x, 3, 2); });
  })(W[q]);
  function clipped(kind) { x = mk().getContext('2d'); if (u) fillAll(x, u); x.beginPath(); if (kind == 'rect') x.rect(0.5, 0.5, 4, 4); else if (kind == 'triangle') { x.moveTo(0, 0); x.lineTo(8, 0); x.lineTo(0, 8); x.closePath(); } else x.arc(4, 4, 3, 0, 2 * Math.PI); x.clip(); x.fillStyle = c; x.fillRect(0, 0, 8, 8); }
  var CK = [['rect', 0, 0], ['rect', 2, 0], ['rect', 2, 2], ['triangle', 3, 4], ['triangle', 4, 3], ['triangle', 2, 2], ['arc', 1, 4], ['arc', 2, 2], ['arc', 4, 4]];
  for (q = 0; q < CK.length; q++) (function (ck) { ask('D clip ' + ck[0] + ' ' + c + ' over ' + (u || 'nothing') + ' at ' + ck[1] + ',' + ck[2], function () { clipped(ck[0]); return px(x, ck[1], ck[2]); }); })(CK[q]);
  var G2 = [0.5, 0.75];
  for (q = 0; q < G2.length; q++) (function (g) {
    ask('D globalAlpha ' + g + ' rect at 0.5 ' + c + ' over ' + (u || 'nothing') + ' edge', function () { x = mk().getContext('2d'); if (u) fillAll(x, u); x.globalAlpha = g; x.fillStyle = c; x.fillRect(0.5, 0.5, 4, 4); return px(x, 2, 0); });
    ask('D globalAlpha ' + g + ' rect at 0.5 ' + c + ' over ' + (u || 'nothing') + ' inside', function () { x = mk().getContext('2d'); if (u) fillAll(x, u); x.globalAlpha = g; x.fillStyle = c; x.fillRect(0.5, 0.5, 4, 4); return px(x, 2, 2); });
    ask('D globalAlpha ' + g + ' triangle ' + c + ' over ' + (u || 'nothing') + ' at 3,4', function () { x = mk().getContext('2d'); if (u) fillAll(x, u); x.globalAlpha = g; x.fillStyle = c; x.beginPath(); x.moveTo(0, 0); x.lineTo(8, 0); x.lineTo(0, 8); x.closePath(); x.fill(); return px(x, 3, 4); });
  })(G2[q]);
  ask('D strokeRect ' + c + ' over ' + (u || 'nothing') + ' at 1,1', function () { x = mk().getContext('2d'); if (u) fillAll(x, u); x.strokeStyle = c; x.strokeRect(1, 1, 5, 5); return px(x, 1, 1); });
  ask('D strokeRect ' + c + ' over ' + (u || 'nothing') + ' at 0,3', function () { x = mk().getContext('2d'); if (u) fillAll(x, u); x.strokeStyle = c; x.strokeRect(1, 1, 5, 5); return px(x, 0, 3); });
  ask('D strokeRect at half ' + c + ' over ' + (u || 'nothing') + ' at 1,3', function () { x = mk().getContext('2d'); if (u) fillAll(x, u); x.strokeStyle = c; x.strokeRect(1.5, 1.5, 5, 5); return px(x, 1, 3); });
})(DC[i], DU[j]);
// E: the sixteen composite operations
var OPS = ['source-over', 'source-in', 'source-out', 'source-atop', 'destination-over', 'destination-in', 'destination-out', 'destination-atop', 'lighter', 'copy', 'xor', 'multiply', 'screen', 'overlay', 'darken', 'lighten'];
var EP = [['rgba(255, 0, 0, 0.5)', 'rgba(0, 0, 255, 0.5)'], ['rgb(200, 100, 50)', 'rgba(17, 34, 51, 0.75)'], ['rgba(0, 128, 255, 0.25)', 'rgb(255, 255, 255)']];
for (i = 0; i < OPS.length; i++) for (j = 0; j < EP.length; j++) (function (op, p) {
  ask('E ' + op + ' ' + p[1] + ' on ' + p[0], function () { var x = mk().getContext('2d'); fillAll(x, p[0]); x.globalCompositeOperation = op; fillAll(x, p[1]); return x.globalCompositeOperation + ' ' + px(x, 1, 1); });
})(OPS[i], EP[j]);
// F: an image, image data, a gradient, a shadow, clearing
var FS = ['rgba(255, 0, 0, 0.5)', 'rgb(200, 100, 50)', 'rgba(17, 34, 51, 0.3)'], FG = [1, 0.5, 0.3];
for (i = 0; i < FS.length; i++) for (j = 0; j < FG.length; j++) for (k = 0; k < 2; k++) (function (s, g, u) {
  ask('F drawImage of a canvas of ' + s + ' at globalAlpha ' + g + ' over ' + (u || 'nothing'), function () { var a = mk(), xa = a.getContext('2d'); fillAll(xa, s); var x = mk().getContext('2d'); if (u) fillAll(x, u); x.globalAlpha = g; x.drawImage(a, 0, 0); return px(x, 1, 1); });
  ask('F drawImage scaled of a canvas of ' + s + ' at globalAlpha ' + g + ' over ' + (u || 'nothing'), function () { var a = mk(2, 2), xa = a.getContext('2d'); fillAll(xa, s); var x = mk().getContext('2d'); if (u) fillAll(x, u); x.globalAlpha = g; x.drawImage(a, 0, 0, 8, 8); return px(x, 3, 3); });
})(FS[i], FG[j], k ? 'rgba(0, 128, 255, 0.5)' : '');
var PD = [[255, 0, 0, 128], [200, 100, 50, 26], [17, 34, 51, 191], [1, 2, 3, 1], [255, 255, 255, 254], [100, 150, 200, 3], [9, 99, 199, 77], [250, 5, 128, 200]];
for (i = 0; i < PD.length; i++) (function (p) {
  ask('F putImageData ' + p + ' read back', function () { var x = mk().getContext('2d'); var d = x.createImageData(1, 1); for (var q = 0; q < 4; q++) d.data[q] = p[q]; x.putImageData(d, 1, 1); return px(x, 1, 1); });
  ask('F putImageData ' + p + ' over rgb(255, 255, 255)', function () { var x = mk().getContext('2d'); fillAll(x, 'rgb(255, 255, 255)'); var d = x.createImageData(1, 1); for (var q = 0; q < 4; q++) d.data[q] = p[q]; x.putImageData(d, 1, 1); return px(x, 1, 1); });
  ask('F putImageData ' + p + ' then rgba(0, 0, 255, 0.5)', function () { var x = mk().getContext('2d'); var d = x.createImageData(1, 1); for (var q = 0; q < 4; q++) d.data[q] = p[q]; x.putImageData(d, 1, 1); fillAll(x, 'rgba(0, 0, 255, 0.5)'); return px(x, 1, 1); });
  ask('F fill rgba(' + p[0] + ', ' + p[1] + ', ' + p[2] + ', ' + (p[3] / 255) + ') read back', function () { var x = mk().getContext('2d'); fillAll(x, 'rgba(' + p[0] + ', ' + p[1] + ', ' + p[2] + ', ' + (p[3] / 255) + ')'); return px(x, 1, 1); });
})(PD[i]);
var GU = ['', 'rgba(200, 100, 50, 0.5)', 'rgb(255, 255, 255)'];
for (i = 0; i < GU.length; i++) (function (u) {
  function grad() { var x = mk().getContext('2d'); if (u) fillAll(x, u); var g = x.createLinearGradient(0, 0, 8, 0); g.addColorStop(0, 'rgba(255, 0, 0, 1)'); g.addColorStop(1, 'rgba(0, 0, 255, 0)'); x.fillStyle = g; x.fillRect(0, 0, 8, 8); return x; }
  for (var q = 0; q < 8; q += 2) (function (X) { ask('F gradient over ' + (u || 'nothing') + ' at ' + X, function () { return px(grad(), X, 1); }); })(q);
  ask('F shadow of rgb(0, 0, 0) at 0.5 beside a fill over ' + (u || 'nothing'), function () { var x = mk().getContext('2d'); if (u) fillAll(x, u); x.shadowColor = 'rgba(0, 0, 0, 0.5)'; x.shadowOffsetX = 4; x.fillStyle = 'rgb(200, 100, 50)'; x.fillRect(0, 0, 3, 8); return px(x, 5, 2) + ' and ' + px(x, 1, 2); });
  ask('F clearRect then rgba(17, 34, 51, 0.75) over ' + (u || 'nothing'), function () { var x = mk().getContext('2d'); if (u) fillAll(x, u); x.clearRect(0, 0, 4, 8); fillAll(x, 'rgba(17, 34, 51, 0.75)'); return px(x, 1, 1) + ' and ' + px(x, 6, 1); });
  ask('F clearRect at a half over ' + (u || 'nothing'), function () { var x = mk().getContext('2d'); if (u) fillAll(x, u); x.clearRect(0.5, 0.5, 4, 4); return px(x, 0, 0) + ' and ' + px(x, 2, 2); });
  ask('F fillText keeps the rest over ' + (u || 'nothing'), function () { var x = mk().getContext('2d'); if (u) fillAll(x, u); x.fillStyle = 'rgba(0, 0, 255, 0.5)'; x.fillText('', 0, 0); return px(x, 7, 7); });
  ask('F save, globalAlpha, restore over ' + (u || 'nothing'), function () { var x = mk().getContext('2d'); if (u) fillAll(x, u); x.save(); x.globalAlpha = 0.5; x.restore(); x.fillStyle = 'rgba(17, 34, 51, 0.75)'; x.fillRect(0, 0, 8, 8); return x.globalAlpha + ' ' + px(x, 1, 1); });
  ask('F scaled by a half, a rect of 3 over ' + (u || 'nothing'), function () { var x = mk().getContext('2d'); if (u) fillAll(x, u); x.scale(0.5, 0.5); x.fillStyle = 'rgba(17, 34, 51, 0.75)'; x.fillRect(0, 0, 3, 3); return px(x, 1, 1) + ' and ' + px(x, 0, 0); });
  ask('F rotated square over ' + (u || 'nothing'), function () { var x = mk().getContext('2d'); if (u) fillAll(x, u); x.translate(4, 4); x.rotate(Math.PI / 4); x.fillStyle = 'rgba(0, 0, 255, 0.5)'; x.fillRect(-2, -2, 4, 4); return px(x, 4, 4) + ' and ' + px(x, 4, 1) + ' and ' + px(x, 2, 2); });
})(GU[i]);
// G: colours on a white page: what a person sees
var WA = [0.05, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 0.95];
var WC = ['255, 0, 0', '0, 0, 0', '200, 100, 50', '17, 34, 51', '0, 128, 255'];
for (i = 0; i < WC.length; i++) for (j = 0; j < WA.length; j++) (function (c) {
  ask('G ' + c + ' over opaque white', function () { var x = mk().getContext('2d'); fillAll(x, 'rgb(255, 255, 255)'); fillAll(x, c); return px(x, 1, 1); });
  ask('G ' + c + ' on a clear canvas', function () { var x = mk().getContext('2d'); fillAll(x, c); return px(x, 1, 1); });
  ask('G ' + c + ' over opaque black', function () { var x = mk().getContext('2d'); fillAll(x, 'rgb(0, 0, 0)'); fillAll(x, c); return px(x, 1, 1); });
})('rgba(' + WC[i] + ', ' + WA[j] + ')');
