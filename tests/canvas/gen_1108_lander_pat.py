#!/usr/bin/env python3
"""pat.html and pat.js (#1108 at a0f4d8d, where createPattern is one method on the prototype of each context interface, checks its
receiver, and converts its arguments before it asks whether the source can be used): what createPattern answers and what the pattern
paints. 2 contexts (of a canvas element, of an OffscreenCanvas) x 37 sources (canvases and OffscreenCanvases of several sizes and
states, bitmaps, images, a video, an SVG image, things that are no image source) x 17 repetitions: a pattern, null, or the error's name.
Then: where the method lives (own names, descriptors, name, length, delete and overwrite); 9 receivers x both prototypes' methods; the
order of the conversions (which authored toString runs before which error); the pixels of a 6x6 fill, row by row, for 4 usable sources
x 6 repetitions x 2 contexts that make the pattern x 2 contexts that paint with it; a pattern keeps the source as it was when made.
Everything is synchronous. Writes pat.html and pat.js beside itself; prints its counts."""
import json
from pathlib import Path
here = Path(__file__).parent
sources = [
 ['a canvas 300x150 without a context', 'document.createElement("canvas")'],
 ['a canvas 2x2 painted', 'tile(document.createElement("canvas"))'],
 ['a canvas 2x2 in the document', '(function () { var c = tile(document.createElement("canvas")); document.body.appendChild(c); return c; })()'],
 ['a canvas 0x0', 'sized(document.createElement("canvas"), 0, 0)'],
 ['a canvas 0x5', 'sized(document.createElement("canvas"), 0, 5)'],
 ['a canvas 5x0', 'sized(document.createElement("canvas"), 5, 0)'],
 ['a canvas 0x0 with a context', '(function () { var c = sized(document.createElement("canvas"), 0, 0); c.getContext("2d"); return c; })()'],
 ['a canvas whose width attribute is "abc"', 'attr(document.createElement("canvas"), "width", "abc")'],
 ['a canvas whose width attribute is "-1"', 'attr(document.createElement("canvas"), "width", "-1")'],
 ['a canvas whose width attribute is " 0"', 'attr(document.createElement("canvas"), "width", " 0")'],
 ['a canvas whose width attribute is "0px"', 'attr(document.createElement("canvas"), "width", "0px")'],
 ['a canvas whose width attribute is "+0"', 'attr(document.createElement("canvas"), "width", "+0")'],
 ['a canvas whose height attribute is "0.5"', 'attr(document.createElement("canvas"), "height", "0.5")'],
 ['an OffscreenCanvas 2x2 without a context', 'new OffscreenCanvas(2, 2)'],
 ['an OffscreenCanvas 2x2 painted', 'tile(new OffscreenCanvas(2, 2))'],
 ['an OffscreenCanvas 0x0', 'new OffscreenCanvas(0, 0)'],
 ['an OffscreenCanvas 0x5', 'new OffscreenCanvas(0, 5)'],
 ['an OffscreenCanvas 5x0 with a context', '(function () { var c = new OffscreenCanvas(5, 0); c.getContext("2d"); return c; })()'],
 ['an OffscreenCanvas after transferToImageBitmap', '(function () { var c = tile(new OffscreenCanvas(2, 2)); c.transferToImageBitmap(); return c; })()'],
 ['an ImageBitmap', 'tile(new OffscreenCanvas(2, 2)).transferToImageBitmap()'],
 ['a closed ImageBitmap', '(function () { var b = tile(new OffscreenCanvas(2, 2)).transferToImageBitmap(); b.close(); return b; })()'],
 ['an image that never had a source', 'new Image()'],
 ['an img element in the document without a source', '(function () { var i = document.createElement("img"); document.body.appendChild(i); return i; })()'],
 ['a video element', 'document.createElement("video")'],
 ['an SVG image element', 'document.createElementNS("http://www.w3.org/2000/svg", "image")'],
 ['an element named img in the SVG namespace', 'document.createElementNS("http://www.w3.org/2000/svg", "img")'],
 ['an element named canvas in the SVG namespace', 'document.createElementNS("http://www.w3.org/2000/svg", "canvas")'],
 ['an element named CANVAS in the XHTML namespace', 'document.createElementNS("http://www.w3.org/1999/xhtml", "CANVAS")'],
 ['an ImageData', 'new ImageData(2, 2)'],
 ['a pattern', 'document.createElement("canvas").getContext("2d").createPattern(tile(document.createElement("canvas")), "repeat")'],
 ['a context', 'document.createElement("canvas").getContext("2d")'],
 ['a div', 'document.createElement("div")'],
 ['an object whose prototype is a canvas', 'Object.create(tile(document.createElement("canvas")))'],
 ['a plain object', '({})'], ['null', 'null'], ['undefined', 'undefined'], ['the number 1', '1'],
]
reps = [['"repeat"', '"repeat"'], ['"repeat-x"', '"repeat-x"'], ['"repeat-y"', '"repeat-y"'], ['"no-repeat"', '"no-repeat"'], ['the empty string', '""'], ['null', 'null'],
        ['undefined', 'undefined'], ['"REPEAT"', '"REPEAT"'], ['" repeat"', '" repeat"'], ['"repeat "', '"repeat "'], ['"bogus"', '"bogus"'], ['the number 0', '0'],
        ['an object whose toString gives "repeat-x"', '({toString: function () { return "repeat-x"; }})'], ['an object whose toString throws a RangeError', '({toString: function () { throw new RangeError("r"); }})'],
        ['a symbol', 'Symbol("s")'], ['an array holding "repeat"', '["repeat"]'], ['not given', None]]
assert len(sources) == 37 and len(reps) == 17
usable = ['a canvas 2x2 painted', 'an OffscreenCanvas 2x2 painted', 'an ImageBitmap', 'a canvas 2x2 in the document']
paint_reps = ['"repeat"', '"repeat-x"', '"repeat-y"', '"no-repeat"', '""', 'null']
(here / 'pat.html').write_text('<!doctype html><html><head><meta charset="utf-8"></head><body></body></html>\n')
js = r'''function OUT(s) { console.log(s); }
function ask(f) { try { var v = f(); return v === null ? "null" : v === undefined ? "undefined" : typeof v === "object" || typeof v === "function" ? Object.prototype.toString.call(v) : typeof v + " " + String(v); } catch (e) { return "threw " + (e && e.name); } }
function tile(c) { c.width = 2; c.height = 2; var x = c.getContext("2d"); x.fillStyle = "rgb(255,0,0)"; x.fillRect(0, 0, 1, 1); x.fillStyle = "rgb(0,255,0)"; x.fillRect(1, 0, 1, 1); x.fillStyle = "rgb(0,0,255)"; x.fillRect(0, 1, 1, 1); x.fillStyle = "rgb(255,255,255)"; x.fillRect(1, 1, 1, 1); return c; }
function sized(c, w, h) { c.width = w; c.height = h; return c; }
function attr(c, n, v) { c.setAttribute(n, v); return c; }
function ctxOf(kind) { return kind === "a canvas element" ? sized(document.createElement("canvas"), 6, 6).getContext("2d") : new OffscreenCanvas(6, 6).getContext("2d"); }
function rows(x) { var d = x.getImageData(0, 0, 6, 6).data, out = []; for (var r = 0; r < 6; r++) { var s = ""; for (var c = 0; c < 6; c++) { var i = (r * 6 + c) * 4, p = d[i] + "," + d[i + 1] + "," + d[i + 2] + "," + d[i + 3]; s += p === "255,0,0,255" ? "R" : p === "0,255,0,255" ? "G" : p === "0,0,255,255" ? "B" : p === "255,255,255,255" ? "W" : p === "0,0,0,0" ? "." : "?"; } out.push(s); } return out; }
var KINDS = ["a canvas element", "an OffscreenCanvas"];
var SOURCES = ''' + '[' + ', '.join('[%s, function () { return %s; }]' % (json.dumps(n), e) for n, e in sources) + '''];
var REPS = ''' + '[' + ', '.join('[%s, %s]' % (json.dumps(n), 'function () { return %s; }' % e if e is not None else 'null') for n, e in reps) + r'''];
for (var k = 0; k < KINDS.length; k++) for (var s = 0; s < SOURCES.length; s++) for (var r = 0; r < REPS.length; r++) {
  OUT("pat made by the context of " + KINDS[k] + " | " + SOURCES[s][0] + " | " + REPS[r][0] + " => " + ask(function () { var x = ctxOf(KINDS[k]), src = SOURCES[s][1](); return REPS[r][1] ? x.createPattern(src, REPS[r][1]()) : x.createPattern(src); }));
}
var PROTOS = [["CanvasRenderingContext2D", function () { return CanvasRenderingContext2D; }, "a canvas element"], ["OffscreenCanvasRenderingContext2D", function () { return OffscreenCanvasRenderingContext2D; }, "an OffscreenCanvas"]];
for (var k = 0; k < PROTOS.length; k++) {
  (function (name, get, kind) {
    var key = "pat where it lives | " + name + " | ";
    OUT(key + "the context has createPattern as an own name => " + ask(function () { return Object.prototype.hasOwnProperty.call(ctxOf(kind), "createPattern"); }));
    OUT(key + "the prototype has it as an own name => " + ask(function () { return Object.prototype.hasOwnProperty.call(get().prototype, "createPattern"); }));
    OUT(key + "descriptor on the prototype => " + ask(function () { var d = Object.getOwnPropertyDescriptor(get().prototype, "createPattern"); return d ? [typeof d.value, d.writable, d.enumerable, d.configurable].join(" ") : "none"; }));
    OUT(key + "descriptor on the context => " + ask(function () { var d = Object.getOwnPropertyDescriptor(ctxOf(kind), "createPattern"); return d ? [typeof d.value, d.writable, d.enumerable, d.configurable].join(" ") : "none"; }));
    OUT(key + "name => " + ask(function () { return ctxOf(kind).createPattern.name; }));
    OUT(key + "length => " + ask(function () { return ctxOf(kind).createPattern.length; }));
    OUT(key + "two contexts share the function => " + ask(function () { return ctxOf(kind).createPattern === ctxOf(kind).createPattern; }));
    OUT(key + "it is the prototype's function => " + ask(function () { return ctxOf(kind).createPattern === get().prototype.createPattern; }));
    OUT(key + "\"createPattern\" in the context => " + ask(function () { return "createPattern" in ctxOf(kind); }));
    OUT(key + "seen by for-in => " + ask(function () { var n = 0; for (var p in ctxOf(kind)) if (p === "createPattern") n++; return n; }));
    OUT(key + "in Object.keys of the context => " + ask(function () { return Object.keys(ctxOf(kind)).indexOf("createPattern") >= 0; }));
    OUT(key + "after delete on the context, typeof => " + ask(function () { var x = ctxOf(kind); delete x.createPattern; return typeof x.createPattern; }));
    OUT(key + "delete on the context answers => " + ask(function () { var x = ctxOf(kind); return delete x.createPattern; }));
    OUT(key + "after an assignment on one context, another context's typeof => " + ask(function () { var x = ctxOf(kind); x.createPattern = 5; return typeof ctxOf(kind).createPattern + " " + typeof x.createPattern + " " + Object.prototype.hasOwnProperty.call(x, "createPattern"); }));
    OUT(key + "called as a constructor => " + ask(function () { var x = ctxOf(kind); return new x.createPattern(tile(document.createElement("canvas")), "repeat"); }));
    OUT(key + "the function's own names => " + ask(function () { return Object.getOwnPropertyNames(ctxOf(kind).createPattern).sort().join(" "); }));
    OUT(key + "the function written => " + ask(function () { return Function.prototype.toString.call(ctxOf(kind).createPattern).replace(/\s+/g, " "); }));
    OUT(key + "a pattern is a CanvasPattern => " + ask(function () { var p = ctxOf(kind).createPattern(tile(document.createElement("canvas")), "repeat"); return (p instanceof CanvasPattern) + " " + (Object.getPrototypeOf(p) === CanvasPattern.prototype) + " " + (p.constructor === CanvasPattern); }));
    OUT(key + "two calls give two patterns => " + ask(function () { var x = ctxOf(kind), c = tile(document.createElement("canvas")); return x.createPattern(c, "repeat") !== x.createPattern(c, "repeat"); }));
    OUT(key + "a pattern's own names => " + ask(function () { return Object.getOwnPropertyNames(ctxOf(kind).createPattern(tile(document.createElement("canvas")), "repeat")).join(" "); }));
    OUT(key + "a pattern has setTransform => " + ask(function () { return typeof ctxOf(kind).createPattern(tile(document.createElement("canvas")), "repeat").setTransform; }));
    OUT(key + "three arguments => " + ask(function () { return ctxOf(kind).createPattern(tile(document.createElement("canvas")), "repeat", 5); }));
    OUT(key + "no argument => " + ask(function () { return ctxOf(kind).createPattern(); }));
    var RECV = [["a context of a canvas element", function () { return ctxOf("a canvas element"); }], ["a context of an OffscreenCanvas", function () { return ctxOf("an OffscreenCanvas"); }], ["the prototype itself", function () { return get().prototype; }],
                ["an object whose prototype is a context", function () { return Object.create(ctxOf(kind)); }], ["a canvas element", function () { return document.createElement("canvas"); }], ["a plain object", function () { return {}; }],
                ["undefined", function () { return undefined; }], ["null", function () { return null; }], ["a pattern", function () { return ctxOf(kind).createPattern(tile(document.createElement("canvas")), "repeat"); }]];
    for (var i = 0; i < RECV.length; i++) (function (rn, rf) {
      OUT("pat receiver | " + name + ".prototype.createPattern called on " + rn + " | a good source => " + ask(function () { return get().prototype.createPattern.call(rf(), tile(document.createElement("canvas")), "repeat"); }));
      OUT("pat receiver | " + name + ".prototype.createPattern called on " + rn + " | no argument => " + ask(function () { return get().prototype.createPattern.call(rf()); }));
      OUT("pat receiver | " + name + ".prototype.createPattern called on " + rn + " | a plain object as the source => " + ask(function () { return get().prototype.createPattern.call(rf(), {}, "repeat"); }));
    })(RECV[i][0], RECV[i][1]);
    var ORDER = [["a plain object", function () { return {}; }], ["a canvas 0x0", function () { return sized(document.createElement("canvas"), 0, 0); }], ["an OffscreenCanvas 0x0", function () { return new OffscreenCanvas(0, 0); }],
                 ["a closed ImageBitmap", function () { var b = tile(new OffscreenCanvas(2, 2)).transferToImageBitmap(); b.close(); return b; }], ["an image that never had a source", function () { return new Image(); }],
                 ["a canvas 2x2 painted", function () { return tile(document.createElement("canvas")); }], ["a video element", function () { return document.createElement("video"); }]];
    var WORDS = ["repeat", "bogus"];
    for (var i = 0; i < ORDER.length; i++) for (var j = 0; j < WORDS.length; j++) (function (on, of, word) {
      OUT("pat order | " + name + " | " + on + " | a repetition whose toString gives \"" + word + "\" => " + ask(function () { var log = [], res; try { res = ctxOf(kind).createPattern(of(), {toString: function () { log.push("toString ran"); return word; }}); res = res === null ? "null" : Object.prototype.toString.call(res); } catch (e) { res = "threw " + e.name; } return (log.length ? log.join(" ") : "toString did not run") + ", then " + res; }));
    })(ORDER[i][0], ORDER[i][1], WORDS[j]);
  })(PROTOS[k][0], PROTOS[k][1], PROTOS[k][2]);
}
var USABLE = ''' + json.dumps(usable) + ''', PREPS = ''' + '[' + ', '.join('[%s, %s]' % (json.dumps(p), p) for p in paint_reps) + r'''];
function sourceNamed(n) { for (var i = 0; i < SOURCES.length; i++) if (SOURCES[i][0] === n) return SOURCES[i][1](); }
for (var u = 0; u < USABLE.length; u++) for (var r = 0; r < PREPS.length; r++) for (var a = 0; a < 2; a++) for (var b = 0; b < 2; b++) {
  var key = "pat pixels | " + USABLE[u] + " | " + PREPS[r][0] + " | made by the context of " + KINDS[a] + ", painted by the context of " + KINDS[b], got;
  try { var maker = ctxOf(KINDS[a]), painter = ctxOf(KINDS[b]); painter.fillStyle = maker.createPattern(sourceNamed(USABLE[u]), PREPS[r][1]); painter.fillRect(0, 0, 6, 6); got = rows(painter); } catch (e) { got = ["threw " + e.name, "", "", "", "", ""]; }
  for (var y = 0; y < 6; y++) OUT(key + " | row " + y + " => " + got[y]);
}
for (var a = 0; a < 2; a++) {
  var key = "pat kept | the context of " + KINDS[a] + " | ";
  OUT(key + "the canvas painted over after the pattern was made => " + ask(function () { var c = tile(document.createElement("canvas")), x = ctxOf(KINDS[a]), p = x.createPattern(c, "repeat"); var cx = c.getContext("2d"); cx.fillStyle = "rgb(255,255,255)"; cx.fillRect(0, 0, 2, 2); x.fillStyle = p; x.fillRect(0, 0, 6, 6); return rows(x).join("/"); }));
  OUT(key + "the canvas resized after the pattern was made => " + ask(function () { var c = tile(document.createElement("canvas")), x = ctxOf(KINDS[a]), p = x.createPattern(c, "repeat"); c.width = 1; x.fillStyle = p; x.fillRect(0, 0, 6, 6); return rows(x).join("/"); }));
  OUT(key + "the OffscreenCanvas painted over after the pattern was made => " + ask(function () { var c = tile(new OffscreenCanvas(2, 2)), x = ctxOf(KINDS[a]), p = x.createPattern(c, "repeat"); var cx = c.getContext("2d"); cx.fillStyle = "rgb(255,255,255)"; cx.fillRect(0, 0, 2, 2); x.fillStyle = p; x.fillRect(0, 0, 6, 6); return rows(x).join("/"); }));
  OUT(key + "the bitmap closed after the pattern was made => " + ask(function () { var b = tile(new OffscreenCanvas(2, 2)).transferToImageBitmap(), x = ctxOf(KINDS[a]), p = x.createPattern(b, "repeat"); b.close(); x.fillStyle = p; x.fillRect(0, 0, 6, 6); return rows(x).join("/"); }));
  OUT(key + "the pattern of its own canvas => " + ask(function () { var x = ctxOf(KINDS[a]); x.fillStyle = "rgb(255,0,0)"; x.fillRect(0, 0, 3, 3); var p = x.createPattern(x.canvas, "repeat"); x.clearRect(0, 0, 6, 6); x.fillStyle = p; x.fillRect(0, 0, 6, 6); return rows(x).join("/"); }));
  OUT(key + "fillStyle reads back the pattern => " + ask(function () { var x = ctxOf(KINDS[a]), p = x.createPattern(tile(document.createElement("canvas")), "repeat"); x.fillStyle = p; return x.fillStyle === p; }));
  OUT(key + "strokeStyle takes it and a stroke paints => " + ask(function () { var x = ctxOf(KINDS[a]), p = x.createPattern(tile(document.createElement("canvas")), "repeat"); x.strokeStyle = p; x.lineWidth = 2; x.beginPath(); x.moveTo(0, 1); x.lineTo(6, 1); x.stroke(); return (x.strokeStyle === p) + " " + rows(x).join("/"); }));
  OUT(key + "the pattern survives save and restore => " + ask(function () { var x = ctxOf(KINDS[a]), p = x.createPattern(tile(document.createElement("canvas")), "repeat"); x.fillStyle = p; x.save(); x.fillStyle = "rgb(0,0,255)"; x.restore(); return x.fillStyle === p; }));
  OUT(key + "the pattern after reset => " + ask(function () { var x = ctxOf(KINDS[a]), p = x.createPattern(tile(document.createElement("canvas")), "repeat"); x.fillStyle = p; x.reset(); return String(x.fillStyle) + " " + typeof x.createPattern; }));
  OUT(key + "createPattern after reset => " + ask(function () { var x = ctxOf(KINDS[a]); x.reset(); return x.createPattern(tile(document.createElement("canvas")), "repeat"); }));
  OUT(key + "under a transform => " + ask(function () { var x = ctxOf(KINDS[a]), p = x.createPattern(tile(document.createElement("canvas")), "repeat"); x.translate(1, 1); x.fillStyle = p; x.fillRect(0, 0, 4, 4); return rows(x).join("/"); }));
}
OUT("pat the end => reached");
'''
(here / 'pat.js').write_text(js)
n = 2 * 37 * 17 + 2 * (23 + 9 * 3 + 7 * 2) + 4 * 6 * 2 * 2 * 6 + 2 * 11 + 1
print(len(sources), 'sources;', len(reps), 'repetitions;', n, 'lines')