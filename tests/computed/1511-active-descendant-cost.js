function OUT(s) { console.log(s); }
// Raw before/after costs: the old property is an expando, not equivalent work.
var box1511 = document.createElement('div'); document.body.appendChild(box1511);
var source1511 = document.createElement('div'), target1511 = document.createElement('div');
box1511.appendChild(source1511); box1511.appendChild(target1511); target1511.id = 'cost-target';
for (var batch1511 = 0; batch1511 < 3; ++batch1511) {
  var start1511 = performance.now();
  for (var i1511 = 0; i1511 < 2000; ++i1511) { source1511.ariaActiveDescendantElement = target1511; source1511.ariaActiveDescendantElement; }
  OUT('explicit write/read ' + batch1511 + ' => ' + (performance.now() - start1511));
  source1511.ariaActiveDescendantElement = null; source1511.setAttribute('aria-activedescendant', 'cost-target');
  start1511 = performance.now();
  for (var j1511 = 0; j1511 < 2000; ++j1511) source1511.ariaActiveDescendantElement;
  OUT('id read ' + batch1511 + ' => ' + (performance.now() - start1511));
  start1511 = performance.now();
  for (var k1511 = 0; k1511 < 2000; ++k1511) { source1511.ariaLabel = 'label'; source1511.ariaLabel; }
  OUT('unchanged string reflection ' + batch1511 + ' => ' + (performance.now() - start1511));
  if (typeof gc === 'function') gc();
}
