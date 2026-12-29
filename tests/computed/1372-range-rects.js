function OUT(s) { console.log(s); }
// Phase 1372: a range's rects, CSSOM View §4. The engine's face metrics are
// DejaVu's hundredths of a pixel where Chromium's are whole pixels, so every
// number below is rounded to the whole pixel a reader would see; the phase's
// suite pins the exact ones on patched faces (26/30/34 px a glyph).
function q(question, answer) { OUT(question + ' => ' + answer); }
function px(v) { return Math.round(v); }
function fmt(r) { return [px(r.x), px(r.y), px(r.width), px(r.height)].join(','); }
function rects(label, range) {
  var list = range.getClientRects(), out = [];
  for (var i = 0; i < list.length; i++) out.push(fmt(list[i]));
  q(label + ' count', list.length);
  q(label + ' rects', out.join(' | '));
  q(label + ' bbox', fmt(range.getBoundingClientRect()));
}
var t1 = document.getElementById('p1').firstChild;
var t3 = document.getElementById('p3').firstChild;
var r = document.createRange();
r.setStart(t1, 0); r.setEnd(t1, 11); rects('one line', r);
r = document.createRange(); r.setStart(t1, 6); r.setEnd(t1, 11); rects('suffix', r);
r = document.createRange(); r.setStart(t1, 3); r.setEnd(t1, 3); rects('caret', r);
r = document.createRange(); r.setStart(t1, 0); r.setEnd(t3, 5); rects('three blocks', r);
r = document.createRange(); r.setStart(t1, 2); r.setEnd(t3, 0); rects('ends in element', r);
var sp = document.getElementById('sp').firstChild;
r = document.createRange(); r.setStart(sp, 0); r.setEnd(sp, 4); rects('inside span', r);
var p3 = document.getElementById('p3');
r = document.createRange(); r.setStart(p3, 0); r.setEnd(p3, 0); rects('empty element', r);
var holder = document.createElement('div');
holder.innerHTML = '<p style="font:20px monospace">xyz</p>';
var tn = holder.querySelector('p').firstChild;
r = document.createRange(); r.setStart(tn, 0); r.setEnd(tn, 3); rects('detached', r);
var sc = document.getElementById('sc');
sc.scrollTop = 40;
var s1 = document.getElementById('s1').firstChild;
r = document.createRange(); r.setStart(s1, 0); r.setEnd(s1, 5); rects('scrolled', r);
var tr = document.getElementById('rtl').firstChild;
r = document.createRange(); r.setStart(tr, 0); r.setEnd(tr, 7); rects('rtl all', r);
r = document.createRange(); r.setStart(tr, 0); r.setEnd(tr, 3); rects('rtl first word', r);
r = document.createRange(); r.setStart(tr, 4); r.setEnd(tr, 4); rects('rtl caret', r);
// The list is a DOMRectList whose members are ordinary DOMRects.
var one = document.createRange();
one.setStart(t1, 0); one.setEnd(t1, 1);
var list = one.getClientRects();
q('item is DOMRect', list[0] instanceof DOMRect);
q('item top', px(list[0].top) + ',' + px(list[0].right) + ',' + px(list[0].bottom) + ',' + px(list[0].left));
q('bbox links', px(one.getBoundingClientRect().left) + ',' + px(one.getBoundingClientRect().right));
