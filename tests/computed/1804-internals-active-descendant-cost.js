function OUT(s) { console.log(s); }
class CostHost1804 extends HTMLElement {}
customElements.define('cost-active-default-1804', CostHost1804);
var host1804 = new CostHost1804(); document.body.appendChild(host1804);
var i1804 = host1804.attachInternals(), a1804 = document.createElement('div'), b1804 = document.createElement('div');
document.body.appendChild(a1804); document.body.appendChild(b1804);
for (var batch1804 = 0; batch1804 < 3; batch1804++) {
  var t1804 = performance.now();
  for (var n1804 = 0; n1804 < 2000; n1804++) { i1804.ariaActiveDescendantElement = n1804 % 2 ? a1804 : b1804; i1804.ariaActiveDescendantElement; }
  OUT('internals default write/read ' + batch1804 + ' => ' + (performance.now() - t1804));
  t1804 = performance.now();
  for (var p1804 = 0; p1804 < 2000; p1804++) { host1804.ariaActiveDescendantElement = p1804 % 2 ? a1804 : b1804; host1804.ariaActiveDescendantElement; }
  OUT('host reference control ' + batch1804 + ' => ' + (performance.now() - t1804));
  t1804 = performance.now();
  for (var q1804 = 0; q1804 < 2000; q1804++) { i1804.ariaLabel = 'label'; i1804.ariaLabel; }
  OUT('internals string control ' + batch1804 + ' => ' + (performance.now() - t1804));
  if (typeof gc === 'function') gc();
}
