function OUT(s) { console.log(s); }
['html','off'].forEach(function(kind){
 ['arcTo','ellipse','roundRect'].forEach(function(method){
  var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow,x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');
  x.moveTo(2,2);var fn=x[method],probe=x.isPointInStroke;f.remove();
  if(method==='arcTo')fn.call(x,14,2,14,14,4);else if(method==='ellipse')fn.call(x,8,8,6,6,0,0,Math.PI*2);else fn.call(x,2,2,8,8,2);
  OUT(kind+' saved '+method+' => '+probe.call(x,method==='ellipse'?14:6,method==='ellipse'?8:2));
 });
});
OUT('other path control end => reached');
