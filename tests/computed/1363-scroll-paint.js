function OUT(s) { console.log(s); }
// Chromium 158.0.8127.0, 23 December 2026: the rects a scroll offset moves -
// and the one box it must not move, a `position: fixed` child.
function bands(id, label) {
  const el = document.getElementById(id), r = el.getBoundingClientRect();
  OUT(label + ' id=' + id + ' rect=' + [r.left, r.top, r.right, r.bottom].join(',') +
      ' scrollTop=' + el.scrollTop);
}
const pad = document.getElementById('pad'); pad.scrollTop = 30;
bands('pad', 'padbox');
OUT('pad first content top=' + document.querySelector('#pad .content').getBoundingClientRect().top);
const outer = document.getElementById('outer'), inner = document.getElementById('inner');
outer.scrollTop = 30; inner.scrollTop = 20;
bands('outer', 'outer');
bands('inner', 'inner');
OUT('outer content top=' + document.querySelector('#outer #inner .content').getBoundingClientRect().top);
const nf = document.getElementById('nestedfix'); nf.scrollTop = 40;
bands('nestedfix', 'nf');
const abs = document.querySelectorAll('#nestedfix .content')[0];
const fix = document.querySelectorAll('#nestedfix .content')[1];
OUT('nf abs top=' + abs.getBoundingClientRect().top + ' fixed top=' + fix.getBoundingClientRect().top);
