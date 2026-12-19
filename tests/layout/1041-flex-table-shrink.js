function OUT(s) { console.log(s); }
// Vary only the table's flex shrink/containing context and read the parent,
// table, row, and cell separately to localize the overflow-width difference.
var host = document.getElementById('host');
var cases = [
  ['row flex, default shrink', '<div id="p" style="display:flex;width:100px;height:50px;overflow:hidden"><table id="t" style="border-spacing:0;width:150px;height:80px"><tr id="r"><td id="c" style="padding:0"></td></tr></table></div>'],
  ['row flex, shrink 1 explicit', '<div id="p" style="display:flex;width:100px;height:50px;overflow:hidden"><table id="t" style="border-spacing:0;width:150px;height:80px;flex-shrink:1"><tr id="r"><td id="c" style="padding:0"></td></tr></table></div>'],
  ['row flex, shrink 0', '<div id="p" style="display:flex;width:100px;height:50px;overflow:hidden"><table id="t" style="border-spacing:0;width:150px;height:80px;flex-shrink:0"><tr id="r"><td id="c" style="padding:0"></td></tr></table></div>'],
  ['block flow, width 100 parent', '<div id="p" style="width:100px;height:50px;overflow:hidden"><table id="t" style="border-spacing:0;width:150px;height:80px"><tr id="r"><td id="c" style="padding:0"></td></tr></table></div>'],
  ['row flex, table width 100', '<div id="p" style="display:flex;width:100px;height:50px;overflow:hidden"><table id="t" style="border-spacing:0;width:100px;height:80px"><tr id="r"><td id="c" style="padding:0"></td></tr></table></div>']
];
for (var i = 0; i < cases.length; ++i) {
  host.innerHTML = cases[i][1];
  var p = document.getElementById('p'), t = document.getElementById('t');
  var r = document.getElementById('r'), c = document.getElementById('c');
  var key = 'fx-table-matrix ' + cases[i][0] + ' | ';
  OUT(key + 'parent.scrollWidth => ' + p.scrollWidth);
  OUT(key + 'parent.scrollHeight => ' + p.scrollHeight);
  OUT(key + 'table.offsetWidth => ' + t.offsetWidth);
  OUT(key + 'table.scrollWidth => ' + t.scrollWidth);
  OUT(key + 'row.offsetWidth => ' + r.offsetWidth);
  OUT(key + 'cell.offsetWidth => ' + c.offsetWidth);
}
host.innerHTML = '';
OUT('fx-table-matrix the end => reached');
