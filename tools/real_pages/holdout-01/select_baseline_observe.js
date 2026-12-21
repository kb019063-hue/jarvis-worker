function OUT(s) { console.log(s); }
function box(id) {
  var r = document.getElementById(id).getBoundingClientRect();
  return [r.left, r.top, r.width, r.height];
}
function row(name, hasSelect) {
  var control = box(name + '-control');
  var marker = box(name + '-marker');
  var a = box(name + '-control-label');
  var b = box(name + '-marker-label');
  OUT(name + ' paragraph => ' + JSON.stringify([control[2], control[3], marker[2], marker[3]]));
  OUT(name + ' label => ' + JSON.stringify([a[0]-control[0], a[1]-control[1], a[2], a[3], b[0]-marker[0], b[1]-marker[1], b[2], b[3]]));
  if (hasSelect) {
    a = box(name + '-control-select'); b = box(name + '-marker-select');
    OUT(name + ' select => ' + JSON.stringify([a[0]-control[0], a[1]-control[1], a[2], a[3], b[0]-marker[0], b[1]-marker[1], b[2], b[3]]));
  }
  var mark = box(name + '-baseline');
  OUT(name + ' baseline => ' + JSON.stringify([mark[1]-marker[1], mark[2], mark[3]]));
}
row('blank', true);
row('text', false);
row('filled', true);
var sel = document.getElementById('blank-control-select');
var style = getComputedStyle(sel);
OUT('select computed => ' + JSON.stringify([style.verticalAlign, style.marginTop, style.height, style.lineHeight, style.fontSize]));
