function OUT(s) { console.log(s); }
// Phase 1665: shadowColor/shadowBlur/shadowOffsetX/shadowOffsetY are shared
// prototype accessors on both context interfaces: DOMString/double
// conversion with prefixed errors, invalid or filtered assignments retain
// the previous value, colours serialise as #rrggbb or rgba(...), lengths
// narrow through float with saturation, and a discarded HTML context's
// shadow fields reset at discard while later setters still work.
function fresh(kind) {
  return kind === 'off' ? new OffscreenCanvas(16, 16).getContext('2d')
                        : document.createElement('canvas').getContext('2d');
}
function show(label, c) {
  OUT(label + ' => ' + [c.shadowColor, c.shadowBlur, c.shadowOffsetX, c.shadowOffsetY].join('|'));
}
function trial(label, fn) {
  try { OUT(label + ' => ' + fn()); }
  catch (e) { OUT(label + ' => throw ' + e.name + ' :: ' + e.message); }
}
function setRead(c, prop, val) { c[prop] = val; return String(c[prop]); }

// defaults
show('default-html', fresh('html'));
show('default-off', fresh('off'));

// shadowColor: parse + serialise, html
var hc = fresh('html');
['red', '#00ff00', '#0f08', '#01020304', 'rgb(1, 2, 3)', 'rgba(1, 2, 3, 0.5)',
 'rgba(1, 2, 3, 0.25)', 'rgba(1, 2, 3, 0.1)', 'rgba(1, 2, 3, 0)', 'rgba(1, 2, 3, 1)',
 'transparent', 'hsl(120, 50%, 50%)', 'hsl(120 50% 50% / 0.5)', 'rgb(10% 20% 30%)',
 'rgb(300, -5, 12)', 'currentColor', 'rebeccapurple', ' RED '].forEach(function(v, i) {
  trial('color-html-' + i + ' ' + JSON.stringify(v), () => setRead(hc, 'shadowColor', v));
});
hc.shadowColor = '#663399';
['bogus', '', ' ', 'inherit', 'initial', 'unset'].forEach(function(v, i) {
  trial('color-retain-' + i + ' ' + JSON.stringify(v), () => setRead(hc, 'shadowColor', v));
});
trial('color-num123', () => setRead(hc, 'shadowColor', 123));
trial('color-null', () => setRead(hc, 'shadowColor', null));
trial('color-undefined', () => setRead(hc, 'shadowColor', undefined));
trial('color-true', () => setRead(hc, 'shadowColor', true));
trial('color-object', () => setRead(hc, 'shadowColor', {}));
trial('color-toString-red', () => setRead(hc, 'shadowColor', { toString: function() { return 'red'; } }));
trial('color-toString-object', () => setRead(hc, 'shadowColor',
  { toString: function() { return {}; }, valueOf: function() { return 'blue'; } }));
trial('color-toprim-string', () => setRead(hc, 'shadowColor',
  { [Symbol.toPrimitive]: function(hint) { return hint === 'string' ? 'lime' : 9; } }));

// shadowColor, offscreen subset
var oc = fresh('off');
trial('color-off-lime', () => setRead(oc, 'shadowColor', 'lime'));
trial('color-off-alpha', () => setRead(oc, 'shadowColor', 'rgba(9, 8, 7, 0.5)'));
trial('color-off-retain', () => setRead(oc, 'shadowColor', 'bogus'));
trial('color-off-hex8', () => setRead(oc, 'shadowColor', '#0f08'));

// shadowBlur: filtering, narrowing, saturation (sentinel 5 retained by bad sets)
hc.shadowBlur = 5;
[2.5, -1, -0.5, NaN, Infinity, -Infinity, 'abc', undefined, {}].forEach(function(v, i) {
  trial('blur-retain-' + i + ' ' + String(v), () => setRead(hc, 'shadowBlur', v));
});
[0, 1e308, 1e-300, 0.1, 16777217, 3.5e38, -0].forEach(function(v, i) {
  trial('blur-set-' + i + ' ' + String(v), () => setRead(hc, 'shadowBlur', v));
});
trial('blur-str5', () => setRead(hc, 'shadowBlur', '5'));
trial('blur-null', () => setRead(hc, 'shadowBlur', null));
trial('blur-true', () => setRead(hc, 'shadowBlur', true));
trial('blur-hint', () => setRead(hc, 'shadowBlur',
  { valueOf: function() { return 7; }, toString: function() { return '9'; } }));
trial('blur-toprim-number', () => setRead(hc, 'shadowBlur',
  { [Symbol.toPrimitive]: function(hint) { return hint === 'number' ? 8 : '9'; } }));
trial('blur-toprim-string', () => setRead(hc, 'shadowBlur',
  { [Symbol.toPrimitive]: function() { return '9'; } }));
trial('blur-valueOf-object', () => setRead(hc, 'shadowBlur',
  { valueOf: function() { return {}; }, toString: function() { return '4'; } }));

// offsets (sentinel retained by non-finite)
hc.shadowOffsetX = 5; hc.shadowOffsetY = 5;
[NaN, Infinity, -Infinity, 'abc', undefined].forEach(function(v, i) {
  trial('ox-retain-' + i + ' ' + String(v), () => setRead(hc, 'shadowOffsetX', v));
});
[-5, 2.5, 1e39, -1e39, 0.1, 16777217, '3', null, true].forEach(function(v, i) {
  trial('ox-set-' + i + ' ' + String(v), () => setRead(hc, 'shadowOffsetX', v));
});
trial('oy-neg', () => setRead(hc, 'shadowOffsetY', -7.25));
trial('oy-retain-nan', () => setRead(hc, 'shadowOffsetY', NaN));
trial('off-ox', () => setRead(oc, 'shadowOffsetX', 3));
trial('off-blur-retain', () => setRead(oc, 'shadowBlur', -2));

// conversion throws, with messages, both interfaces
trial('throw-blur-symbol-html', () => setRead(hc, 'shadowBlur', Symbol('s')));
trial('throw-color-symbol-html', () => setRead(hc, 'shadowColor', Symbol('s')));
trial('throw-ox-bigint-html', () => setRead(hc, 'shadowOffsetX', 10n));
trial('throw-blur-bigint-html', () => setRead(hc, 'shadowBlur', 10n));
trial('color-bigint-html', () => setRead(hc, 'shadowColor', 10n));
trial('throw-blur-valueof-html', () => setRead(hc, 'shadowBlur',
  { valueOf: function() { throw new RangeError('boom'); } }));
trial('throw-color-tostring-html', () => setRead(hc, 'shadowColor',
  { toString: function() { throw new RangeError('boom'); } }));
trial('throw-toprim-nonfn-html', () => setRead(hc, 'shadowOffsetX', { [Symbol.toPrimitive]: 5 }));
trial('throw-toprim-object-html', () => setRead(hc, 'shadowOffsetY',
  { [Symbol.toPrimitive]: function() { return {}; } }));
trial('throw-blur-symbol-off', () => setRead(oc, 'shadowBlur', Symbol('s')));
trial('throw-color-symbol-off', () => setRead(oc, 'shadowColor', Symbol('s')));

// brand checks and descriptors
function descRead(proto, prop, label) {
  var d = Object.getOwnPropertyDescriptor(proto, prop);
  if (!d) { OUT(label + ' => none'); return; }
  OUT(label + ' => enumerable=' + d.enumerable + ' configurable=' + d.configurable +
      ' get=' + (typeof d.get) + ' set=' + (typeof d.set));
}
descRead(CanvasRenderingContext2D.prototype, 'shadowBlur', 'desc-html-blur');
descRead(CanvasRenderingContext2D.prototype, 'shadowColor', 'desc-html-color');
descRead(OffscreenCanvasRenderingContext2D.prototype, 'shadowOffsetX', 'desc-off-ox');
descRead(OffscreenCanvasRenderingContext2D.prototype, 'shadowOffsetY', 'desc-off-oy');
var htmlBlur = Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype, 'shadowBlur');
var offColor = Object.getOwnPropertyDescriptor(OffscreenCanvasRenderingContext2D.prototype, 'shadowColor');
trial('brand-get-html-on-object', () => htmlBlur.get.call({}));
trial('brand-set-html-on-object', () => { htmlBlur.set.call({}, 1); return 'no-throw'; });
trial('brand-set-html-on-off', () => { htmlBlur.set.call(oc, 1); return 'no-throw'; });
trial('brand-get-off-on-html', () => offColor.get.call(hc));
trial('brand-set-off-on-html', () => { offColor.set.call(hc, 'red'); return 'no-throw'; });
trial('brand-cross-ok', () => {
  htmlBlur.set.call(hc, 6);
  offColor.set.call(oc, 'red');
  return hc.shadowBlur + '/' + oc.shadowColor;
});
hc.shadowBlur = 3;
OUT('own-html-after-set => ' + Object.prototype.hasOwnProperty.call(hc, 'shadowBlur'));
OUT('keys-html-shadow => ' + Object.keys(hc).filter(function(k) { return k.indexOf('shadow') === 0; }).join(','));
trial('delete-own-then-read', () => { delete hc.shadowBlur; return String(hc.shadowBlur); });

// save/restore and reset, both contexts
function stackTrial(kind) {
  var c = fresh(kind);
  c.shadowColor = 'red'; c.shadowBlur = 5; c.shadowOffsetX = 3; c.shadowOffsetY = 4;
  c.save();
  c.shadowColor = 'blue'; c.shadowBlur = 9; c.shadowOffsetX = 8; c.shadowOffsetY = 7;
  c.save();
  c.shadowColor = 'lime'; c.shadowBlur = 1;
  var mid = [c.shadowColor, c.shadowBlur, c.shadowOffsetX, c.shadowOffsetY].join('|');
  c.restore();
  var one = [c.shadowColor, c.shadowBlur, c.shadowOffsetX, c.shadowOffsetY].join('|');
  c.restore();
  var two = [c.shadowColor, c.shadowBlur, c.shadowOffsetX, c.shadowOffsetY].join('|');
  OUT(kind + '-stack => ' + mid + ' ; ' + one + ' ; ' + two);
  c.reset();
  show(kind + '-after-reset', c);
}
stackTrial('html');
stackTrial('off');

// canvas resize resets drawing state
var rh = document.createElement('canvas').getContext('2d');
rh.shadowColor = 'red'; rh.shadowBlur = 5; rh.shadowOffsetX = 3;
rh.canvas.width = 24;
show('html-after-resize', rh);
var ro2 = new OffscreenCanvas(16, 16).getContext('2d');
ro2.shadowColor = 'red'; ro2.shadowBlur = 5;
ro2.canvas.width = 24;
show('off-after-resize', ro2);

// removed frame: HTML shadow fields reset at discard, later sets apply;
// offscreen fields retained and sets apply. Conversions still throw.
function removedTrial(kind) {
  var f = document.createElement('iframe'); document.body.appendChild(f);
  var w = f.contentWindow;
  var create = function() {
    return (kind === 'html' ? w.document.createElement('canvas')
                             : new w.OffscreenCanvas(32, 32)).getContext('2d');
  };
  var x = create(), y = create();
  [x, y].forEach(function(c) {
    c.shadowColor = 'red'; c.shadowBlur = 7; c.shadowOffsetX = 3; c.shadowOffsetY = 4;
  });
  var proto = Object.getPrototypeOf(x);
  var blurSet = (Object.getOwnPropertyDescriptor(proto, 'shadowBlur') || {}).set;
  var colorSet = (Object.getOwnPropertyDescriptor(proto, 'shadowColor') || {}).set;
  var colorGet = (Object.getOwnPropertyDescriptor(proto, 'shadowColor') || {}).get;
  f.remove();
  var thrown = 'none';
  try { if (blurSet) blurSet.call(x, Symbol('s')); } catch (e) { thrown = e.name + ' :: ' + e.message; }
  if (blurSet) blurSet.call(x, 9);
  var local = (kind === 'html' ? CanvasRenderingContext2D
                                : OffscreenCanvasRenderingContext2D).prototype;
  var localColorSet = (Object.getOwnPropertyDescriptor(local, 'shadowColor') || {}).set;
  if (localColorSet) localColorSet.call(y, 'rgb(1, 2, 3)');
  try { if (colorSet) colorSet.call(y, Symbol('s')); } catch (e) { thrown += '|' + e.name + ' :: ' + e.message; }
  var read = function(c) {
    var col = colorGet ? colorGet.call(c) : String(c.shadowColor);
    return [col, c.shadowBlur, c.shadowOffsetX, c.shadowOffsetY].join(',');
  };
  OUT('removed-' + kind + ' => ' + read(x) + ';' + read(y) + ';thrown=' + thrown);
}
removedTrial('html');
removedTrial('off');

// a saved accessor from another realm applies to a branded receiver here,
// and still brand-checks foreign receivers
var fx = document.createElement('iframe'); document.body.appendChild(fx);
var fw = fx.contentWindow;
var fhtml = fw.document.createElement('canvas').getContext('2d');
var savedBlurSet = (Object.getOwnPropertyDescriptor(
  Object.getPrototypeOf(fhtml), 'shadowBlur') || {}).set;
var savedColorGet = (Object.getOwnPropertyDescriptor(
  Object.getPrototypeOf(fhtml), 'shadowColor') || {}).get;
trial('cross-realm-set', () => {
  savedBlurSet.call(hc, 11);
  return String(hc.shadowBlur) + '/' + savedColorGet.call(hc);
});
trial('cross-realm-on-object', () => { savedBlurSet.call({}, 1); return 'no-throw'; });
trial('cross-realm-on-off', () => { savedBlurSet.call(oc, 1); return 'no-throw'; });

OUT('done');
