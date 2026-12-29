function OUT(s) { console.log(s); }
var out = [];
function add(label, parent, child) {
  var d=document.createElement('div'); d.setAttribute('style',parent); d.innerHTML=child; document.body.appendChild(d);
  var dr=d.getBoundingClientRect(), s=d.querySelector('span'), sr=s && s.getBoundingClientRect();
  out.push(label+' => '+dr.height.toFixed(3)+(sr?' top='+(sr.top-dr.top).toFixed(3)+' sh='+sr.height.toFixed(3):''));
}
for (var l of [0, 1, 4, 8, 10, 12, 16, 20, 24, 30]) {
  add('control-l'+l, 'font:16px/'+l+'px monospace', 'x');
  for (var f of [8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 20, 24, 32]) {
    add('l'+l+'-f'+f, 'font:16px/'+l+'px monospace', '<span style="font-size:'+f+'px">x</span>');
  }
}
OUT(out.join('\n'));
