function OUT(s) { console.log(s); }
var mk = function () { var c = document.createElement('canvas'); c.width = c.height = 2; return c; };
var _s = []; var ask = function (q, fn) { _s.push([q, fn]); };
// sweep the source alpha byte over every value, over three grounds, opaque ground
var GROUNDS = ['rgb(255,0,0)', 'rgb(0,0,255)', 'rgb(200,100,50)'];
for (var a = 1; a <= 255; a++) for (var k = 0; k < 3; k++) (function (a, un) {
  ask('U a=' + a + ' ' + un, function () {
    var x = mk().getContext('2d');
    x.fillStyle = un; x.fillRect(0, 0, 2, 2);
    x.fillStyle = 'rgba(17, 34, 51, ' + (a / 255) + ')';
    x.fillRect(0, 0, 2, 2);
    var d = x.getImageData(0, 0, 1, 1).data;
    return [d[0], d[1], d[2], d[3]].join(',');
  });
})(a, GROUNDS[k]);
for (var q = 0; q < _s.length; q++) OUT(_s[q][0] + ' => ' + _s[q][1]());
