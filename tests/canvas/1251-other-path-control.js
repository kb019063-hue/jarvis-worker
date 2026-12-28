function OUT(s) { console.log(s); }
['html','off'].forEach(function(kind){
 ['arc','quadraticCurveTo'].forEach(function(method){
  var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');
  x.moveTo(2,2);var fn=x[method],probe=x.isPointInStroke;f.remove();
  if(method==='arc')fn.call(x,8,8,6,0,Math.PI*2);else fn.call(x,2,2,14,14);
  OUT(kind+' saved '+method+' => '+probe.call(x,method==='arc'?14:8,8));
 });
});
OUT('other path control end => reached');
