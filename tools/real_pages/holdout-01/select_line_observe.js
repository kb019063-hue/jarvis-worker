function OUT(s) { console.log(s); }
function box(id) {
  var r = document.getElementById(id).getBoundingClientRect();
  return [r.left, r.top, r.width, r.height];
}
function row(name, hasSelect) {
  var control = box(name + '-control'), marker = box(name + '-marker');
  var a = box(name + '-control-label'), b = box(name + '-marker-label');
  OUT(name + ' paragraph => ' + JSON.stringify([control[2],control[3],marker[2],marker[3]]));
  OUT(name + ' label => ' + JSON.stringify([a[0]-control[0],a[1]-control[1],a[2],a[3],b[0]-marker[0],b[1]-marker[1],b[2],b[3]]));
  if (hasSelect) {
    a = box(name + '-control-select'); b = box(name + '-marker-select');
    OUT(name + ' select => ' + JSON.stringify([a[0]-control[0],a[1]-control[1],a[2],a[3],b[0]-marker[0],b[1]-marker[1],b[2],b[3]]));
  }
  var m = box(name + '-baseline');
  OUT(name + ' marker => ' + JSON.stringify([m[1]-marker[1],m[2],m[3]]));
}
row('default',true); row('margin',true); row('align',true); row('both',true); row('text',false);
