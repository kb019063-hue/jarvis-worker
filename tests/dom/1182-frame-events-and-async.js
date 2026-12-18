function OUT(s) { console.log(s); }
function ask(k, f) {
  try { OUT(k + ' => ' + JSON.stringify(f())); }
  catch (e) { OUT(k + ' => THROW ' + e.name + ': ' + e.message); }
}

// Check async results collected during page load
(window.__asyncLog || []).forEach(function(line) { OUT(line); });
OUT('timers beforeTimer => ' + beforeTimer);
OUT('timers afterTimer => ' + afterTimer);
OUT('timers beforeRaf => ' + beforeRaf);
OUT('timers afterRaf => ' + afterRaf);
OUT('timers micro => ' + micro);
OUT('timers prom => ' + prom);

// Check why new fw.DOMException threw vs savedDOMException
var f = document.createElement('iframe');
document.body.appendChild(f);
var fw = f.contentWindow;
var fd = f.contentDocument;
var fe = fd.createElement('div');
fd.body.appendChild(fe);
f.remove();
ask('unaccessed new (fw.DOMException)', function() {
  var C = fw.DOMException;
  var ex = new C('m', 'InvalidStateError');
  return ex.name + ':' + (ex instanceof C);
});
ask('expr new fw.DOMException', function() {
  var ex = new fw.DOMException('m', 'InvalidStateError');
  return ex.name;
});

// Compare event dispatch on:
// (a) createHTMLDocument element
// (b) removed iframe element (before adoption)
// (c) removed iframe element AFTER adoption into main document!
// (d) removed iframe element using parent EventTarget.prototype.dispatchEvent.call(fe, ...)
var cdoc = document.implementation.createHTMLDocument('t');
var cel = cdoc.createElement('div');
cdoc.body.appendChild(cel);
var clog = [];
cel.addEventListener('e', function() { clog.push('cel'); });
cdoc.addEventListener('e', function() { clog.push('cdoc'); });
cel.dispatchEvent(new Event('e', { bubbles: true }));
ask('createHTMLDocument dispatch', function() { return clog.join(','); });

var flog = [];
fe.addEventListener('e', function() { flog.push('fe'); });
fd.addEventListener('e', function() { flog.push('fd'); });
ask('removed fe.dispatchEvent return', function() { return fe.dispatchEvent(new Event('e', { bubbles: true })); });
ask('removed flog before adopt', function() { return flog.join(','); });
ask('removed EventTarget.proto.dispatchEvent', function() {
  EventTarget.prototype.dispatchEvent.call(fe, new Event('e', { bubbles: true }));
  return flog.join(',');
});
document.body.appendChild(fe);
fe.dispatchEvent(new Event('e', { bubbles: true }));
ask('adopted flog after adopt', function() { return flog.join(','); });
