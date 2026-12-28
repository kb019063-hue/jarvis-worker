function OUT(s) { console.log(s); }
var ys = [1800, 1950, 1970, 2000, 2026];
var names = [];
for (var i = 0; i < ys.length; i++) {
  for (var m = 0; m < 2; m++) {
    var d = new Date(Date.UTC(ys[i], m ? 6 : 1, 1));
    var s = d.toString();
    var p = s.indexOf("(");
    names.push(ys[i] + (m ? "j" : "h") + "=" + (p >= 0 ? s.slice(p + 1, s.length - 1) : "?"));
  }
}
OUT("name " + names.join(" "));
