function OUT(s) { console.log(s); }
for (var i = 1; i <= 8; i++) {
  var el = document.getElementById('e' + i);
  OUT('e' + i + ' = ' + getComputedStyle(el).content);
}
var d = document.createElement('div');
d.style.content = 'url(https://a.test/a\\ b.png)';
OUT('set = ' + d.style.content);
