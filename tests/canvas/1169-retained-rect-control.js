function OUT(s) { console.log(s); }
// Separate, unchanged-operation control for the broader retained-path task.
// moveTo/lineTo must pass their own pages without any lifecycle exemption.
['html','off'].forEach(function(kind){
 var f=document.createElement('iframe');document.body.appendChild(f);var w=f.contentWindow;
 var x=kind==='html'?w.document.createElement('canvas').getContext('2d'):new w.OffscreenCanvas(32,32).getContext('2d');
 var rect=x.rect,probe=x.isPointInStroke;f.remove();rect.call(x,2,2,4,4);
 OUT(kind+' saved rect path => '+probe.call(x,4,2));
});
OUT('retained rect control end => reached');
