function OUT(s) { console.log(s); }
var keys = ['a','b','c','d','e','f','g','h','i','j','k','m1','m2','m3','m4','m5','m6'];
for (var n = 0; n < keys.length; n++) {
  var k = keys[n], d = document.getElementById('d' + k), a = document.getElementById('a' + k);
  var im = document.getElementById('i' + k) || document.getElementById('im' + k.slice(1));
  var r = d.getBoundingClientRect(), ar = a.getBoundingClientRect();
  OUT(k + ' h=' + r.height + ' next=' + ar.top + ' img=' + (im ? im.getBoundingClientRect().top : 'none'));
}
