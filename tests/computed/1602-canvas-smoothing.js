function OUT(s) { console.log(s); }
function q(label, f) { try { OUT(label + ' => ' + String(f())); } catch (e) { OUT(label + ' => throw ' + (e && e.name) + ' :: ' + (e && e.message)); } }
function failure(f) { try { f(); return 'none'; } catch (e) { return e.name; } }
function make(kind) { return kind === 'html' ? document.createElement('canvas').getContext('2d') : new OffscreenCanvas(8, 8).getContext('2d'); }
function read(x) { return String(x.imageSmoothingEnabled) + '/' + x.imageSmoothingQuality; }
function descriptor(p, name) { var d = Object.getOwnPropertyDescriptor(p, name); return d || {}; }
function call(d, half, x, v) { if (typeof d[half] !== 'function') return 'missing'; return d[half].call(x, v); }
function attempt(x, name, v) { x[name] = name === 'imageSmoothingEnabled' ? false : 'medium'; try { x[name] = v; } catch (e) { return 'throw ' + e.name + ' :: ' + e.message + ' | ' + x[name]; } return String(x[name]); }
function shape(d) { if (!d.get) return 'missing'; return [typeof d.get, typeof d.set, d.enumerable, d.configurable, d.get.name, d.get.length, d.set.name, d.set.length, d.get.hasOwnProperty('prototype'), d.set.hasOwnProperty('prototype')].join(','); }
var frame = document.getElementById('frame'), W = frame.contentWindow;
['html', 'off'].forEach(function(kind) {
  var x = make(kind), other = make(kind), cross = make(kind === 'html' ? 'off' : 'html');
  var C = kind === 'html' ? CanvasRenderingContext2D : OffscreenCanvasRenderingContext2D, p = C.prototype;
  function ask(label, f) { q(kind + ' ' + label, f); }
  ask('defaults', function() { return read(x); });
  ['imageSmoothingEnabled', 'imageSmoothingQuality'].forEach(function(name) {
    var d = descriptor(p, name), d2 = descriptor(Object.getPrototypeOf(other), name), dc = descriptor(Object.getPrototypeOf(cross), name);
    ask(name + ' prototype', function() { return shape(d); });
    ask(name + ' own', function() { return x.hasOwnProperty(name) + ',' + (Object.getOwnPropertyNames(x).indexOf(name) >= 0); });
    ask(name + ' shared', function() { return !!d.get && d.get === d2.get && d.set === d2.set; });
    ask(name + ' different interface', function() { return !!d.get && d.get !== dc.get && d.set !== dc.set; });
    ask(name + ' constructor', function() { return !d.get ? 'missing' : failure(function(){new d.get();}) + ',' + failure(function(){new d.set();}); });
    [undefined, null, {}, [], p, Object.create(x), cross, x.canvas, 42, 'x', new Number(1)].forEach(function(receiver, i) {
      ask(name + ' get receiver ' + i, function() { return !d.get ? 'missing' : failure(function(){call(d, 'get', receiver);}); });
      ask(name + ' set receiver ' + i, function() { if (!d.set) return 'missing'; var n = 0; var e = failure(function(){call(d, 'set', receiver, {toString:function(){n++;throw 1;}});}); return e + ',' + n; });
    });
    ask(name + ' illegal message', function() { if (!d.get) return 'missing'; try { call(d, 'get', {}); } catch(e) { return e.name + ' :: ' + e.message; } return 'none'; });
    ask(name + ' setter illegal message', function() { if (!d.set) return 'missing'; try { call(d, 'set', {}, Symbol()); } catch(e) { return e.name + ' :: ' + e.message; } return 'none'; });
    ask(name + ' getter ignores args', function() { if (!d.get) return 'missing'; var n = 0; x[name] = name === 'imageSmoothingEnabled' ? true : 'high'; return String(call(d, 'get', x, {toString:function(){n++;throw 1;}})) + ',' + n; });
    ask(name + ' setter no args', function() { if (!d.set) return 'missing'; x[name] = name === 'imageSmoothingEnabled' ? true : 'high'; var result = call(d, 'set', x); return String(result) + ',' + x[name]; });
    ask(name + ' setter extra ignored', function() { if (!d.set) return 'missing'; var n = 0; var result = d.set.call(x, name === 'imageSmoothingEnabled' ? false : 'medium', {toString:function(){n++;throw 1;}}); return String(result) + ',' + x[name] + ',' + n; });
  });
  [false, true, 0, 1, -1, '', 'false', null, undefined, NaN, Infinity, 0n, 1n, Symbol(), Object(Symbol()), [], [0], {}, new Boolean(false)].forEach(function(value, i) {
    ask('boolean value ' + i, function() { return attempt(x, 'imageSmoothingEnabled', value); });
  });
  ask('boolean object unconverted', function() { var n = 0; var o = { toString:function(){n++;throw 1;}, valueOf:function(){n++;throw 2;}}; o[Symbol.toPrimitive] = function(){n++;throw 3;}; return attempt(x, 'imageSmoothingEnabled', o) + ',' + n; });
  ['low', 'medium', 'high', 'HIGH', ' high ', '', 'auto', 'high\0', 0, null, undefined, true, 1n, ['high'], ['h','igh'], new String('low'), new Number(1)].forEach(function(value, i) {
    ask('quality value ' + i, function() { return attempt(x, 'imageSmoothingQuality', value); });
  });
  ask('quality string hint', function() { var h = ''; var o = {}; o[Symbol.toPrimitive] = function(v){h=v;return 'high';}; return attempt(x, 'imageSmoothingQuality', o) + ',' + h; });
  ask('quality toString', function() { var n = 0; return attempt(x, 'imageSmoothingQuality', {toString:function(){n++;return 'high';},valueOf:function(){n++;return 'low';}}) + ',' + n; });
  ask('quality valueOf fallback', function() { var n = 0; return attempt(x, 'imageSmoothingQuality', {toString:function(){n++;return {};},valueOf:function(){n++;return 'low';}}) + ',' + n; });
  ask('quality toString nonfunction', function() { return attempt(x, 'imageSmoothingQuality', {toString:5,valueOf:function(){return 'high';}}); });
  ask('quality toPrimitive nullish', function() { return attempt(x, 'imageSmoothingQuality', {[Symbol.toPrimitive]:null,toString:function(){return 'high';}}); });
  ask('quality toPrimitive nonfunction', function() { return attempt(x, 'imageSmoothingQuality', {[Symbol.toPrimitive]:5,toString:function(){return 'high';}}); });
  ask('quality toPrimitive object', function() { return attempt(x, 'imageSmoothingQuality', {[Symbol.toPrimitive]:function(){return {};}}); });
  ask('quality cannot primitive', function() { return attempt(x, 'imageSmoothingQuality', {toString:function(){return {};},valueOf:function(){return {};}}); });
  ask('quality symbol', function() { return attempt(x, 'imageSmoothingQuality', Symbol()); });
  ask('quality symbol object', function() { return attempt(x, 'imageSmoothingQuality', Object(Symbol())); });
  ask('quality toString symbol', function() { return attempt(x, 'imageSmoothingQuality', {toString:function(){return Symbol();}}); });
  ask('quality throws identity', function() { var m = {}; x.imageSmoothingQuality = 'medium'; try { x.imageSmoothingQuality = {toString:function(){throw m;}}; } catch(e) { return (e === m) + ',' + x.imageSmoothingQuality; } return 'none'; });
  ask('saved state', function() { x.imageSmoothingEnabled = false; x.imageSmoothingQuality = 'high'; x.save(); x.imageSmoothingEnabled = true; x.imageSmoothingQuality = 'low'; var a = read(x); x.restore(); return a + '/' + read(x); });
  ask('reset state', function() { x.save(); x.imageSmoothingEnabled = false; x.imageSmoothingQuality = 'medium'; x.reset(); var a = read(x); x.restore(); return a + '/' + read(x); });
  ask('resize state', function() { x.imageSmoothingEnabled = false; x.imageSmoothingQuality = 'high'; x.canvas.width = 9; return read(x); });
  ask('receiver independent', function() { x.imageSmoothingEnabled = false; x.imageSmoothingQuality = 'high'; other.imageSmoothingEnabled = true; other.imageSmoothingQuality = 'medium'; return read(x) + '/' + read(other); });
  var de = descriptor(p, 'imageSmoothingEnabled'), dq = descriptor(p, 'imageSmoothingQuality');
  ask('saved accessors operate', function() { if (!de.get || !dq.get) return 'missing'; call(de, 'set', x, true); call(dq, 'set', other, 'low'); return call(de, 'get', x) + '/' + call(dq, 'get', other); });
  ask('shadow then delete', function() { x.imageSmoothingEnabled = false; Object.defineProperty(x, 'imageSmoothingEnabled', {value:'shadow',writable:true,configurable:true}); var a = x.imageSmoothingEnabled; x.imageSmoothingEnabled = 'written'; var b = x.imageSmoothingEnabled; delete x.imageSmoothingEnabled; return a + '/' + b + '/' + x.imageSmoothingEnabled; });
  ask('prototype deleted then restored', function() { if (!dq.get) return 'missing'; x.imageSmoothingQuality = 'high'; delete p.imageSmoothingQuality; var a = String(x.imageSmoothingQuality); x.imageSmoothingQuality = 'medium'; var b = x.imageSmoothingQuality + ',' + x.hasOwnProperty('imageSmoothingQuality'); delete x.imageSmoothingQuality; Object.defineProperty(p, 'imageSmoothingQuality', dq); return a + '/' + b + '/' + x.imageSmoothingQuality; });
  ask('prototype replacement', function() { if (!de.get) return 'missing'; x.imageSmoothingEnabled = false; var seen = 'none'; Object.defineProperty(p, 'imageSmoothingEnabled', {get:de.get,set:function(v){seen=v;},enumerable:true,configurable:true}); x.imageSmoothingEnabled = true; var a = seen + ',' + x.imageSmoothingEnabled; call(de, 'set', x, true); Object.defineProperty(p, 'imageSmoothingEnabled', de); return a + '/' + x.imageSmoothingEnabled; });
  ask('drawImage control', function() {
    var source = document.createElement('canvas'); source.width = 2; source.height = 2; var s = source.getContext('2d');
    s.fillStyle = '#ff0000'; s.fillRect(0,0,1,1); s.fillStyle = '#00ff00'; s.fillRect(1,0,1,1); s.fillStyle = '#0000ff'; s.fillRect(0,1,1,1); s.fillStyle = '#ffffff'; s.fillRect(1,1,1,1);
    function draw(enabled, size) { var t = kind === 'html' ? document.createElement('canvas') : new OffscreenCanvas(8,8); t.width = 8; t.height = 8; var c = t.getContext('2d'); c.imageSmoothingEnabled = enabled; c.imageSmoothingQuality = 'low'; c.drawImage(source,0,0,size,size); return c.getImageData(0,0,size,size).data; }
    var nearest = draw(false,8), smooth = draw(true,8), oneOff = draw(false,2), oneOn = draw(true,2), same = true, different = false;
    for (var i = 0; i < oneOff.length; ++i) if (oneOff[i] !== oneOn[i]) same = false;
    for (var j = 0; j < nearest.length; ++j) if (nearest[j] !== smooth[j]) different = true;
    return nearest[0] + ',' + nearest[1] + ',' + nearest[2] + '/' + smooth[0] + ',' + smooth[1] + ',' + smooth[2] + '/' + same + '/' + different;
  });
  var foreign = kind === 'html' ? W.document.createElement('canvas').getContext('2d') : new W.OffscreenCanvas(8, 8).getContext('2d');
  var fd = descriptor(Object.getPrototypeOf(foreign), 'imageSmoothingQuality');
  ask('foreign accessor on local', function() { if (!fd.set) return 'missing'; call(fd, 'set', x, 'high'); return x.imageSmoothingQuality; });
  ask('local accessor on foreign', function() { if (!dq.set) return 'missing'; call(dq, 'set', foreign, 'low'); return foreign.imageSmoothingQuality; });
  ask('foreign bad receiver realm', function() { if (!fd.get) return 'missing'; try { call(fd, 'get', {}); } catch(e) { return Object.getPrototypeOf(e) === W.TypeError.prototype; } return false; });
  ask('local bad receiver realm', function() { if (!dq.get) return 'missing'; try { call(dq, 'get', {}); } catch(e) { return Object.getPrototypeOf(e) === TypeError.prototype; } return false; });
  ask('foreign setter symbol realm', function() { if (!fd.set) return 'missing'; try { call(fd, 'set', x, Symbol()); } catch(e) { return Object.getPrototypeOf(e) === W.TypeError.prototype; } return false; });
  ask('local setter symbol realm', function() { if (!dq.set) return 'missing'; try { call(dq, 'set', foreign, Symbol()); } catch(e) { return Object.getPrototypeOf(e) === TypeError.prototype; } return false; });
});
q('removed frame', function() {
  var f = document.createElement('iframe'); document.body.appendChild(f); var w = f.contentWindow;
  var x = w.document.createElement('canvas').getContext('2d'), o = new w.OffscreenCanvas(8, 8).getContext('2d');
  var d = descriptor(Object.getPrototypeOf(x), 'imageSmoothingQuality'), e = descriptor(Object.getPrototypeOf(x), 'imageSmoothingEnabled');
  x.imageSmoothingEnabled = false; x.imageSmoothingQuality = 'high'; o.imageSmoothingEnabled = false; o.imageSmoothingQuality = 'high'; f.remove();
  var before = read(x) + '/' + read(o); if (!d.set || !e.set) return before + '/missing';
  call(d, 'set', x, 'medium'); call(e, 'set', x, true); o.imageSmoothingQuality = 'medium';
  var sym = 'none'; try { call(d, 'set', x, Symbol()); } catch(err) { sym = err.name + ',' + (Object.getPrototypeOf(err) === w.TypeError.prototype); }
  return before + '/' + read(x) + '/' + read(o) + '/' + sym;
});
q('conversion discards frame', function() {
  var f = document.createElement('iframe'); document.body.appendChild(f); var w = f.contentWindow;
  var x = w.document.createElement('canvas').getContext('2d'); x.imageSmoothingEnabled = false; x.imageSmoothingQuality = 'high';
  x.imageSmoothingQuality = {toString:function(){f.remove(); return 'medium';}};
  return read(x);
});
q('adoption preserves state', function() {
  var f = document.createElement('iframe'); document.body.appendChild(f); var w = f.contentWindow;
  var c = w.document.createElement('canvas'), x = c.getContext('2d'); x.imageSmoothingEnabled = false; x.imageSmoothingQuality = 'high';
  document.body.appendChild(c); f.remove(); return read(x);
});
q('end', function() { return 'reached'; });
