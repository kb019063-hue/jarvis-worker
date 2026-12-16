function OUT(s) { console.log(s); }
// Controls for the legacy border/cellspacing hints needed by the second return.
// Each value is a separate reading so an unrelated width-rounding difference
// cannot mask a regression in height, cascade, or the following block.
var host = document.getElementById('host'), count = 0;
var attributes = ['', 'cellspacing="0"', 'cellspacing="7"', 'border="1"',
  'border="2" cellspacing="0"', 'border="1" bordercolor="red"', 'rules="all" border="2"'];
var tableStyles = ['', 'border-spacing:0', 'border-spacing:4px', 'border-spacing:revert',
  'border-spacing:revert-layer', 'border-spacing:var(--missing)', 'border-spacing:var(--missing, 3px)',
  'all:revert', 'border:0', 'border:3px solid blue', 'border-width:0', 'border-style:none',
  'border:revert', 'border:revert-layer', 'border-width:revert', 'border-style:revert',
  'border-top:revert', 'border-top-width:revert', 'border-spacing:initial', 'border-spacing:inherit',
  'border-spacing:unset', 'all:initial', 'all:revert-layer'];
var cellStyles = ['', 'style="border:0"', 'style="border:2px solid green"', 'style="border:revert"',
  'style="border-width:revert"', 'style="border-style:revert"', 'style="border-top:revert"',
  'style="border-top-width:revert"', 'style="all:revert"', 'style="padding:0"'];
attributes.forEach(function(a) {
  tableStyles.forEach(function(s) {
    cellStyles.forEach(function(c) {
      host.innerHTML = '<table ' + a + ' style="' + s + '"><tr><td ' + c +
        '>x</td></tr><tr></tr></table><div id=after></div>';
      var table = host.firstElementChild, cell = table.querySelector('td');
      var ts = getComputedStyle(table), cs = getComputedStyle(cell), rect = table.getBoundingClientRect();
      var values = [ts.borderSpacing, ts.borderTopWidth, ts.borderTopStyle, cs.borderTopWidth,
        cs.borderTopStyle, cs.paddingTop, rect.height, document.getElementById('after').offsetTop];
      values.forEach(function(value, i) { OUT(a + ' | ' + s + ' | ' + c + ' | ' + i + ' => ' + value); });
      count++;
    });
  });
});
OUT('end => ' + count);
