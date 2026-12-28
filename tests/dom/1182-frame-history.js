function OUT(s) { console.log(s); }
function ask(k, f) {
  try { OUT(k + ' => ' + JSON.stringify(f())); }
  catch (e) { OUT(k + ' => THROW ' + e.name); }
}
var f = document.createElement('iframe');
document.body.appendChild(f);
var fw = f.contentWindow;
var fh = fw.history;
f.remove();
ask('fh.length', function() { return fh.length; });
ask('fh.state', function() { return fh.state; });
ask('fh.scrollRestoration', function() { return fh.scrollRestoration; });
ask('fh.pushState', function() { fh.pushState({}, '', '#a'); return 'ok'; });
ask('fh.replaceState', function() { fh.replaceState({}, '', '#a'); return 'ok'; });
ask('fh.back', function() { fh.back(); return 'ok'; });
