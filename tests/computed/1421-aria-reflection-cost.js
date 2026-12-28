// Focused accepted-work cost, separate from the reference-browser fixture.
// Three short batches, main measured twice; no equal-work speedup claim.
for (var mode=0;mode<2;mode++) {
  var el=document.createElement('div');
  el.setAttribute('aria-label','seed');
  for (var batch=0;batch<3;batch++) {
    gc();
    var sum=0, start=Date.now();
    for (var i=0;i<2000;i++) {
      if(mode===0) el.setAttribute('aria-label','batch label');
      else el.ariaLabel='batch label';
      sum+=el.getAttribute('aria-label').length;
    }
    console.log('mode='+mode+' batch='+batch+' sum='+sum+' ms='+(Date.now()-start));
  }
}
