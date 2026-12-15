#!/usr/bin/env python3
"""ties.html and ties.js (#1068 at 6774038: a pattern sampled without smoothing, and which texel is taken where a pixel
centre falls exactly between two). A 4 by 4 source of sixteen colours, repeated; 8 by 8 pixels filled through 62
transforms (translations by eighths, scales, quarter turns, shears, and their pairs), each by two roads: the pattern's
own setTransform with a dictionary, and the context's transform. A line is one pixel and says which texel it shows.
Every line is named `off` or `tie` by this script, which works the place out in fractions: `off` has one right answer,
`tie` has two or four, and the line of a tie says them. python3 gen_ties.py; tools/watch/try.sh /path/ties"""
import json
from fractions import Fraction as F
T = []
def t(name, a, b, c, d, e, f): T.append((name, [F(a), F(b), F(c), F(d), F(e), F(f)]))
for k in (-8, -5, -4, -1, 0, 1, 3, 4, 8, 12): t('translate x by %d eighths' % k, 1, 0, 0, 1, F(k, 8), 0)
for k in (-4, -1, 1, 4): t('translate y by %d eighths' % k, 1, 0, 0, 1, 0, F(k, 8))
t('translate by a half both ways', 1, 0, 0, 1, F(1, 2), F(1, 2)); t('translate by minus a half both ways', 1, 0, 0, 1, F(-1, 2), F(-1, 2))
for s in (2, 3, F(1, 2), F(3, 2)):
    for e in (0, F(1, 2), F(1, 8), 1): t('scale %s, x moved by %s' % (s, e), s, 0, 0, s, e, 0)
t('mirror x', -1, 0, 0, 1, 0, 0); t('mirror x, moved by 8', -1, 0, 0, 1, 8, 0); t('mirror x, moved by a half', -1, 0, 0, 1, F(1, 2), 0); t('mirror y', 1, 0, 0, -1, 0, 0); t('mirror both, moved by 8', -1, 0, 0, -1, 8, 8)
t('a quarter turn', 0, 1, -1, 0, 0, 0); t('a quarter turn, moved by 8', 0, 1, -1, 0, 8, 0); t('a half turn, moved by 8', -1, 0, 0, -1, 8, 8); t('three quarter turns', 0, -1, 1, 0, 0, 8); t('a quarter turn, moved by a half', 0, 1, -1, 0, F(1, 2), 0)
for e in (F(-1, 8), 0, F(1, 8), F(1, 2), 1): t('shear c 1, x moved by %s' % e, 1, 0, 1, 1, e, 0)
for e in (F(-1, 8), 0, F(1, 8), F(1, 2)): t('shear b 1, y moved by %s' % e, 1, 1, 0, 1, 0, e)
for e in (0, F(1, 8), F(1, 2)): t('shear c -1, x moved by %s' % e, 1, 0, -1, 1, e, 0)
for e in (0, F(1, 4)): t('shear c a half, x moved by %s' % e, 1, 0, F(1, 2), 1, e, 0)
for e in (0, F(1, 8)): t('shear c 2, x moved by %s' % e, 1, 0, 2, 1, e, 0)
t('shear c 1 and scale 2', 2, 0, 2, 2, 0, 0); t('shear b 1 and c 1, moved', 1, 1, 1, 2, F(1, 8), F(1, 8)); t('shear b -1', 1, -1, 0, 1, 0, 0); t('shear c 3', 1, 0, 3, 1, 0, 0)
assert len(T) == 62, len(T)
cases = []
ntie = noff = 0
for name, (a, b, c, d, e, f) in T:
    det = a * d - b * c; assert det != 0
    px = []
    for y in range(8):
        for x in range(8):
            X, Y = F(2 * x + 1, 2), F(2 * y + 1, 2)
            u = (d * (X - e) - c * (Y - f)) / det; v = (-b * (X - e) + a * (Y - f)) / det
            us = [u.numerator // u.denominator] if u.denominator != 1 else [int(u) - 1, int(u)]; vs = [v.numerator // v.denominator] if v.denominator != 1 else [int(v) - 1, int(v)]
            legal = sorted(set('%d%d' % (i % 4, j % 4) for i in us for j in vs))
            px.append(legal)
            if len(legal) > 1: ntie += 1
            else: noff += 1
    cases.append([name, [float(z) for z in (a, b, c, d, e, f)], px])
open('ties.html', 'w').write('<!doctype html><html><head><meta charset="utf-8"><title>ties</title></head><body></body></html>\n')
open('ties.js', 'w').write('function OUT(s) { console.log(s); }\nvar CASES = ' + json.dumps(cases) + r''';
function C(w, h) { var c = document.createElement("canvas"); c.width = w; c.height = h; return c.getContext("2d"); }
var src = C(4, 4);
for (var j = 0; j < 4; j++) for (var i = 0; i < 4; i++) { src.fillStyle = "rgb(" + (40 + 60 * i) + "," + (40 + 60 * j) + ",100)"; src.fillRect(i, j, 1, 1); }
function texel(d, k) { var r = d[k], g = d[k + 1], b = d[k + 2], a = d[k + 3]; if (a === 255 && b === 100 && (r - 40) % 60 === 0 && (g - 40) % 60 === 0 && r >= 40 && r <= 220 && g >= 40 && g <= 220) return "" + (r - 40) / 60 + (g - 40) / 60; return "rgba(" + r + "," + g + "," + b + "," + a + ")"; }
CASES.forEach(function (cs) {
  var m = cs[1], roads = [["the pattern's transform", function (x, p) { p.setTransform({a: m[0], b: m[1], c: m[2], d: m[3], e: m[4], f: m[5]}); x.fillStyle = p; x.fillRect(0, 0, 8, 8); }], ["the context's transform", function (x, p) { x.setTransform(m[0], m[1], m[2], m[3], m[4], m[5]); x.fillStyle = p; x.fillRect(-400, -400, 800, 800); }]];
  roads.forEach(function (road) {
    var x = C(8, 8), d, err = null;
    try { var p = x.createPattern(src.canvas, "repeat"); x.imageSmoothingEnabled = false; road[1](x, p); d = x.getImageData(0, 0, 8, 8).data; } catch (e) { err = e.name; }
    for (var py = 0; py < 8; py++) for (var qx = 0; qx < 8; qx++) {
      var legal = cs[2][py * 8 + qx], kind = legal.length > 1 ? "tie" : "off";
      OUT("ties " + kind + " | " + cs[0] + " | " + road[0] + " | " + qx + "," + py + (kind === "tie" ? " of " + legal.join(" ") : "") + " => " + (err ? "threw " + err : texel(d, (py * 8 + qx) * 4)));
    }
  });
});
OUT("ties the end => reached");
''')
print(len(T), 'transforms;', noff, 'pixels off a boundary,', ntie, 'ties (each by two roads)')
