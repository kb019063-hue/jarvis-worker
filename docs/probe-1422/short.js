function OUT(s) { console.log(s); }
var cases = [
  ['small', 'font:16px/8px monospace', '<span style="font-size:10px">x</span>'],
  ['same', 'font:16px/8px monospace', '<span style="font-size:16px">x</span>'],
  ['large', 'font:16px/8px monospace', '<span style="font-size:20px">x</span>'],
  ['tiny', 'font:16px/8px monospace', '<span style="font-size:8px">x</span>'],
  ['middle', 'font:16px/8px monospace', '<span style="font-size:12px">x</span>'],
  ['own12', 'font:16px/8px monospace', '<span style="font-size:10px;line-height:12px">x</span>'],
  ['own0', 'font:16px/8px monospace', '<span style="font-size:10px;line-height:0">x</span>'],
  ['block', 'font:16px/8px monospace', '<div style="font-size:10px">x</div>'],
  ['atomic', 'font:16px/8px monospace', '<span style="display:inline-block;font-size:10px">x</span>'],
  ['parent0', 'font:16px/0px monospace', '<span style="font-size:10px">x</span>'],
  ['parent0same', 'font:16px/0px monospace', '<span style="font-size:16px">x</span>'],
  ['parent1', 'font:16px/1px monospace', '<span style="font-size:10px">x</span>']
];
for (var i=0; i<cases.length; i++) {
  var d=document.createElement('div');
  d.setAttribute('style',cases[i][1]); d.innerHTML=cases[i][2]; document.body.appendChild(d);
  OUT(cases[i][0]+' => '+d.getBoundingClientRect().height.toFixed(3));
}
