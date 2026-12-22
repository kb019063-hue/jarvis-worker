function OUT(s) { console.log(s); }
var f = document.createElement('iframe');
document.body.appendChild(f);
var fd = f.contentDocument;
f.remove();
try {
  var ret = fd.open();
  OUT('fd.open after remove => ' + (ret === fd ? 'same doc' : typeof ret));
} catch (e) {
  OUT('fd.open after remove => THROW ' + e.name);
}
try {
  fd.write('<span id="w">hi</span>');
  fd.close();
  OUT('fd.write after remove => ' + Boolean(fd.getElementById('w')));
} catch (e) {
  OUT('fd.write after remove => THROW ' + e.name);
}
