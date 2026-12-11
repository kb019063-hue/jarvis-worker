#!/usr/bin/env python3
"""Compare SVG getCTM() and getScreenCTM() against pinned headless Chromium.

`SVGGraphicsElement.getCTM()` (SVG 2 §5.13.4) is the matrix from an element's
own user space to the viewport coordinate system of its nearest `<svg>`
ancestor, and `getScreenCTM()` is the same matrix with the viewport's place on
the page folded in. This engine answered neither: every call threw
`TypeError: getCTM is not a function`, and `typeof SVGMatrix` was `undefined`.
This script exists to keep that from coming back.

jsdom has no `getCTM()` at all -- it answers `undefined` on an `SVGElement` --
so the reference is Chromium, and the things Chromium settles that the prose
does not are probed deliberately:

  * an element's own `transform` is *included* in its `getCTM()`, though
    §5.13.4 reads as though it were excluded;
  * a quarter turn is exact ([0,1,-1,0] for rotate(90)) while rotate(89.9999)
    keeps its 1.7e-6, so the axis-aligned case is special and no tolerance is;
  * a nested `<svg>` is a viewport `getCTM()` stops at, while
    `getScreenCTM()` folds every viewport on the way out in;
  * the matrix's five methods (`inverse`, `multiply`, `translate`, `scale`,
    `rotate`) post-multiply through plain trigonometry -- no snap to exact
    zeroes -- and a singular inverse throws `InvalidStateError`.

Install the browser once as in the phase document, then run this script. The
reference and Litebird execute the same independent page script; mismatches are
printed individually, and any mismatch makes the exit status nonzero.

Usage:
    python3 tools/conformance/verify_svg_ctm.py [--binary PATH]
"""

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/reference'))
from diff_reference import reference_root              # noqa: E402  the Chromium installer

HTML = '''<!doctype html><svg id="s" width="200" height="100" viewBox="0 0 20 10">
  <g id="g" transform="translate(5,5) scale(2)">
    <rect id="r" x="1" y="2" width="3" height="4"/>
    <g id="nest" transform="rotate(90)"><rect id="r2" width="1" height="1"/></g>
    <g id="mx" transform="matrix(1,2,3,4,5,6)"><rect width="1" height="1"/></g>
  </g>
  <rect id="skew" width="10" height="10" transform="skewX(20)"/>
  <rect id="skewy" width="10" height="10" transform="skewY(20)"/>
</svg>
<svg id="stretch" width="400" height="100" viewBox="0 0 20 10"><g id="stretchg" transform="translate(1,2)"><rect width="1" height="1"/></g></svg>
<svg id="none" width="400" height="100" viewBox="0 0 20 10" preserveAspectRatio="none"><g id="noneg" transform="translate(1,2)"><rect width="1" height="1"/></g></svg>
<svg id="meet" width="400" height="200" viewBox="0 0 100 100" preserveAspectRatio="xMidYMid meet"><g id="meetg"><rect width="1" height="1"/></g></svg>
<svg id="slice" width="400" height="100" viewBox="0 0 100 100" preserveAspectRatio="xMaxYMax slice"><g id="sliceg"><rect width="1" height="1"/></g></svg>
<svg id="offset" width="200" height="100" viewBox="10 20 20 10"><g id="offsetg"><rect width="1" height="1"/></g></svg>
<svg id="turns" width="1000" height="1000"></svg>
<svg id="no" width="200" height="100" viewBox="0 0 100 50"><svg id="ni" x="10" y="10" width="50" height="25" viewBox="0 0 10 5"><rect id="nr" width="1" height="1"/><g id="ng" transform="translate(2,3)"><rect id="ntr" width="1" height="1"/></g></svg></svg>
<svg id="po" width="100" height="100"><svg id="pi" x="30" y="40" width="17" height="17"><rect id="pr" x="1" y="2" width="10" height="10"/><rect id="prr" x="1" y="2" width="10" height="10" transform="rotate(45)"/><g id="pg" transform="translate(5,6)"><rect width="4" height="4"/></g></svg><rect id="pd" x="5" y="5" width="4" height="4" style="display:none"/><rect id="pda" x="5" y="12" width="4" height="4" display="none"/><g style="display:none"><rect id="pdg" x="5" y="20" width="4" height="4"/></g><defs><rect id="pdefs" x="6" y="6" width="3" height="3"/></defs><rect id="pvis" x="50" y="10" width="6" height="6" style="visibility:hidden"/><g id="pempty"></g><circle id="pr0" cx="70" cy="70" r="0"/><polygon id="pp1" points="80,80"/><image id="pimg" x="85" y="5" width="7" height="8"/><switch id="psw"><rect x="90" y="80" width="5" height="5"/></switch></svg>'''

SCRIPT = r'''
// The selector oracle's driver injects `OUT` and collects `name | hits=` lines;
// Litebird has no such helper, so the fallback prints the same shape to its own
// console. Both engines then run one script and answer in one format.
// The driver injects `OUT`; Litebird's console is `console.log`, so the
// fallback is chosen by looking for the injected name rather than assuming it.
var emit = (typeof OUT !== 'undefined') ? OUT : function (line) { console.log(line); };
var g = function (f) { try { return JSON.stringify(f()); } catch (e) { return 'THROWS ' + e.name; } };
function P(name, f) { emit(name + ' | hits=' + g(f)); }
var SVG_NS = 'http://www.w3.org/2000/svg';
// Three decimals on the linear part and two on the translation: the reference
// is a browser's float arithmetic, and the last digits of tan(20 degrees) are
// not what this measures. A structural error is orders of magnitude larger.
function m6(m) {
  var v = [m.a, m.b, m.c, m.d, m.e, m.f];
  return v.map(function (x, i) { var s = i < 4 ? 1000 : 100; return Math.round(x * s) / s; });
}
function ctm(id) { return m6(document.getElementById(id).getCTM()); }
function screen(id) { return m6(document.getElementById(id).getScreenCTM()); }
var ids = ['s', 'g', 'r', 'nest', 'r2', 'mx', 'skew', 'skewy', 'stretch', 'stretchg',
           'none', 'noneg', 'meet', 'meetg', 'slice', 'sliceg', 'offset', 'offsetg'];
for (var i = 0; i < ids.length; ++i) {
  (function (id) { P('ctm ' + id, function () { return ctm(id); }); })(ids[i]);
}
// Only the first `<svg>` is probed for a screen matrix against the reference.
// It is the first block in the page, so its own client box is the same in both
// engines; the ones that follow are inline boxes, and where an inline `<svg>`
// sits vertically is a question this engine's layout answers differently from
// Chromium's. That is a layout difference, not a matrix one -- the matrix is
// checked against the root that *does* agree, and the suite asserts the named
// invariant (screen = ctm + the viewport's own client box) for every element.
var screenIds = ['s', 'g', 'r', 'nest', 'r2', 'mx'];
for (var j = 0; j < screenIds.length; ++j) {
  (function (id) { P('screen ' + id, function () { return screen(id); }); })(screenIds[j]);
}

// The difference between the two is the viewport's own client box, whatever
// that box happens to be.
P('screen is ctm plus the viewport box', function () {
  var e = document.getElementById('r');
  var c = e.getCTM(), s = e.getScreenCTM(), b = document.getElementById('s').getBoundingClientRect();
  return [Math.round((s.e - c.e) * 100) / 100, Math.round((s.f - c.f) * 100) / 100,
          Math.round(b.x * 100) / 100, Math.round(b.y * 100) / 100];
});

// Quarter turns, and the angles either side of one.
var angles = ['0', '90', '180', '270', '360', '450', '-90', '89.9999', '90.0001', '45', '30'];
for (var k = 0; k < angles.length; ++k) {
  (function (deg) {
    P('rotate ' + deg, function () {
      var svg = document.getElementById('turns');
      var node = document.createElementNS(SVG_NS, 'g');
      node.setAttribute('transform', 'rotate(' + deg + ')');
      svg.appendChild(node);
      var m = node.getCTM();
      var answer = [m.a, m.b, m.c, m.d].map(function (x) { return Math.round(x * 1000) / 1000; });
      svg.removeChild(node);
      return answer;
    });
  })(angles[k]);
}

// A rotate about a point moves the origin about that point.
P('rotate about a point', function () {
  var svg = document.getElementById('turns');
  var node = document.createElementNS(SVG_NS, 'g');
  node.setAttribute('transform', 'rotate(90 10 20)');
  svg.appendChild(node);
  var m = node.getCTM();
  var answer = [m.a, m.b, m.c, m.d, m.e, m.f].map(function (x) { return Math.round(x * 100) / 100; });
  svg.removeChild(node);
  return answer;
});

// Nesting: each ancestor's transform composes, in order.
P('nested composition', function () {
  var svg = document.getElementById('turns');
  var outer = document.createElementNS(SVG_NS, 'g');
  var inner = document.createElementNS(SVG_NS, 'g');
  var leaf = document.createElementNS(SVG_NS, 'rect');
  outer.setAttribute('transform', 'translate(10,10)');
  inner.setAttribute('transform', 'scale(3)');
  leaf.setAttribute('transform', 'translate(1,1)');
  inner.appendChild(leaf); outer.appendChild(inner); svg.appendChild(outer);
  var m = leaf.getCTM();
  var answer = [m.a, m.d, m.e, m.f].map(function (x) { return Math.round(x * 100) / 100; });
  svg.removeChild(outer);
  return answer;
});

// A detached element has no viewport: Chromium answers the identity.
P('detached rect', function () {
  var n = document.createElementNS(SVG_NS, 'rect');
  var m = n.getCTM();
  return [m.a, m.b, m.c, m.d, m.e, m.f];
});
P('detached svg child', function () {
  var s = document.createElementNS(SVG_NS, 'svg');
  var n = document.createElementNS(SVG_NS, 'g');
  n.setAttribute('transform', 'translate(3,4)');
  s.appendChild(n);
  var m = n.getCTM();
  return [m.a, m.d, m.e, m.f];
});

// The interface, not a bare object.
P('is an SVGMatrix', function () {
  return document.getElementById('r').getCTM().constructor.name;
});
P('is a fresh object', function () {
  var e = document.getElementById('r');
  return e.getCTM() === e.getCTM();
});
P('members are read-only', function () {
  var m = document.getElementById('r').getCTM();
  var before = m.a;
  try { m.a = 99; } catch (e) {}
  return [before, m.a];
});

// A nested <svg> is a viewport of its own: getCTM() stops at the nearest one,
// getScreenCTM() folds in every viewport on the way and the root's box. The
// screen probes answer the linear part and the offset from the root's own box,
// so what is compared is the matrix and not where this page's layout put it.
var nestedIds = ['no', 'ni', 'nr', 'ng', 'ntr'];
for (var q = 0; q < nestedIds.length; ++q) {
  (function (id) {
    P('ctm ' + id, function () { return ctm(id); });
    P('screen linear ' + id, function () {
      var m = document.getElementById(id).getScreenCTM();
      return [m.a, m.b, m.c, m.d].map(function (x) { return Math.round(x * 1000) / 1000; });
    });
    P('screen offset ' + id, function () {
      var m = document.getElementById(id).getScreenCTM();
      var b = document.getElementById('no').getBoundingClientRect();
      return [Math.round((m.e - b.x) * 100) / 100, Math.round((m.f - b.y) * 100) / 100];
    });
  })(nestedIds[q]);
}

// The matrix's methods (Geometry Interfaces' DOMMatrix operations): a pointer
// position turned back into user space is pt.matrixTransform(screen.inverse()).
function freshM() { return document.getElementById('r').getCTM(); }
P('method inverse', function () { return m6(freshM().inverse()); });
P('method inverse round trip', function () { return m6(freshM().inverse().multiply(freshM())); });
P('method multiply', function () { return m6(freshM().multiply(document.getElementById('g').getCTM())); });
P('method multiply reversed', function () { return m6(document.getElementById('g').getCTM().multiply(freshM())); });
P('method translate', function () { return m6(freshM().translate(1, 2)); });
P('method translate one arg', function () { return m6(freshM().translate(3)); });
P('method scale', function () { return m6(freshM().scale(2)); });
P('method scale two args', function () { return m6(freshM().scale(2, 3)); });
P('method rotate', function () { return m6(freshM().rotate(90)); });
P('method rotate exact', function () {
  // Six significant digits: the members are floats here and doubles in the
  // reference, and a quarter turn's cosine is 6.1e-17, so the two round
  // apart at the tenth digit. A snap to an exact zero would still show.
  var m = freshM().rotate(90);
  return [m.a, m.b, m.c, m.d].map(function (x) { return x.toPrecision(6); });
});
P('method returns a fresh matrix', function () { var m = freshM(); return m.translate(1, 2) === m; });
P('method result is an SVGMatrix', function () { return freshM().inverse().constructor.name; });
P('singular inverse', function () { return m6(freshM().scale(0).inverse()); });
P('multiply a plain object', function () { return m6(freshM().multiply({a: 2, b: 0, c: 0, d: 2, e: 5, f: 5})); });

// The six operations SVGMatrix still lacked (Phase 943), the point and the
// matrix a page creates, DOMMatrix itself, and the box getBoundingClientRect
// answers for geometry inside a nested viewport. The rectangle probes are
// residuals from the outer <svg>'s own box, so what is compared is the
// geometry and not where either engine's layout put the block.
P('method scaleNonUniform', function () { return m6(freshM().scaleNonUniform(2, 3)); });
P('method flipX', function () { return m6(freshM().flipX()); });
P('method flipY', function () { return m6(freshM().flipY()); });
P('method skewX', function () { return m6(freshM().skewX(30)); });
P('method skewY', function () { return m6(freshM().skewY(30)); });
P('method rotateFromVector', function () { return m6(freshM().rotateFromVector(0, 1)); });
P('method rotateFromVector diagonal', function () { return m6(freshM().rotateFromVector(3, 4)); });
P('method rotateFromVector zero', function () { return m6(freshM().rotateFromVector(0, 0)); });
P('method flipX length', function () { return freshM().flipX.length; });
P('method scaleNonUniform length', function () { return freshM().scaleNonUniform.length; });
P('method skewX length', function () { return freshM().skewX.length; });
P('method rotateFromVector length', function () { return freshM().rotateFromVector.length; });
P('createSVGMatrix', function () {
  var m = document.createElementNS(SVG_NS, 'svg').createSVGMatrix();
  return [m.constructor.name, m.a, m.b, m.c, m.d, m.e, m.f, m instanceof SVGMatrix];
});
P('createSVGMatrix is fresh', function () {
  var s = document.createElementNS(SVG_NS, 'svg');
  return s.createSVGMatrix() === s.createSVGMatrix();
});
P('createSVGPoint', function () {
  var p = document.createElementNS(SVG_NS, 'svg').createSVGPoint();
  return [typeof p, p.constructor.name, p.x, p.y];
});
P('point matrixTransform', function () {
  var s = document.getElementById('po');
  var p = s.createSVGPoint();
  p.x = 3; p.y = 4;
  var m = s.createSVGMatrix();
  m.a = 2; m.d = 2; m.e = 10; m.f = 20;
  var r = p.matrixTransform(m);
  return [r.constructor.name, r.x, r.y];
});
P('point matrixTransform identity', function () {
  var p = document.getElementById('po').createSVGPoint();
  p.x = 7; p.y = 8;
  var r = p.matrixTransform(document.getElementById('po').createSVGMatrix());
  return [r.x, r.y];
});
P('point is writable', function () {
  var p = document.getElementById('po').createSVGPoint();
  p.x = 1; p.y = 2; p.x = 5;
  return [p.x, p.y];
});
P('DOMMatrix typeof', function () { return typeof DOMMatrix; });
P('DOMMatrix identity', function () {
  var m = new DOMMatrix();
  return [m.a, m.b, m.c, m.d, m.e, m.f, m.is2D];
});
P('DOMMatrix from six', function () {
  var m = new DOMMatrix([1, 2, 3, 4, 5, 6]);
  return [m.a, m.b, m.c, m.d, m.e, m.f];
});
P('DOMMatrix fromMatrix', function () {
  var m = DOMMatrix.fromMatrix({a: 2, b: 0, c: 0, d: 2, e: 5, f: 6});
  return [m.a, m.b, m.c, m.d, m.e, m.f, m instanceof DOMMatrix];
});
P('DOMMatrix translate', function () {
  var m = new DOMMatrix([1, 0, 0, 1, 0, 0]).translate(1, 2);
  return [m.a, m.b, m.c, m.d, m.e, m.f, m instanceof DOMMatrix];
});
function gbr(id) { return document.getElementById(id).getBoundingClientRect(); }
P('gbr rect residual', function () {
  var b = gbr('po'), r = gbr('pr');
  return [Math.round((r.x - b.x) * 100) / 100, Math.round((r.y - b.y) * 100) / 100,
          Math.round(r.width * 100) / 100, Math.round(r.height * 100) / 100];
});
P('gbr nested svg residual', function () {
  var b = gbr('po'), r = gbr('pi');
  return [Math.round((r.x - b.x) * 100) / 100, Math.round((r.y - b.y) * 100) / 100,
          Math.round(r.width * 100) / 100, Math.round(r.height * 100) / 100];
});
P('gbr rotated residual', function () {
  var b = gbr('po'), r = gbr('prr');
  return [Math.round((r.x - b.x) * 100) / 100, Math.round((r.y - b.y) * 100) / 100,
          Math.round(r.width * 100) / 100, Math.round(r.height * 100) / 100];
});
P('gbr in g residual', function () {
  var b = gbr('po'), r = gbr('pg');
  return [Math.round((r.x - b.x) * 100) / 100, Math.round((r.y - b.y) * 100) / 100,
          Math.round(r.width * 100) / 100, Math.round(r.height * 100) / 100];
});
P('gbr outer size', function () {
  var r = gbr('po');
  return [Math.round(r.width * 100) / 100, Math.round(r.height * 100) / 100];
});
function gbra(id) { var r = gbr(id);
  return [Math.round(r.x * 100) / 100, Math.round(r.y * 100) / 100,
          Math.round(r.width * 100) / 100, Math.round(r.height * 100) / 100]; }
// What is not rendered has no box (the landing session's trial of #943):
// display none in the style, in the attribute, or on an ancestor, and what
// stands in <defs> -- Chromium 158 answers 0 0 0 0 for all four, while
// visibility: hidden keeps its box.
P('gbr display none', function () { return gbra('pd'); });
P('gbr display attr', function () { return gbra('pda'); });
P('gbr hidden ancestor', function () { return gbra('pdg'); });
P('gbr in defs', function () { return gbra('pdefs'); });
P('gbr visibility hidden', function () {
  var b = gbr('po'), r = gbr('pvis');
  return [Math.round((r.x - b.x) * 100) / 100, Math.round((r.y - b.y) * 100) / 100,
          Math.round(r.width * 100) / 100, Math.round(r.height * 100) / 100];
});

// getBBox next to getBoundingClientRect, from the landing session's second
// send-back of #943: display: none empties getBBox in the attribute as in
// the style, a <g>'s own display never counts (a rect in a hidden <g>
// still measures), the containers answer their content when asked
// directly, degenerate geometry keeps its place, and an empty <g>'s screen
// box is the viewport's origin on the page rather than the document's.
function bbox(id) {
  var b = document.getElementById(id).getBBox();
  return [Math.round(b.x * 100) / 100, Math.round(b.y * 100) / 100,
          Math.round(b.width * 100) / 100, Math.round(b.height * 100) / 100];
}
function gbrres(id) {
  var b = gbr('po'), r = gbr(id);
  return [Math.round((r.x - b.x) * 100) / 100, Math.round((r.y - b.y) * 100) / 100,
          Math.round(r.width * 100) / 100, Math.round(r.height * 100) / 100];
}
P('bbox display none', function () { return bbox('pd'); });
P('bbox display attr', function () { return bbox('pda'); });
P('bbox hidden g child', function () { return bbox('pdg'); });
P('bbox in defs', function () { return bbox('pdefs'); });
P('bbox visibility hidden', function () { return bbox('pvis'); });
P('bbox empty g', function () { return bbox('pempty'); });
P('bbox r0 circle', function () { return bbox('pr0'); });
P('bbox one point polygon', function () { return bbox('pp1'); });
P('bbox image', function () { return bbox('pimg'); });
P('bbox switch', function () { return bbox('psw'); });
P('gbr empty g residual', function () { return gbrres('pempty'); });
P('gbr r0 circle residual', function () { return gbrres('pr0'); });
P('gbr one point polygon residual', function () { return gbrres('pp1'); });
P('gbr image residual', function () { return gbrres('pimg'); });
P('gbr switch residual', function () { return gbrres('psw'); });

// No argument is a TypeError, not an absent slot: `multiply()` read past an
// empty argument list and ended the engine (exit 139) where Chromium 158
// throws. A wrong kind of argument throws everywhere; too many arguments
// are ignored; the members take a finite double on SVGMatrix and an
// unrestricted one on DOMMatrix.
function thr(f) { try { f(); return 'no throw'; } catch (e) { return e.name; } }
P('multiply no argument', function () { return thr(function () { freshM().multiply(); }); });
P('multiply wrong kind', function () { return thr(function () { freshM().multiply('x'); }); });
P('multiply null', function () { return thr(function () { freshM().multiply(null); }); });
P('multiply undefined', function () { return thr(function () { freshM().multiply(undefined); }); });
P('multiply too many', function () { return m6(freshM().multiply(freshM(), 5, 9)); });
P('translate no argument', function () { return thr(function () { freshM().translate(); }); });
P('scale no argument', function () { return thr(function () { freshM().scale(); }); });
P('rotate no argument', function () { return thr(function () { freshM().rotate(); }); });
P('skewX no argument', function () { return thr(function () { freshM().skewX(); }); });
P('rotateFromVector no argument', function () { return thr(function () { freshM().rotateFromVector(); }); });
P('scaleNonUniform no argument', function () { return thr(function () { freshM().scaleNonUniform(); }); });
P('inverse too many', function () { return m6(freshM().inverse(1, 2)); });
P('translate too many', function () { return m6(freshM().translate(1, 2, 9)); });
P('matrixTransform no argument', function () {
  var s = document.getElementById('po');
  return thr(function () { s.createSVGPoint().matrixTransform(); });
});
P('matrixTransform null', function () {
  var s = document.getElementById('po');
  return thr(function () { s.createSVGPoint().matrixTransform(null); });
});
P('matrixTransform wrong kind', function () {
  var s = document.getElementById('po');
  return thr(function () { s.createSVGPoint().matrixTransform(5); });
});
P('matrixTransform too many', function () {
  var s = document.getElementById('po');
  var p = s.createSVGPoint(); p.x = 3; p.y = 4;
  var q = p.matrixTransform(s.createSVGMatrix(), 5);
  return [q.x, q.y];
});
P('member set a non-finite', function () { return thr(function () { freshM().a = 'x'; }); });
P('member set a NaN', function () { return thr(function () { freshM().a = NaN; }); });
P('member set a Infinity', function () { return thr(function () { freshM().a = Infinity; }); });
P('member set a numeric string', function () { var m = freshM(); m.a = '5'; return m.a; });
P('member set a null', function () { var m = freshM(); m.a = null; return m.a; });
P('member set a true', function () { var m = freshM(); m.a = true; return m.a; });
P('point member set non-finite', function () {
  var s = document.getElementById('po');
  return thr(function () { var p = s.createSVGPoint(); p.x = 'a'; });
});
P('point member set numeric string', function () {
  var p = document.getElementById('po').createSVGPoint();
  p.x = '5'; return p.x;
});
P('DOMMatrix member set NaN', function () {
  var m = new DOMMatrix(); m.a = NaN; return String(m.a);
});

// The third send-back of #943: one place makes a finite float or throws,
// and every method reads through it — `scale("x")`, `scale(NaN)`,
// `rotate({})` are the TypeError, while a numeric string, `null` and
// `true` convert, and DOMMatrix, unrestricted, keeps the NaN.
P('scale non-finite string', function () { return thr(function () { freshM().scale('x'); }); });
P('scale NaN', function () { return thr(function () { freshM().scale(NaN); }); });
P('scale Infinity', function () { return thr(function () { freshM().scale(Infinity); }); });
P('scale object', function () { return thr(function () { freshM().scale({}); }); });
P('rotate undefined', function () { return thr(function () { freshM().rotate(undefined); }); });
P('rotate two matrices', function () { return thr(function () { freshM().rotate(freshM(), freshM()); }); });
P('skewX empty object', function () { return thr(function () { freshM().skewX({}); }); });
P('skewY Infinity', function () { return thr(function () { freshM().skewY(Infinity); }); });
P('translate two matrices', function () { return thr(function () { freshM().translate(freshM(), freshM()); }); });
P('scaleNonUniform two matrices', function () { return thr(function () { freshM().scaleNonUniform(freshM(), freshM()); }); });
P('rotateFromVector two matrices', function () { return thr(function () { freshM().rotateFromVector(freshM(), freshM()); }); });
P('scale numeric string', function () { return m6(freshM().scale('5')); });
P('scale null', function () { return m6(freshM().scale(null)); });
P('scale true', function () { return m6(freshM().scale(true)); });
P('rotate numeric string', function () { return m6(freshM().rotate('90')); });

// The fourth send-back: an argument is a float, and the check is made
// after the narrowing — 1e39 is a finite double that is no finite float,
// and Chromium 158 throws for it in every method and in the point's
// members, while what fits a float still converts.
P('translate float overflow', function () { return thr(function () { freshM().translate(1e39, 1); }); });
P('scale float overflow', function () { return thr(function () { freshM().scale(1e39); }); });
P('scaleNonUniform float overflow', function () { return thr(function () { freshM().scaleNonUniform(1, 1e39); }); });
P('rotate float overflow', function () { return thr(function () { freshM().rotate(1e39); }); });
P('rotateFromVector float overflow', function () { return thr(function () { freshM().rotateFromVector(1e39, 1); }); });
P('skewX float overflow', function () { return thr(function () { freshM().skewX(1e39); }); });
P('skewY float overflow', function () { return thr(function () { freshM().skewY(1e39); }); });
P('point x float overflow', function () {
  var s = document.getElementById('po');
  return thr(function () { var p = s.createSVGPoint(); p.x = 1e39; });
});
P('point y float overflow', function () {
  var s = document.getElementById('po');
  return thr(function () { var p = s.createSVGPoint(); p.y = 1e39; });
});
P('scale largest float', function () {
  var m = document.getElementById('po').createSVGMatrix().scale(3e38);
  return isFinite(m.a);
});
P('scale tiny', function () { return m6(freshM().scale(1e-50)); });
P('point x largest float', function () {
  var p = document.getElementById('po').createSVGPoint();
  p.x = 3e38; return p.x;
});
P('point x tiny', function () {
  var p = document.getElementById('po').createSVGPoint();
  p.x = 1e-50; return p.x;
});

// The fifth send-back: the browser tests the number before it narrows
// it — whatever is larger in size than the largest float throws, also
// where rounding would bring it down to that float (3.4028235e38 is a
// double a little above FLT_MAX and Chromium 158 still throws), while
// the largest float itself is taken.
P('scale above the largest float', function () { return thr(function () { freshM().scale(3.4028235e38); }); });
P('scale string above the largest float', function () { return thr(function () { freshM().scale('3.4028235e38'); }); });
P('scale the last double under the midpoint', function () { return thr(function () { freshM().scale(3.4028235677973362e38); }); });
P('scale minus the last double under the midpoint', function () { return thr(function () { freshM().scale(-3.4028235677973362e38); }); });
P('scale the midpoint', function () { return thr(function () { freshM().scale(3.4028235677973366e38); }); });
P('translate above the largest float', function () { return thr(function () { freshM().translate(3.4028235e38, 1); }); });
P('point x above the largest float', function () {
  var s = document.getElementById('po');
  return thr(function () { var p = s.createSVGPoint(); p.x = 3.4028235e38; });
});
P('the largest float itself', function () {
  var m = document.getElementById('po').createSVGMatrix().scale(3.4028234663852886e38);
  return String(m.a);
});
P('the second argument is not converted when the first throws', function () {
  var n = 0;
  var vo = { valueOf: function () { n++; return 1; } };
  try { freshM().translate(3.4028235e38, vo); } catch (e) {}
  return n;
});
'''

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--binary', default='build/litebird')
    args = p.parse_args()
    # The selector oracle's own Chromium driver: one browser for the run, one
    # context per case, and the same pinned install `make reference-diff` uses,
    # so this measures one Chromium build with them rather than a second copy.
    sys.path.insert(0, str(ROOT / 'tools/selectors'))
    from diff_selectors import run_chromium
    reference_dir = str(ROOT / 'build/reference')
    if not reference_root(reference_dir):
        print(f'no Chromium in {reference_dir}, and npm could not put one there', file=sys.stderr)
        return 1
    answer = run_chromium([{"name": 'ctm', "html": HTML, "code": SCRIPT}], reference_dir, 120)['ctm']
    if answer.error:
        print(f'the reference failed: {answer.error}', file=sys.stderr)
        return 1
    # Keyed by probe name, so the two engines are compared probe by probe and
    # an answer that is missing from either is a mismatch rather than a shift.
    expected = [(name, value) for name, value in sorted(answer.answers.items())]
    if not expected:
        raise ValueError('Chromium reference returned no answers')
    with tempfile.TemporaryDirectory(prefix='svg-ctm-') as tmp:
        page, script = Path(tmp) / 'page.html', Path(tmp) / 'probe.js'
        page.write_text(HTML)
        script.write_text(SCRIPT)
        run = subprocess.run([str(ROOT / args.binary), '--run-script', str(script), str(page)],
                             cwd=ROOT, capture_output=True, text=True, timeout=120)
    if run.returncode:
        print(f'Litebird exited {run.returncode}: {run.stderr}')
        return 1
    # Litebird prints each probe as one line in the reference's own shape, so
    # both sides are read with the same rule: the name is the text before
    # ` | hits=` and the answer is that marker plus what follows.
    actual = {}
    for line in run.stdout.splitlines():
        name, sep, value = line.partition(' | hits=')
        if sep:
            actual[name] = 'hits=' + value
    print(f'Chromium: {len(expected)} answers; Litebird: {len(actual)} answers')
    good = 0
    for name, want in expected:
        got = actual.get(name, '<missing>')
        if got == want:
            good += 1
            print('PASS', name, want)
        else:
            print('FAIL', name, '\n     expected:', want, '\n     actual:  ', got)
    print(f'SVG getCTM: {good}/{len(expected)} match Chromium')
    return int(good != len(expected) or len(actual) != len(expected))


if __name__ == '__main__':
    raise SystemExit(main())
