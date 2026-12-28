function OUT(s) { console.log(s); }
function ask(k, f) { try { OUT(k + ' => ' + String(f())); } catch (e) { OUT(k + ' => throw ' + e.name); } }
var n = document.createElement('iframe');
document.body.appendChild(n);
var nd = n.contentDocument, nw = n.contentWindow;
var nel = nd.createElement('em');
nd.body.appendChild(nel);
n.src = 'about:blank';
ask('initDoc !== new doc', function() { return n.contentDocument !== nd; });
ask('initDoc.defaultView', function() { return nd.defaultView === null ? 'null' : typeof nd.defaultView; });
ask('initDoc.location', function() { return nd.location === null ? 'null' : typeof nd.location; });
ask('initEl.ownerDocument === initDoc', function() { return nel.ownerDocument === nd; });
ask('contentWindow === nw', function() { return n.contentWindow === nw; });
ask('nw.document is contentDocument', function() { return nw.document === n.contentDocument; });
ask('nw.closed', function() { return nw.closed; });
ask('nw.length', function() { return nw.length; });
