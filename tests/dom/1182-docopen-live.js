function OUT(s) { console.log(s); }
function ask(k, f) { try { OUT(k + ' => ' + String(f())); } catch (e) { OUT(k + ' => throw ' + e.name); } }
ask('live open returns', function() { return document.open() === document ? 'same doc' : 'other'; });
ask('live write works', function() { document.write('<b>x</b>'); return document.body.innerHTML.indexOf('b') !== -1; });
var f = document.createElement('iframe'); document.body.appendChild(f);
var fd = f.contentDocument;
f.remove();
ask('removed open type', function() { return typeof fd.open; });
ask('removed open call', function() { return fd.open() === fd ? 'same doc' : String(fd.open()); });
ask('removed write call', function() { fd.write('<i>y</i>'); return fd.body.innerHTML.indexOf('i') !== -1; });
