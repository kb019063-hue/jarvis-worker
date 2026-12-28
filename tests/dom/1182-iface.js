function OUT(s) { console.log(s); }
function ask(k, f) { try { OUT(k + ' => ' + String(f())); } catch (e) { OUT(k + ' => throw ' + e.name); } }
var f = document.createElement('iframe'); document.body.appendChild(f);
var fw = f.contentWindow;
var savedDE = fw.DOMException;
var savedClosure = fw.eval('function cl(){return "closure-ok";} cl');
f.remove();
ask('typeof fw.DOMException after', function() { return typeof fw.DOMException; });
ask('typeof fw.Event after', function() { return typeof fw.Event; });
ask('typeof fw.Node after', function() { return typeof fw.Node; });
ask('typeof fw.Object after', function() { return typeof fw.Object; });
ask('typeof fw.Array after', function() { return typeof fw.Array; });
ask('typeof fw.document after', function() { return typeof fw.document; });
ask('new saved DOMException', function() { var e = new savedDE('m', 'InvalidStateError'); return e.name; });
ask('saved closure call', function() { return savedClosure(); });
ask('fw.eval after', function() { return fw.eval('2+3'); });
ask('fw.console.log type', function() { return typeof fw.console.log; });
ask('fw.alert type', function() { return typeof fw.alert; });
ask('fw.setTimeout type', function() { return typeof fw.setTimeout; });
