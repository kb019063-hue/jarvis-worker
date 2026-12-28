function OUT(s) { console.log(s); }
function ask(k, f) { try { OUT(k + ' => ' + String(f())); } catch (e) { OUT(k + ' => throw ' + e.name); } }

// Control 1: local (parent realm) closePath called on removed frame's HTML canvas context on unmodified main
var f1 = document.createElement('iframe'); document.body.appendChild(f1); var w1 = f1.contentWindow;
var x1 = w1.document.createElement('canvas').getContext('2d');
var stroke1 = x1.isPointInStroke;
x1.moveTo(2, 2); x1.lineTo(14, 2); x1.lineTo(14, 14);
f1.remove();
ask('control local closePath result', function() { return CanvasRenderingContext2D.prototype.closePath.call(x1); });
ask('control after local closePath isPointInStroke', function() { return stroke1.call(x1, 8, 8); });

// Control 2: closePath called before frame removal, isPointInStroke called after frame removal on unmodified main
var f2 = document.createElement('iframe'); document.body.appendChild(f2); var w2 = f2.contentWindow;
var x2 = w2.document.createElement('canvas').getContext('2d');
var stroke2 = x2.isPointInStroke, probe2 = x2.isPointInPath;
x2.moveTo(2, 2); x2.lineTo(14, 2); x2.lineTo(14, 14); x2.closePath();
f2.remove();
ask('control closed before remove isPointInStroke', function() { return stroke2.call(x2, 8, 8); });
ask('control closed before remove isPointInPath', function() { return probe2.call(x2, 12, 4); });
ask('control local getLineDash after remove', function() {
  var f3 = document.createElement('iframe'); document.body.appendChild(f3); var w3 = f3.contentWindow;
  var x3 = w3.document.createElement('canvas').getContext('2d'); x3.setLineDash([3, 7]); f3.remove();
  return CanvasRenderingContext2D.prototype.getLineDash.call(x3).join(',');
});
