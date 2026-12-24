function OUT(s) { console.log(s); }
var ys = [1800, 1850, 1880, 1900, 1912, 1930, 1950, 1965, 1970, 1980, 1990, 2000, 2010, 2020, 2026];
var names = [];
for (var i = 0; i < ys.length; i++) {
  for (var m = 0; m < 2; m++) {
    var d = new Date(Date.UTC(ys[i], m ? 6 : 1, 15));
    var s = d.toString();
    var p = s.indexOf("(");
    names.push(ys[i] + (m ? "j" : "h") + "=" + (p >= 0 ? s.slice(p + 1, s.length - 1) : "?"));
  }
}
OUT("name " + names.join(" "));
