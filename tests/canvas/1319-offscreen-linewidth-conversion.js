function OUT(s) { console.log(s); }
function make() { return new OffscreenCanvas(16, 16).getContext('2d'); }
function report(name, x) { OUT(name + ' => ' + typeof x.lineWidth + ':' + String(x.lineWidth)); }

var x = make(); x.lineWidth = '3'; report('string', x);
x = make(); x.lineWidth = ' 5 '; report('space', x);
x = make(); x.lineWidth = '5e1'; report('exponent', x);
x = make(); x.lineWidth = '0x10'; report('hex', x);
x = make(); x.lineWidth = true; report('boolean', x);
x = make(); x.lineWidth = 0.1; report('fraction', x);
x = make(); x.lineWidth = '1e40'; report('overflow float', x);
x = make(); x.lineWidth = '1e-50'; report('underflow float', x);

x = make();
var conversionLog = [];
var convertedWidth = {
  get valueOf() {
    conversionLog.push('get valueOf');
    return function() { conversionLog.push('call valueOf'); return 2.5; };
  },
  get toString() {
    conversionLog.push('get toString');
    return function() { conversionLog.push('call toString'); return '7'; };
  }
};
x.lineWidth = convertedWidth;
report('object', x);
OUT('object conversion order => ' + conversionLog.join(','));

x = make(); x.lineWidth = 4;
var conversionSentinel = {marker: 'conversion error'};
var caughtConversion = false, sameConversionError = false;
try { x.lineWidth = {valueOf: function() { throw conversionSentinel; }}; }
catch (error) { caughtConversion = true; sameConversionError = error === conversionSentinel; }
x.beginPath(); x.moveTo(8, 2); x.lineTo(8, 14);
OUT('throwing conversion => ' + caughtConversion + ':' + sameConversionError + ':' + typeof x.lineWidth + ':' + x.lineWidth + ':' + x.isPointInStroke(9.5, 8));

x = make(); x.lineWidth = 6; x.lineWidth = '3px'; report('invalid px', x);
x.lineWidth = '3.5abc'; report('invalid suffix', x);
x.lineWidth = false; report('invalid zero boolean', x);
var symbolError = '';
try { x.lineWidth = Symbol('width'); } catch (e) { symbolError = e.name; }
OUT('symbol => ' + symbolError + ':' + String(x.lineWidth));

x = make();
Object.defineProperty(x, 'lineWidth', {value: 'author', writable: true, configurable: true});
x.lineWidth = '8';
x.beginPath(); x.moveTo(8, 2); x.lineTo(8, 14);
OUT('author data shadow => ' + typeof x.lineWidth + ':' + x.lineWidth + ':' + x.isPointInStroke(11, 8));

x = make(); var assigned = '';
Object.defineProperty(x, 'lineWidth', {
  get: function() { return 'author getter'; },
  set: function(value) { assigned = typeof value + ':' + value; },
  configurable: true
});
x.lineWidth = '8';
x.beginPath(); x.moveTo(8, 2); x.lineTo(8, 14);
OUT('author accessor shadow => ' + x.lineWidth + ':' + assigned + ':' + x.isPointInStroke(11, 8));

var html = document.createElement('canvas').getContext('2d');
html.lineWidth = '3';
OUT('html => ' + typeof html.lineWidth + ':' + String(html.lineWidth));
Object.defineProperty(html, 'lineWidth', {value: 'author', writable: true, configurable: true});
html.lineWidth = '8';
html.beginPath(); html.moveTo(8, 2); html.lineTo(8, 14);
OUT('html author shadow => ' + typeof html.lineWidth + ':' + html.lineWidth + ':' + html.isPointInStroke(11, 8));

x = make(); x.lineWidth = '3'; x.save(); x.lineWidth = 9; x.restore(); report('saved string', x);

x = make(); var conversions = 0;
var reentrantWidth = {valueOf: function() { conversions++; x.lineWidth = 9; return 3; }};
x.lineWidth = reentrantWidth;
OUT('reentrant => ' + conversions + ':' + typeof x.lineWidth + ':' + String(x.lineWidth));
