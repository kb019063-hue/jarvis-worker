function OUT(s) { console.log(s); }
function answer1523(callback) {
  try { var x = callback(); return x === null ? 'null' : typeof x; }
  catch (e) { return e.name + (e.message === 'mine' ? ':mine' : ''); }
}
var words1523 = ['2d','2D','2d ',' 2d','webgl','WEBGL','webgl2','experimental-webgl','bitmaprenderer','webgpu','unknown','', 'null', 'undefined'];
words1523.forEach(function(word) {
  var c = new OffscreenCanvas(3, 2);
  OUT('offscreen ' + JSON.stringify(word) + ' => ' + answer1523(function(){return c.getContext(word)}));
});
var c1523 = new OffscreenCanvas(3,2);
OUT('missing => ' + answer1523(function(){ return c1523.getContext(); }));
OUT('undefined => ' + answer1523(function(){ return c1523.getContext(undefined); }));
OUT('null => ' + answer1523(function(){ return c1523.getContext(null); }));
OUT('number => ' + answer1523(function(){ return c1523.getContext(12); }));
OUT('symbol => ' + answer1523(function(){ return c1523.getContext(Symbol('2d')); }));
var calls1523=0;
OUT('object valid => ' + answer1523(function(){return new OffscreenCanvas(3,2).getContext({toString:function(){calls1523++;return '2d'}})}));
OUT('object valid conversions => ' + calls1523);
calls1523=0;
OUT('object invalid => ' + answer1523(function(){return c1523.getContext({toString:function(){calls1523++;return 'wrong'}})}));
OUT('object invalid conversions => ' + calls1523);
OUT('conversion throws => ' + answer1523(function(){return c1523.getContext({toString:function(){throw new Error('mine')}})}));
var old1523 = new OffscreenCanvas(3,2); var context1523=old1523.getContext('2d');
OUT('same 2d => ' + (context1523 === old1523.getContext('2d')));
OUT('other valid after 2d => ' + answer1523(function(){return old1523.getContext('webgl')}));
OUT('invalid after 2d => ' + answer1523(function(){return old1523.getContext('no')}));
var html1523 = document.createElement('canvas');
OUT('HTML unknown remains string => ' + answer1523(function(){return html1523.getContext('no')}));
OUT('HTML empty remains string => ' + answer1523(function(){return html1523.getContext('')}));
