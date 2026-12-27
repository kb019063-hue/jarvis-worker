function OUT(s) { console.log(s); }
var failures = 0;
function q(label, fn) {
  var value;
  try { value = fn(); } catch (e) { value = 'NOTCAUGHT ' + e; }
  OUT(label + ' => ' + value);
}
function attempt(x, v) {
  x.font = '20px serif';
  try { x.font = v; } catch (e) { return 'throw ' + e.name + ' :: ' + e.message + ' | ' + x.font; }
  return x.font;
}
function both(fn) {
  for (const [tag, x, C] of [['html', h, CanvasRenderingContext2D], ['off', o, OffscreenCanvasRenderingContext2D]]) {
    var p = C.prototype;
    q(tag + ' ' + fn.label, () => fn(x, p));
  }
}
function throwsMsg(f) { try { f(); return 'none'; } catch (e) { return e.name + '::' + e.message; } }

var h = document.getElementById('c').getContext('2d');
var big = document.getElementById('big').getContext('2d');
var w100 = document.getElementById('w100').getContext('2d');
var w900 = document.getElementById('w900').getContext('2d');
var o = new OffscreenCanvas(8, 8).getContext('2d');
var det = document.createElement('canvas').getContext('2d');

for (const [tag, x, C] of [['html', h, CanvasRenderingContext2D], ['off', o, OffscreenCanvasRenderingContext2D]]) {
  var p = C.prototype, desc = Object.getOwnPropertyDescriptor(p, 'font');
  q(tag + ' descriptor', () => typeof desc.get + '/' + desc.get.length + '/' + desc.get.name + '/' +
    typeof desc.set + '/' + desc.set.length + '/' + desc.set.name + '/' + desc.enumerable + '/' +
    desc.configurable + '/' + x.hasOwnProperty('font') + '/' + desc.get.hasOwnProperty('prototype'));
  q(tag + ' ctor attempt', () => {
    var a = 'none', b = 'none';
    try { new desc.get(); } catch (e) { a = e.name; }
    try { new desc.set(); } catch (e) { b = e.name; }
    return a + '/' + b;
  });
  q(tag + ' default', () => x.font);
  var other = tag === 'html' ? document.createElement('canvas').getContext('2d') : new OffscreenCanvas(8, 8).getContext('2d');
  var cross = tag === 'html' ? o : h;
  q(tag + ' shared', () => Object.getOwnPropertyDescriptor(Object.getPrototypeOf(other), 'font').get === desc.get);
  q(tag + ' distinct cross', () => Object.getOwnPropertyDescriptor(Object.getPrototypeOf(cross), 'font').get !== desc.get);
  for (const [rname, r] of [['undef', undefined], ['null', null], ['obj', {}], ['proto', p], ['create', Object.create(x)], ['cross', cross], ['canvas', x.canvas], ['num', 42], ['str', 'x'], ['boxed', new Number(1)]]) {
    q(tag + ' brand get ' + rname, () => throwsMsg(() => desc.get.call(r)));
    q(tag + ' brand set ' + rname, () => {
      var calls = 0;
      var m = throwsMsg(() => desc.set.call(r, { toString: function () { calls++; throw 1; } }));
      return m + ' calls=' + calls;
    });
  }
  q(tag + ' get ignores args', () => { x.font = '22px serif'; return desc.get.call(x, { toString: function () { throw 1; } }); });
  q(tag + ' set undefined', () => { x.font = '22px serif'; desc.set.call(x); return x.font; });
  q(tag + ' set extra args', () => { x.font = '22px serif'; desc.set.call(x, '33px serif', Symbol()); return x.font; });
}
// conversion battery against the retained sentinel
both(Object.assign(function (x) { return attempt(x, Symbol()); }, { label: 'convert symbol' }));
both(Object.assign(function (x) { return attempt(x, Object(Symbol())); }, { label: 'convert wrapped symbol' }));
both(Object.assign(function (x) { return attempt(x, { toString: function () { return Symbol(); } }); }, { label: 'convert symbol result' }));
both(Object.assign(function (x) { return attempt(x, 10n); }, { label: 'convert bigint' }));
both(Object.assign(function (x) { return attempt(x, 12); }, { label: 'convert number' }));
both(Object.assign(function (x) { return attempt(x, null); }, { label: 'convert null' }));
both(Object.assign(function (x) { return attempt(x, undefined); }, { label: 'convert undefined' }));
both(Object.assign(function (x) { return attempt(x, true); }, { label: 'convert true' }));
both(Object.assign(function (x) { return attempt(x, { toString: function () { return '22px serif'; } }); }, { label: 'convert toString' }));
both(Object.assign(function (x) { return attempt(x, { valueOf: function () { return '22px serif'; } }); }, { label: 'convert valueOf only' }));
both(Object.assign(function (x) { return attempt(x, { toString: function () { return {}; }, valueOf: function () { return '22px serif'; } }); }, { label: 'convert valueOf second' }));
both(Object.assign(function (x) { return attempt(x, { toString: 5, valueOf: function () { return '22px serif'; } }); }, { label: 'convert valueOf nonfn toString' }));
both(Object.assign(function (x) {
  var calls = 0, hint = '';
  var r = attempt(x, { [Symbol.toPrimitive]: function (hh) { calls++; hint = hh; return '22px serif'; } });
  return r + ' calls=' + calls + ' hint=' + hint;
}, { label: 'convert toPrimitive' }));
both(Object.assign(function (x) { return attempt(x, { [Symbol.toPrimitive]: null, toString: function () { return '22px serif'; } }); }, { label: 'convert toPrimitive null' }));
both(Object.assign(function (x) { return attempt(x, { [Symbol.toPrimitive]: 5, toString: function () { return '22px serif'; } }); }, { label: 'toPrimitive nonfn own toString' }));
both(Object.assign(function (x) { var v = {}; v[Symbol.toPrimitive] = 5; return attempt(x, v); }, { label: 'toPrimitive nonfn plain' }));
both(Object.assign(function (x) { var v = []; v[Symbol.toPrimitive] = 5; return attempt(x, v); }, { label: 'toPrimitive nonfn array' }));
both(Object.assign(function (x) { var v = function () {}; v[Symbol.toPrimitive] = 5; return attempt(x, v); }, { label: 'toPrimitive nonfn function' }));
both(Object.assign(function (x) { return attempt(x, { [Symbol.toPrimitive]: function () { return {}; } }); }, { label: 'toPrimitive object result' }));
both(Object.assign(function (x) { return attempt(x, { toString: function () { return {}; }, valueOf: function () { return {}; } }); }, { label: 'convert object both' }));
both(Object.assign(function (x) {
  var marker = {}, caught = 'none';
  x.font = '20px serif';
  try { x.font = { toString: function () { throw marker; } }; } catch (e) { caught = e; }
  return (caught === marker) + '|' + x.font;
}, { label: 'authored throw identity' }));
both(Object.assign(function (x) {
  var marker = {}, caught = 'none';
  x.font = '20px serif';
  try { x.font = { [Symbol.toPrimitive]: function () { throw marker; } }; } catch (e) { caught = e; }
  return (caught === marker) + '|' + x.font;
}, { label: 'authored throw prim identity' }));
// value battery (detached html references: em 10px, rem 20px)
var vals = [
 '20px serif','ITALIC BOLD 12PX SERIF','italic bold 12px/30px Georgia, serif','bold 12px serif','12px serif',
 'normal normal normal 12px serif','normal normal normal normal 12px serif','small-caps 12px serif','oblique 12px serif','oblique 10deg 12px serif','oblique 14deg 12px serif',
 '700 12px serif','450 12px serif','1000 12px serif','1001 12px serif','0 12px serif','1 12px serif','400 12px serif','450.5 12px serif','450.9 12px serif','0.9 12px serif','1000.9 12px serif',
 'bolder 12px serif','lighter 12px serif','12pt serif','12em serif','2em serif','150% serif','50% serif','1rem serif','2rem serif',
 'xx-small serif','x-small serif','small serif','medium serif','large serif','x-large serif','xx-large serif','xxx-large serif',
 'larger serif','smaller serif','12px/1.5 serif','12px/150% serif','12px/normal serif','12px/20px serif','12px/1.5em serif','12px/0 serif','12px/.5 serif','12px/ normal serif','12px /1.5 serif','12px / 1.5 serif','12px/serif','12px/2xyz serif',
 '12px','serif','12 serif','','   ','12px ',' 12px serif ','12px  serif','-12px serif','0 serif','0px serif','0.5px serif','.5px serif','12.5px serif',
 '12px "Times New Roman", serif',"12px 'Times New Roman'",'12px Times New Roman','12px SANS-SERIF','12px sans-serif','12px unknownfont123',
 '12px serif,','12px ,serif','12px serif, ','caption','icon','menu','message-box','small-caption','status-bar','CAPTION','inherit','initial','unset','revert',
 'condensed 12px serif','ultra-condensed 12px serif','50% 12px serif','125% 12px serif','normal 12px serif',
 'italic small-caps bold condensed 12px/1.2 serif','bold italic 12px serif','12px serif bold','serif 12px',
 '100000px serif','999999px serif','12.0px serif','12.50px serif','012px serif','1e2px serif','12PX/2 SERIF',
 'italic 12px serif','12px system-ui','12px ui-serif','12px ui-monospace','12px emoji','12px fangsong',
 '12px serif !important','12px serif ! important','12px serif!important','12px\\serif','\t12px\tserif\n','12px serif, monospace','12px "a","b"',
 'oblique -10deg 12px serif','oblique 90deg 12px serif','oblique -90deg 12px serif','oblique 360deg 12px serif','oblique 180deg 12px serif','italic 10deg 12px serif','oblique +10deg 12px serif','oblique 0deg 12px serif',
 '360 12px serif','900 12px serif','401 12px serif','10pt serif','0.1px serif','33.333333px serif','9999.9px serif','0.0001px serif','1.5em serif','12.3456789px serif','100.125px serif','0.000001px serif','10000px serif','10000.1px serif','1e300px serif',
 '12px Arial','12px MyFont','12px FONTNAME','12px "123abc"','12px "bold"','12px "italic"','12px "serif"','12px "sans-serif"',"12px 'serif'",'12px foo bold','12px foo italic','12px bold','12px italic','12px serif serif','12px foo bar','12px foo,bar','12px a-b_c','12px -apple-system','12px ui-rounded','12px math','12px cursive','12px fantasy','12px MY FONT','12px "A B", serif',"12px serif, 'X Y'",'12px ""',"12px ''",'12px "a,b"','12px "a\\"b"','12px 123abc','12px "12px"','12px _foo','12px --foo','12px "serif", "sans-serif"','12px SERIF, Monospace','12px BOLD','12px "SERIF"','12px foo serif','12px foo sans-serif',"12px 'foo' serif",'12px "inherit"','12px INHERIT','12px serif , monospace',
 'italic italic 12px serif','bold bold 12px serif','bold 700 12px serif','700 bold 12px serif','italic oblique 12px serif','small-caps small-caps 12px serif','condensed condensed 12px serif','condensed expanded 12px serif','condensed italic 12px serif','italic condensed 12px serif',
 '12px/1.5.2 serif','12px/-1 serif','12px/-1.5 serif','12px/+1.5 serif','-0px serif','12.5.5px serif','12px serif\0x','12xyz serif',
 '+12px serif','+.5px serif','-.5px serif','SMALL serif','LARGER serif','12px serif/','caption 12px serif','12px caption','12px , ',
 'inherit 12px serif','12px inherit','12px initial','initial','bold small serif','small-caps large serif','expanded 12px serif','semi-condensed 12px serif','normal italic normal 12px serif','italic normal 12px serif',
 '12px serif,serif','12px a:b','12px #x','12px @x','12px T\\69mes','12px "a\\\\b"','-700 12px serif','+700 12px serif','450px 12px serif','all-small-caps 12px serif'
];
for (const v of vals) q('set ' + JSON.stringify(v), () => attempt(det, v));
q('off system', () => attempt(o, 'caption'));
q('off 2em', () => attempt(o, '2em serif'));
q('off 1rem', () => attempt(o, '1rem serif'));
q('off larger', () => attempt(o, 'larger serif'));
q('off smaller', () => attempt(o, 'smaller serif'));
q('off 200pct', () => attempt(o, '200% serif'));
// attached references
q('attached 2em', () => attempt(h, '2em serif'));
q('attached 1rem', () => attempt(h, '1rem serif'));
q('attached larger', () => attempt(h, 'larger serif'));
q('attached smaller', () => attempt(h, 'smaller serif'));
q('big 2em', () => attempt(big, '2em serif'));
q('big 200pct', () => attempt(big, '200% serif'));
q('big larger', () => attempt(big, 'larger serif'));
q('big smaller', () => attempt(big, 'smaller serif'));
q('big 1rem', () => attempt(big, '1rem serif'));
q('w100 bolder', () => attempt(w100, 'bolder 12px serif'));
q('w100 lighter', () => attempt(w100, 'lighter 12px serif'));
q('w900 bolder', () => attempt(w900, 'bolder 12px serif'));
q('w900 lighter', () => attempt(w900, 'lighter 12px serif'));
q('root rem', () => {
  document.documentElement.style.fontSize = '20px';
  var cs = getComputedStyle(document.documentElement).fontSize;
  var r = attempt(h, '1rem serif');
  document.documentElement.style.fontSize = '';
  return cs + '|' + r;
});
// state
both(Object.assign(function (x) {
  x.font = '22px serif'; x.save(); x.font = '33px serif'; var a = x.font; x.restore();
  return a + ' -> ' + x.font;
}, { label: 'save restore' }));
both(Object.assign(function (x) { x.font = '22px serif'; x.reset(); return x.font; }, { label: 'reset' }));
q('html resize', () => { h.font = '22px serif'; h.canvas.width = 301; return h.font; });
q('width px', () => { h.font = '20px serif'; var a = h.measureText('abc').width; h.font = '40px serif'; return a + ' -> ' + h.measureText('abc').width; });
q('width invalid retained', () => { h.font = '20px serif'; var a = h.measureText('abc').width; h.font = 'garbage'; return h.font + ' w=' + h.measureText('abc').width + ' was=' + a; });
q('width em attached', () => { h.font = '20px serif'; var a = h.measureText('abc').width; h.font = '2em serif'; return h.font + ' w=' + h.measureText('abc').width + ' was=' + a; });
// prototype doors
for (const [tag, x, C] of [['html', h, CanvasRenderingContext2D], ['off', o, OffscreenCanvasRenderingContext2D]]) {
  var p = C.prototype, desc = Object.getOwnPropertyDescriptor(p, 'font');
  q(tag + ' own shadow', () => {
    x.font = '22px serif';
    Object.defineProperty(x, 'font', { value: '33px serif', configurable: true });
    var a = x.font; delete x.font;
    return a + '|' + x.font;
  });
  q(tag + ' proto delete', () => {
    x.font = '22px serif';
    delete p.font;
    var a = typeof x.font;
    Object.defineProperty(p, 'font', desc);
    return a + '|' + x.font;
  });
  q(tag + ' proto replace', () => {
    x.font = '22px serif';
    Object.defineProperty(p, 'font', { get: function () { return '44px serif'; }, set: function (v) { this._o = v; }, enumerable: true, configurable: true });
    x.font = 'inherit';
    var a = x.font;
    desc.set.call(x, '55px serif');
    Object.defineProperty(p, 'font', desc);
    return a + '|' + x._o + '|' + x.font;
  });
}
// foreign realms
for (const [tag, C] of [['html', CanvasRenderingContext2D], ['off', OffscreenCanvasRenderingContext2D]]) {
  q(tag + ' foreign realm', () => {
    var wf = document.createElement('iframe'); document.body.appendChild(wf); var W = wf.contentWindow;
    var local = tag === 'html' ? h : o;
    var foreign = C === CanvasRenderingContext2D ? W.document.createElement('canvas').getContext('2d') : new W.OffscreenCanvas(8, 8).getContext('2d');
    var fdesc = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(foreign), 'font');
    var desc = Object.getOwnPropertyDescriptor(C.prototype, 'font');
    desc.set.call(foreign, '22px serif'); var ok = foreign.font === '22px serif';
    fdesc.set.call(local, '33px serif'); ok = ok && local.font === '33px serif';
    ok = ok && fdesc.get.call(local) === '33px serif';
    try { fdesc.get.call({}); ok = false; } catch (e) { ok = ok && Object.getPrototypeOf(e) === W.TypeError.prototype; }
    try { desc.get.call({}); ok = false; } catch (e) { ok = ok && Object.getPrototypeOf(e) === TypeError.prototype; }
    try { desc.set.call(foreign, Symbol()); ok = false; } catch (e) { ok = ok && Object.getPrototypeOf(e) === TypeError.prototype; }
    try { fdesc.set.call(local, Symbol()); ok = false; } catch (e) { ok = ok && Object.getPrototypeOf(e) === W.TypeError.prototype; }
    return ok;
  });
}
// removed frame lifetime: an HTML context whose document was discarded
// reads the default font and ignores sets (conversion still throws);
// removing just the canvas element from a live document changes nothing;
// offscreen contexts are unaffected.
for (const [tag, C] of [['html', CanvasRenderingContext2D], ['off', OffscreenCanvasRenderingContext2D]]) {
  q(tag + ' removed frame', () => {
    var f = document.createElement('iframe'); document.body.appendChild(f); var w = f.contentWindow;
    var fx = C === CanvasRenderingContext2D ? w.document.createElement('canvas').getContext('2d') : new w.OffscreenCanvas(8, 8).getContext('2d');
    var fo = new w.OffscreenCanvas(8, 8).getContext('2d');
    var fd = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(fx), 'font');
    fx.font = '33px serif'; fo.font = '33px serif';
    var before = fx.font;
    f.remove();
    var afterGet = fd.get.call(fx);
    fd.set.call(fx, '22px serif');
    var afterSet = fd.get.call(fx);
    var sym = 'none';
    try { fd.set.call(fx, Symbol()); } catch (e) { sym = e.name + ',' + (Object.getPrototypeOf(e) === w.TypeError.prototype); }
    fo.font = '44px serif';
    if (C === CanvasRenderingContext2D)
      return before + '|' + afterGet + '|' + afterSet + '|' + sym + '|' + fo.font;
    return before + '|' + afterGet + '|' + afterSet + '|' + sym + '|' + fo.font;
  });
}
q('html canvas removed from live doc', () => {
  var f = document.createElement('iframe'); document.body.appendChild(f); var w = f.contentWindow;
  var cv = w.document.createElement('canvas'); w.document.body.appendChild(cv);
  var x = cv.getContext('2d');
  var fd = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(x), 'font');
  x.font = '33px serif';
  var before = x.font;
  cv.remove();
  fd.set.call(x, '22px serif');
  return before + '|' + fd.get.call(x);
});
q('gc', () => { h.font = '22px serif'; if (typeof gc === 'function') gc(); return h.font; });
OUT('done failures=' + failures);
