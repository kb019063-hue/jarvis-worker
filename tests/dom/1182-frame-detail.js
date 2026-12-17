function OUT(s) { console.log(s); }
function ask(k, f) {
  try { OUT(k + ' => ' + JSON.stringify(f())); }
  catch (e) { OUT(k + ' => THROW ' + e.name + ': ' + e.message); }
}

var f = document.createElement('iframe');
document.body.appendChild(f);
var fd = f.contentDocument;
var fw = f.contentWindow;
var fe = fd.createElement('div');
fd.body.appendChild(fe);

var savedDOMException = fw.DOMException;
var savedObject = fw.Object;
var savedArray = fw.Array;

var logParentFn = [];
fe.addEventListener('p1', function() { logParentFn.push('fe'); });
fd.addEventListener('p1', function() { logParentFn.push('fd'); });
fw.addEventListener('p1', function() { logParentFn.push('fw'); });

fw.eval('window.childLog = []; document.body.firstChild.addEventListener("p1", function() { window.childLog.push("child-fe"); });');
var childFn = fw.eval('(function(x) { return x + 1; })');

f.remove();

ask('fw.DOMException after remove', function() { return typeof fw.DOMException; });
ask('savedDOMException after remove', function() {
  var ex = new savedDOMException('m', 'InvalidStateError');
  return ex.name + ':' + (ex instanceof savedDOMException);
});
ask('fw.Object after remove', function() { return typeof fw.Object; });
ask('savedObject === fw.Object', function() { return savedObject === fw.Object; });
ask('fw.Array after remove', function() { return typeof fw.Array; });
ask('childFn(41) after remove', function() { return childFn(41); });

fe.dispatchEvent(new Event('p1', { bubbles: true }));
ask('logParentFn after dispatch', function() { return logParentFn.join(','); });
ask('fw.childLog after dispatch', function() { return fw.childLog.join(','); });

var logAfterAdd = [];
fe.addEventListener('p2', function() { logAfterAdd.push('fe2'); });
fd.addEventListener('p2', function() { logAfterAdd.push('fd2'); });
fw.addEventListener('p2', function() { logAfterAdd.push('fw2'); });
fe.dispatchEvent(new Event('p2', { bubbles: true }));
ask('logAfterAdd after dispatch', function() { return logAfterAdd.join(','); });

var fwLogAfter = [];
fw.addEventListener('p3', function() { fwLogAfter.push('fw3'); });
fw.dispatchEvent(new Event('p3'));
ask('fwLogAfter direct', function() { return fwLogAfter.join(','); });
