function OUT(s) { console.log(s); }
// ref1160, for #1160: the row-85 questions on exact markup -- an inline
// element that is a child of a flex container, its rectangle, offsets,
// getClientRects and computed display; the controls main has right.
document.body.setAttribute('style', 'margin:0');
function el(tag, style, text, id) {
  var e = document.createElement(tag);
  if (style) e.setAttribute('style', style);
  if (id) e.setAttribute('id', id);
  if (text !== undefined) e.textContent = text;
  return e;
}
function r(id) { var b = document.getElementById(id).getBoundingClientRect();
  return Math.round(b.left*10)/10 + ' ' + Math.round(b.top*10)/10 + ' ' + Math.round(b.width*10)/10 + ' ' + Math.round(b.height*10)/10; }
function d(id) { return getComputedStyle(document.getElementById(id)).display; }
function o(id) { var e = document.getElementById(id); return e.offsetWidth + 'x' + e.offsetHeight + '+' + e.offsetLeft + '+' + e.offsetTop; }

var nav1 = el('div', 'display:flex', undefined, 'nav1'); nav1.appendChild(el('span', undefined, 'logo', 's1')); document.body.appendChild(nav1);
var outer = el('div', 'display:flex'); var nav2 = el('div', 'display:flex', undefined, 'nav2'); nav2.appendChild(el('span', undefined, 'logo', 's2')); outer.appendChild(nav2); outer.appendChild(el('div', 'height:40px', 'tall')); document.body.appendChild(outer);
var nav3 = el('div', 'display:flex', undefined, 'nav3'); nav3.appendChild(el('a', undefined, 'one', 'a1')); nav3.appendChild(el('a', undefined, 'two', 'a2')); var wrap3 = el('div', 'display:flex'); wrap3.appendChild(nav3); document.body.appendChild(wrap3);
var nav4 = el('div', 'display:flex', undefined, 'nav4'); nav4.appendChild(el('b', undefined, 'bold', 'b1')); nav4.appendChild(el('i', undefined, 'it', 'i1')); nav4.appendChild(el('em', undefined, 'em', 'e1')); var wrap4 = el('div', 'display:flex'); wrap4.appendChild(nav4); document.body.appendChild(wrap4);
var nav5 = el('div', 'display:inline-flex', undefined, 'nav5'); nav5.appendChild(el('span', undefined, 'inline', 's5')); document.body.appendChild(nav5);
var g1 = el('div', 'display:grid', undefined, 'g1'); g1.appendChild(el('span', undefined, 'gridspan', 'gs')); document.body.appendChild(g1);
// controls
var c1 = el('div', 'display:flex'); c1.appendChild(el('div', undefined, 'divitem', 'divitem')); c1.appendChild(el('span', 'display:block', 'blkspan', 'blk')); document.body.appendChild(c1);
var c2 = el('div', 'display:flex'); var bi = el('div', undefined, undefined, 'blockitem'); bi.appendChild(el('span', undefined, 'inner', 'inner')); c2.appendChild(bi); document.body.appendChild(c2);
var c3 = el('div'); c3.appendChild(el('span', undefined, 'plain', 'plainspan')); document.body.appendChild(c3);
var c4 = el('div', 'display:flex'); c4.appendChild(el('span', 'position:absolute', 'abs', 'oo')); document.body.appendChild(c4);
var c5 = el('div', 'display:flex'); c5.appendChild(el('span', 'float:left', 'flo', 'flo')); document.body.appendChild(c5);
var c6 = el('div', 'display:flex'); c6.appendChild(el('span', 'display:inline-block', 'ib', 'ib')); document.body.appendChild(c6);
var c7 = el('div', 'display:flex'); c7.appendChild(el('span', undefined, 'x', 'sib1')); c7.appendChild(el('span', undefined, 'y', 'sib2')); document.body.appendChild(c7);

OUT('1160 s1 rect => ' + r('s1'));
OUT('1160 s1 off => ' + o('s1'));
OUT('1160 s1 display => ' + d('s1'));
OUT('1160 s1 rects => ' + document.getElementById('s1').getClientRects().length);
OUT('1160 s2 rect => ' + r('s2'));
OUT('1160 s2 display => ' + d('s2'));
OUT('1160 a1 rect => ' + r('a1'));
OUT('1160 a2 rect => ' + r('a2'));
OUT('1160 a2 beside a1 => ' + (document.getElementById('a2').getBoundingClientRect().left >= document.getElementById('a1').getBoundingClientRect().right));
OUT('1160 b1 rect => ' + r('b1'));
OUT('1160 i1 rect => ' + r('i1'));
OUT('1160 e1 rect => ' + r('e1'));
OUT('1160 s5 rect => ' + r('s5'));
OUT('1160 s5 display => ' + d('s5'));
OUT('1160 gs rect => ' + r('gs'));
OUT('1160 gs display => ' + d('gs'));
OUT('1160 divitem rect => ' + r('divitem'));
OUT('1160 divitem display => ' + d('divitem'));
OUT('1160 blk rect => ' + r('blk'));
OUT('1160 blk display => ' + d('blk'));
OUT('1160 inner rect => ' + r('inner'));
OUT('1160 inner display => ' + d('inner'));
OUT('1160 plainspan rect => ' + r('plainspan'));
OUT('1160 plainspan display => ' + d('plainspan'));
OUT('1160 oo rect => ' + r('oo'));
OUT('1160 oo display => ' + d('oo'));
OUT('1160 flo display => ' + d('flo'));
OUT('1160 ib rect => ' + r('ib'));
OUT('1160 ib display => ' + d('ib'));
OUT('1160 sib1 rect => ' + r('sib1'));
OUT('1160 sib2 rect => ' + r('sib2'));
OUT('1160 s1 inside nav1 => ' + (function () { var c = document.getElementById('nav1').getBoundingClientRect(), b = document.getElementById('s1').getBoundingClientRect(); return b.left >= c.left && b.right <= c.right && b.top >= c.top && b.bottom <= c.bottom; })());
OUT('1160 the end => reached');
