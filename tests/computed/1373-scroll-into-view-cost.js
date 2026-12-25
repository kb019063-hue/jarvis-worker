// Run with: build/litebird --run-script this-file 1373-scroll-into-view.html
// Short allocation batches; compare a saved main binary twice with the fix.
var host = document.createElement('div');
host.innerHTML = '<div id="port" style="position:relative;width:100px;height:80px;overflow:hidden"><div style="position:relative;width:400px;height:380px"><div id="target" style="position:absolute;left:160px;top:150px;width:30px;height:20px"></div></div></div>';
document.body.appendChild(host);
var port = host.querySelector('#port'), target = host.querySelector('#target');
for (var kind = 0; kind < 3; kind++) {
 for (var batch = 0; batch < 3; batch++) {
  port.scrollLeft=0; port.scrollTop=0;
  gc(); var sum=0, began=Date.now();
  for (var i = 0; i < 500; i++) {
   if (kind === 0) sum += target.getBoundingClientRect().width;
   else {
    if (kind === 1) {port.scrollLeft=0;port.scrollTop=0;}
    target.scrollIntoView({behavior:'instant'});
    sum += port.scrollLeft+port.scrollTop;
   }
  }
  console.log('case='+kind+' batch='+batch+' sum='+sum+' ms='+(Date.now()-began));
 }
}
host.remove();
