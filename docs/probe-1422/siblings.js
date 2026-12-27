function OUT(s) { console.log(s); }
var cases = [
  ['exact', '<span style="font:20px/24px monospace">A</span><span>one</span>'],
  ['small-first', '<span style="font:10px/12px monospace">A</span><span>one</span>'],
  ['short-parent', '<span style="font:20px/8px monospace">A</span><span style="font:10px/8px monospace">one</span>']
];
var out = [];
for (var i = 0; i < cases.length; i++) {
  var d = document.createElement('div');
  d.setAttribute('style', 'margin:0');
  d.innerHTML = cases[i][1];
  document.body.appendChild(d);
  var dr = d.getBoundingClientRect();
  var spans = d.querySelectorAll('span');
  var values = [];
  for (var j = 0; j < spans.length; j++) {
    var r = spans[j].getBoundingClientRect();
    values.push('span' + j + '=top:' + (r.top - dr.top).toFixed(3) + ',h:' + r.height.toFixed(3));
  }
  out.push(cases[i][0] + ' => h:' + dr.height.toFixed(3) + ' ' + values.join(' '));
}
OUT(out.join('\n'));
