function OUT(s) { console.log(s); }
// Repeat each lost `sc` fixture; keep parent scroll metrics and direct item
// geometry as separate question lines so the comparator cannot group losses
// away. The labels map every reading back to its exact `sc` question.
var host = document.getElementById('host');
var cases = [
  {
    key: 'sc hidden, flex column | a block of 30 by 120',
    html: '<div class="flex column" id="p"><div id="i" style="width:30px;height:120px"></div></div>',
    reads: [['i', 'offsetHeight']]
  },
  {
    key: 'sc hidden, flex column | a block of 150 by 120',
    html: '<div class="flex column" id="p"><div id="i" style="width:150px;height:120px"></div></div>',
    reads: [['i', 'offsetHeight']]
  },
  {
    key: 'sc hidden, flex column | a float left of 60 by 80',
    html: '<div class="flex column" id="p"><div id="i" style="float:left;width:60px;height:80px"></div></div>',
    reads: [['i', 'offsetHeight']]
  },
  {
    key: 'sc hidden, flex column | an inline-block of 60 by 80',
    html: '<div class="flex column" id="p"><span id="i" style="display:inline-block;width:60px;height:80px"></span></div>',
    reads: [['i', 'offsetHeight']]
  },
  {
    key: 'sc hidden, flex column | a hidden block of 150 by 120',
    html: '<div class="flex column" id="p"><div id="i" style="visibility:hidden;width:150px;height:120px"></div></div>',
    reads: [['i', 'offsetHeight']]
  },
  {
    key: 'sc hidden, flex column | two blocks of 30 by 30 with margins of 10px',
    html: '<div class="flex column" id="p"><div id="a" style="width:30px;height:30px;margin:10px"></div><div id="b" style="width:30px;height:30px;margin:10px"></div></div>',
    reads: [['a', 'offsetHeight'], ['b', 'offsetHeight']]
  },
  {
    key: 'sc hidden, flex column | a table of 150 by 80',
    html: '<div class="flex column" id="p"><table id="t" style="border-spacing:0;width:150px;height:80px"><tr><td style="padding:0"></td></tr></table></div>',
    reads: [['t', 'offsetHeight']]
  },
  {
    key: 'sc hidden, flex | a table of 150 by 80',
    html: '<div class="flex" id="p"><table id="t" style="border-spacing:0;width:150px;height:80px"><tr id="r"><td id="c" style="padding:0"></td></tr></table></div>',
    reads: [['t', 'offsetWidth'], ['r', 'offsetWidth'], ['c', 'offsetWidth']]
  }
];
for (var j = 0; j < cases.length; ++j) {
  var test = cases[j];
  host.innerHTML = test.html;
  var parent = document.getElementById('p');
  var key = test.key + ' | flex-control';
  OUT(key + ' parent.offsetWidth => ' + parent.offsetWidth);
  OUT(key + ' parent.offsetHeight => ' + parent.offsetHeight);
  OUT(key + ' parent.clientWidth => ' + parent.clientWidth);
  OUT(key + ' parent.clientHeight => ' + parent.clientHeight);
  OUT(key + ' parent.scrollWidth => ' + parent.scrollWidth);
  OUT(key + ' parent.scrollHeight => ' + parent.scrollHeight);
  for (var i = 0; i < test.reads.length; ++i) {
    var id = test.reads[i][0], property = test.reads[i][1];
    OUT(key + ' ' + id + '.' + property + ' => ' + document.getElementById(id)[property]);
  }
}
host.innerHTML = '';
OUT('flex-control the end => reached');
