function OUT(s) { console.log(s); }
function r(x) { return Math.round(x * 10) / 10; }
// Phase 1350 trial: the language a run is written in selects its language
// system. The fixture font (in lang.html) gives `sr` the `SRB ` record's
// `locl` form of б (be 500 -> belocl 900 font units) and `und`/`ru`/`mk`/
// `zz` the `defaultLangSys` form; the run бгдпт is 3100 units without the
// record and 3300 with it — 62.0px vs 66.0px at 20px/1000upem. Every case
// is that choice through the tree: inherited, overridden, stopped by an
// empty attribute, or answered per table (GPOS has no SRB record, so the
// kern under dflt survives both).
var C = [
  ['a single run with no lang (the font loaded)', '<p><span id="t">\u0431</span></p>'],
  ['a run with no lang', '<p><span id="t">\u0431\u0433\u0434\u043f\u0442</span></p>'],
  ['a run under lang=ru', "<p lang='ru'><span id='t'>\u0431\u0433\u0434\u043f\u0442</span></p>"],
  ['a run under lang=sr', "<p lang='sr'><span id='t'>\u0431\u0433\u0434\u043f\u0442</span></p>"],
  ['a run under lang=sr-Latn', "<p lang='sr-Latn'><span id='t'>\u0431\u0433\u0434\u043f\u0442</span></p>"],
  ['a run under lang=zz', "<p lang='zz'><span id='t'>\u0431\u0433\u0434\u043f\u0442</span></p>"],
  ['a run under lang=mk', "<p lang='mk'><span id='t'>\u0431\u0433\u0434\u043f\u0442</span></p>"],
  ['a run under lang=sr on the paragraph', "<p lang='sr'><span id='t'>\u0431\u0433\u0434\u043f\u0442</span></p>"],
  ['a span with lang=sr under a paragraph with lang=ru', "<p lang='ru'><span id='t' lang='sr'>\u0431\u0433\u0434\u043f\u0442</span></p>"],
  ['a span with empty lang under a paragraph with lang=sr', "<p lang='sr'><span id='t' lang=''>\u0431\u0433\u0434\u043f\u0442</span></p>"],
  ['a span with xml:lang=ru under a paragraph with lang=sr', "<p lang='sr'><span id='t' xml:lang='ru'>\u0431\u0433\u0434\u043f\u0442</span></p>"],
  ['a span with lang=sr under a div with lang=ru under body with lang=mk', "<div lang='ru'><p lang='mk'><span id='t' lang='sr'>\u0431\u0433\u0434\u043f\u0442</span></p></div>"]
];
for (var i = 0; i < C.length; i++) {
  document.body.innerHTML = C[i][1];
  var t = document.getElementById('t');
  var L = 'lang, ' + C[i][0] + ' | ';
  OUT(L + "the run's width rounded to a tenth => " + r(t.getBoundingClientRect().width));
  OUT(L + 'the rects of the run => ' + t.getClientRects().length);
}
OUT('lang the end => reached');
