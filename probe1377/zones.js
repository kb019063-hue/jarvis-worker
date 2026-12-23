function OUT(s) { console.log(s); }
var ys = [1800, 1850, 1880, 1900, 1912, 1930, 1950, 1965, 1970, 1980, 1990, 2000, 2010, 2020, 2026];
var offs = [], gmts = [], names = [];
for (var i = 0; i < ys.length; i++) {
  for (var m = 0; m < 2; m++) {
    var d = new Date(Date.UTC(ys[i], m ? 6 : 1, 1));
    offs.push(ys[i] + (m ? "j" : "h") + "=" + d.getTimezoneOffset());
    var s = d.toString();
    if (m === 0) {
      var g = s.match(/GMT[+-][0-9]+/);
      gmts.push(ys[i] + "=" + (g ? g[0] : "?"));
      var p = s.indexOf("(");
      names.push(ys[i] + "=" + (p >= 0 ? s.slice(p + 1, s.length - 1) : s.slice(s.lastIndexOf(" "))));
    }
  }
}
OUT("off " + offs.join(" "));
OUT("gmt " + gmts.join(" "));
OUT("name " + names.join(" "));
