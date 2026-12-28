#!/usr/bin/env python3
"""CanvasGradient (#1037): the interface, every factory with every kind of argument, addColorStop, what a gradient paints, on a canvas and off screen."""
# Original independent 752-question generator supplied by Lander on PR1037.
# Run from an ignored output directory; writes grad.html and grad.js there.
# The original asynchronous worker tail is not graded by chrome.sh; real worker
# cloning assertions live in the native suite. Keep the synchronous page intact.
import json
vals = [('no argument', None), ('undefined', 'undefined'), ('null', 'null'), ('a string', '"x"'), ('a numeric string', '"5"'), ('NaN', 'NaN'), ('Infinity', 'Infinity'), ('minus Infinity', '-Infinity'), ('an object', '{}'),
        ('an object with valueOf', '{valueOf: function () { return 3; }}'), ('an object whose valueOf throws', '{valueOf: function () { throw new RangeError("r"); }}'), ('a symbol', 'Symbol()'), ('true', 'true'), ('an array', '[4]'), ('a negative', '-5'), ('a float', '0.5'), ('a number too large for a float', '1e39')]
factories = [('createLinearGradient', 4, '0, 0, 10, 0'), ('createRadialGradient', 6, '5, 5, 1, 5, 5, 4'), ('createConicGradient', 3, '0, 5, 5')]
cases = []
def add(q, b): cases.append([q, b])
for kind, ctx in (('canvas', 'C()'), ('offscreen', 'O()')):
    for name, arity, good in factories:
        g = [x.strip() for x in good.split(',')]
        add('%s %s(%s)' % (kind, name, good), 'var r = %s.%s(%s); return show(r);' % (ctx, name, good))
        for n in range(0, arity + 2):
            args = ', '.join((g + ['1', '2'])[:n])
            add('%s %s with %d arguments' % (kind, name, n), 'var r = %s.%s(%s); return show(r);' % (ctx, name, args))
        for pos in range(arity):
            for label, src in vals:
                if src is None: continue
                a = list(g); a[pos] = src
                add('%s %s argument %d %s' % (kind, name, pos + 1, label), 'var r = %s.%s(%s); return show(r);' % (ctx, name, ', '.join(a)))
        add('%s %s converts its arguments in order' % (kind, name), 'var log = []; function v(n) { return {valueOf: function () { log.push(n); return n; }}; } try { %s.%s(%s); } catch (e) { log.push(e.name); } return log.join(" ");' % (ctx, name, ', '.join('v(%d)' % i for i in range(arity))))
        add('%s %s stops at a bad argument' % (kind, name), 'var log = []; function v(n) { return {valueOf: function () { log.push(n); return n; }}; } try { %s.%s(%s); } catch (e) { log.push(e.name); } return log.join(" ");' % (ctx, name, ', '.join(['v(0)', 'NaN'] + ['v(%d)' % i for i in range(2, arity)])))
        add('%s %s: length, name' % (kind, name), 'var f = %s.%s; return f.length + " " + f.name;' % (ctx, name))
        add('%s %s on another receiver' % (kind, name), 'return show(%s.%s.call({}, %s));' % (ctx, name, good))
        add('%s %s: two calls give two objects' % (kind, name), 'var c = %s; return c.%s(%s) === c.%s(%s);' % (ctx, name, good, name, good))
    add('%s radial with a negative first radius' % kind, 'return show(%s.createRadialGradient(0, 0, -1, 0, 0, 1));' % ctx)
    add('%s radial with a negative second radius' % kind, 'return show(%s.createRadialGradient(0, 0, 1, 0, 0, -1));' % ctx)
    add('%s radial with both radii 0' % kind, 'return show(%s.createRadialGradient(0, 0, 0, 0, 0, 0));' % ctx)
    # addColorStop
    offsets = [('0', '0'), ('1', '1'), ('0.5', '0.5'), ('-0', '-0'), ('minus 0.1', '-0.1'), ('1.1', '1.1'), ('NaN', 'NaN'), ('Infinity', 'Infinity'), ('a string 0.5', '"0.5"'), ('a word', '"x"'), ('undefined', 'undefined'), ('null', 'null'), ('an object', '{}'),
               ('true', 'true'), ('a symbol', 'Symbol()'), ('an object whose valueOf throws', '{valueOf: function () { throw new RangeError("r"); }}'), ('2', '2'), ('1e-320', '1e-320'), ('1 plus epsilon', '1.0000000000000002'), ('minus a tiny', '-1e-320')]
    colours = [('red', '"red"'), ('hex', '"#123456"'), ('short hex', '"#123"'), ('rgb', '"rgb(1, 2, 3)"'), ('rgba', '"rgba(1, 2, 3, 0.5)"'), ('hsl', '"hsl(120, 50%, 50%)"'), ('transparent', '"transparent"'), ('currentcolor', '"currentcolor"'),
               ('upper case', '"RED"'), ('with spaces', '" red "'), ('nonsense', '"nonsense"'), ('empty', '""'), ('a number', '5'), ('undefined', 'undefined'), ('null', 'null'), ('an object', '{}'), ('an object with toString', '{toString: function () { return "blue"; }}'),
               ('a symbol', 'Symbol()'), ('an object whose toString throws', '{toString: function () { throw new RangeError("r"); }}'), ('var()', '"var(--x)"'), ('inherit', '"inherit"'), ('a system colour', '"canvastext"'), ('color-mix', '"color-mix(in srgb, red, blue)"'),
               ('rgb with a slash', '"rgb(1 2 3 / 50%)"'), ('a gradient', '"linear-gradient(red, blue)"'), ('hex with 5 digits', '"#12345"'), ('url', '"url(x)"')]
    for ol, osrc in offsets:
        add('%s addColorStop(%s, red)' % (kind, ol), 'var g = %s.createLinearGradient(0, 0, 10, 0); return show(g.addColorStop(%s, "red"));' % (ctx, osrc))
    for cl, csrc in colours:
        add('%s addColorStop(0, %s)' % (kind, cl), 'var g = %s.createLinearGradient(0, 0, 10, 0); return show(g.addColorStop(0, %s));' % (ctx, csrc))
    for fac, good in (('createRadialGradient', '5, 5, 1, 5, 5, 4'), ('createConicGradient', '0, 5, 5')):
        for ol, osrc in offsets[:8]:
            add('%s %s addColorStop(%s, red)' % (kind, fac, ol), 'var g = %s.%s(%s); return show(g.addColorStop(%s, "red"));' % (ctx, fac, good, osrc))
    for q, b in [
     ('addColorStop()', 'return show(G().addColorStop());'), ('addColorStop(0)', 'return show(G().addColorStop(0));'), ('addColorStop(0, red, 1)', 'return show(G().addColorStop(0, "red", 1));'),
     ('addColorStop: a bad offset before a bad colour', 'var log = []; try { G().addColorStop(2, {toString: function () { log.push("colour"); return "nonsense"; }}); } catch (e) { log.push(e.name); } return log.join(" ");'),
     ('addColorStop: the offset is converted before the colour', 'var log = []; try { G().addColorStop({valueOf: function () { log.push("offset"); return 0; }}, {toString: function () { log.push("colour"); return "red"; }}); } catch (e) { log.push(e.name); } return log.join(" ");'),
     ('addColorStop: a bad colour throws what', 'try { G().addColorStop(0, "nonsense"); return "no throw"; } catch (e) { return [e.name, e.constructor === DOMException, e.code, e instanceof Error].join(" "); }'),
     ('addColorStop: a bad offset throws what', 'try { G().addColorStop(2, "red"); return "no throw"; } catch (e) { return [e.name, e.constructor === DOMException, e.code, e instanceof Error].join(" "); }'),
     ('addColorStop: length, name', 'var f = G().addColorStop; return f.length + " " + f.name;'),
     ('addColorStop on another receiver', 'return show(G().addColorStop.call({}, 0, "red"));'),
     ('addColorStop on a pattern', 'var c = CTX(); var p = c.createPattern(document.createElement("canvas"), "repeat"); return show(G().addColorStop.call(p, 0, "red"));'),
     ('addColorStop of one gradient on another', 'var a = G(), b = G(); return show(a.addColorStop.call(b, 0, "red"));'),
     ('the same method on every gradient', 'return G().addColorStop === G().addColorStop;'),
     ('the method is on the prototype', 'return [G().hasOwnProperty("addColorStop"), CanvasGradient.prototype.hasOwnProperty("addColorStop")].join(" ");'),
     ('typeof CanvasGradient', 'return typeof CanvasGradient;'), ('CanvasGradient.name length', 'return CanvasGradient.name + " " + CanvasGradient.length;'), ('new CanvasGradient()', 'return show(new CanvasGradient());'), ('CanvasGradient()', 'return show(CanvasGradient());'),
     ('String(CanvasGradient.prototype)', 'return String(CanvasGradient.prototype);'), ('toStringTag descriptor', 'var d = Object.getOwnPropertyDescriptor(CanvasGradient.prototype, Symbol.toStringTag); return d ? [d.value, d.writable, d.enumerable, d.configurable].join(" ") : "none";'),
     ('own names of the prototype', 'return Object.getOwnPropertyNames(CanvasGradient.prototype).sort().join(",");'), ('keys of the prototype', 'return Object.keys(CanvasGradient.prototype).sort().join(",");'),
     ('prototype of the prototype', 'return Object.getPrototypeOf(CanvasGradient.prototype) === Object.prototype;'), ('constructor', 'return CanvasGradient.prototype.constructor === CanvasGradient;'),
     ('descriptor on window', 'var d = Object.getOwnPropertyDescriptor(window, "CanvasGradient"); return d ? [typeof d.value, d.writable, d.enumerable, d.configurable].join(" ") : "none";'),
     ('descriptor of prototype', 'var d = Object.getOwnPropertyDescriptor(CanvasGradient, "prototype"); return [d.writable, d.enumerable, d.configurable].join(" ");'),
     ('descriptor of addColorStop', 'var d = Object.getOwnPropertyDescriptor(CanvasGradient.prototype, "addColorStop"); return d ? [typeof d.value, d.writable, d.enumerable, d.configurable].join(" ") : "none";'),
     ('instanceof', 'return [G() instanceof CanvasGradient, G() instanceof Object, CTX().createRadialGradient(0, 0, 1, 0, 0, 2) instanceof CanvasGradient, CTX().createConicGradient(0, 0, 0) instanceof CanvasGradient].join(" ");'),
     ('String of a gradient', 'return String(G());'), ('Object.prototype.toString', 'return Object.prototype.toString.call(G());'), ('own names of a gradient', 'return Object.getOwnPropertyNames(G()).sort().join(",");'), ('keys, for-in', 'var k = []; for (var p in G()) k.push(p); return Object.keys(G()).join(",") + " | " + k.join(",");'),
     ('JSON of a gradient', 'return JSON.stringify(G());'), ('prototype of a gradient', 'return Object.getPrototypeOf(G()) === CanvasGradient.prototype;'), ('an expando', 'var g = G(); g.zz = 1; return g.zz;'), ('extensible, frozen', 'var g = G(); return [Object.isExtensible(g), Object.isFrozen(g)].join(" ");'),
     ('a prototype method added later is seen', 'CanvasGradient.prototype.zz9 = function () { return "seen"; }; var r = G().zz9(); delete CanvasGradient.prototype.zz9; return r;'),
     ('addColorStop replaced on the prototype', 'var old = CanvasGradient.prototype.addColorStop; CanvasGradient.prototype.addColorStop = function () { return "mine"; }; var r = G().addColorStop(0, "red"); CanvasGradient.prototype.addColorStop = old; return r;'),
     ('the same interface off screen', 'return [O().createLinearGradient(0, 0, 1, 0) instanceof CanvasGradient, Object.getPrototypeOf(O().createLinearGradient(0, 0, 1, 0)) === Object.getPrototypeOf(G())].join(" ");'),
     ('typeof CanvasPattern', 'return typeof CanvasPattern;'), ('a pattern is no gradient', 'var p = CTX().createPattern(document.createElement("canvas"), "repeat"); return [p instanceof CanvasGradient, Object.prototype.toString.call(p)].join(" ");'),
     ('fillStyle gives the gradient back', 'var c = CTX(), g = c.createLinearGradient(0, 0, 10, 0); c.fillStyle = g; return [c.fillStyle === g, show(c.fillStyle)].join(" ");'),
     ('strokeStyle gives the gradient back', 'var c = CTX(), g = c.createLinearGradient(0, 0, 10, 0); c.strokeStyle = g; return [c.strokeStyle === g, show(c.strokeStyle)].join(" ");'),
     ('fillStyle after save and restore', 'var c = CTX(), g = c.createLinearGradient(0, 0, 10, 0); c.fillStyle = g; c.save(); c.fillStyle = "red"; c.restore(); return [c.fillStyle === g, show(c.fillStyle)].join(" ");'),
     ('fillStyle of an offscreen context after save and restore', 'var c = O(), g = c.createLinearGradient(0, 0, 10, 0); c.fillStyle = g; c.save(); c.fillStyle = "red"; c.restore(); return [c.fillStyle === g, show(c.fillStyle)].join(" ");'),
     ('a gradient of one context as the fillStyle of another', 'var a = CTX(), b = CTX(), g = a.createLinearGradient(0, 0, 10, 0); g.addColorStop(0, "red"); g.addColorStop(1, "red"); b.fillStyle = g; b.fillRect(0, 0, 2, 2); return [b.fillStyle === g, px(b, 0, 0)].join(" ");'),
     ('a canvas gradient as the fillStyle of an offscreen context', 'var a = CTX(), b = O(), g = a.createLinearGradient(0, 0, 10, 0); g.addColorStop(0, "red"); g.addColorStop(1, "red"); b.fillStyle = g; b.fillRect(0, 0, 2, 2); return [b.fillStyle === g, px(b, 0, 0)].join(" ");'),
     ('a plain object as fillStyle is not taken', 'var c = CTX(); c.fillStyle = "#010203"; c.fillStyle = {addColorStop: function () {}}; return show(c.fillStyle);'),
     ('an object with the prototype of a gradient as fillStyle', 'var c = CTX(); c.fillStyle = "#010203"; c.fillStyle = Object.create(CanvasGradient.prototype); return show(c.fillStyle);'),
     ('stops added after it became the fillStyle are painted', 'var c = CTX(), g = c.createLinearGradient(0, 0, 10, 0); c.fillStyle = g; g.addColorStop(0, "#00ff00"); g.addColorStop(1, "#00ff00"); c.fillRect(0, 0, 4, 4); return px(c, 1, 1);'),
     ('a gradient with no stop paints nothing', 'var c = CTX(), g = c.createLinearGradient(0, 0, 10, 0); c.fillStyle = g; c.fillRect(0, 0, 4, 4); return px(c, 1, 1);'),
     ('a gradient with one stop', 'var c = CTX(), g = c.createLinearGradient(0, 0, 10, 0); g.addColorStop(0.5, "#0000ff"); c.fillStyle = g; c.fillRect(0, 0, 10, 4); return px(c, 1, 1) + " " + px(c, 8, 1);'),
     ('a linear gradient of no length paints nothing', 'var c = CTX(), g = c.createLinearGradient(5, 5, 5, 5); g.addColorStop(0, "red"); g.addColorStop(1, "blue"); c.fillStyle = g; c.fillRect(0, 0, 10, 4); return px(c, 1, 1);'),
     ('linear, red to blue: the ends', 'var c = CTX(), g = c.createLinearGradient(0, 0, 100, 0); g.addColorStop(0, "#ff0000"); g.addColorStop(1, "#0000ff"); c.fillStyle = g; c.fillRect(0, 0, 100, 4); return px(c, 0, 1) + " | " + px(c, 99, 1);'),
     ('linear, red to blue: the middle', 'var c = CTX(), g = c.createLinearGradient(0, 0, 100, 0); g.addColorStop(0, "#ff0000"); g.addColorStop(1, "#0000ff"); c.fillStyle = g; c.fillRect(0, 0, 100, 4); return near(px(c, 50, 1), [127, 0, 127, 255], 4);'),
     ('linear, beyond its ends', 'var c = CTX(), g = c.createLinearGradient(20, 0, 40, 0); g.addColorStop(0, "#ff0000"); g.addColorStop(1, "#0000ff"); c.fillStyle = g; c.fillRect(0, 0, 100, 4); return px(c, 5, 1) + " | " + px(c, 80, 1);'),
     ('linear, two stops at one offset', 'var c = CTX(), g = c.createLinearGradient(0, 0, 100, 0); g.addColorStop(0.5, "#ff0000"); g.addColorStop(0.5, "#0000ff"); c.fillStyle = g; c.fillRect(0, 0, 100, 4); return px(c, 20, 1) + " | " + px(c, 80, 1);'),
     ('linear, stops added out of order', 'var c = CTX(), g = c.createLinearGradient(0, 0, 100, 0); g.addColorStop(1, "#0000ff"); g.addColorStop(0, "#ff0000"); c.fillStyle = g; c.fillRect(0, 0, 100, 4); return px(c, 0, 1) + " | " + px(c, 99, 1);'),
     ('linear, with alpha', 'var c = CTX(), g = c.createLinearGradient(0, 0, 100, 0); g.addColorStop(0, "rgba(255, 0, 0, 0)"); g.addColorStop(1, "rgba(255, 0, 0, 0)"); c.fillStyle = g; c.fillRect(0, 0, 100, 4); return px(c, 50, 1);'),
     ('radial: centre and edge', 'var c = CTX(), g = c.createRadialGradient(50, 50, 0, 50, 50, 40); g.addColorStop(0, "#ff0000"); g.addColorStop(1, "#0000ff"); c.fillStyle = g; c.fillRect(0, 0, 100, 100); return px(c, 50, 50) + " | " + px(c, 2, 2);'),
     ('conic: right of the centre and left of it', 'var c = CTX(), g = c.createConicGradient(0, 50, 50); g.addColorStop(0, "#ff0000"); g.addColorStop(0.5, "#0000ff"); g.addColorStop(1, "#ff0000"); c.fillStyle = g; c.fillRect(0, 0, 100, 100); return near(px(c, 90, 51), [255, 0, 0, 255], 12) + " | " + near(px(c, 10, 49), [0, 0, 255, 255], 12);'),
     ('stroke with a gradient', 'var c = CTX(), g = c.createLinearGradient(0, 0, 100, 0); g.addColorStop(0, "#00ff00"); g.addColorStop(1, "#00ff00"); c.strokeStyle = g; c.lineWidth = 6; c.strokeRect(10, 10, 50, 50); return px(c, 10, 30);'),
     ('a gradient under a transform', 'var c = CTX(), g = c.createLinearGradient(0, 0, 10, 0); g.addColorStop(0, "#ff0000"); g.addColorStop(1, "#0000ff"); c.scale(10, 1); c.fillStyle = g; c.fillRect(0, 0, 10, 4); return px(c, 0, 1) + " | " + px(c, 99, 1);'),
     ('a gradient with globalAlpha', 'var c = CTX(), g = c.createLinearGradient(0, 0, 10, 0); g.addColorStop(0, "#ff0000"); g.addColorStop(1, "#ff0000"); c.globalAlpha = 0.5; c.fillStyle = g; c.fillRect(0, 0, 10, 4); return near(px(c, 1, 1), [255, 0, 0, 128], 2);'),
     ('text filled with a gradient', 'var c = CTX(), g = c.createLinearGradient(0, 0, 100, 0); g.addColorStop(0, "#00ff00"); g.addColorStop(1, "#00ff00"); c.fillStyle = g; c.font = "60px monospace"; c.fillText("MMM", 0, 60); var d = c.getImageData(0, 0, 100, 100).data, n = 0, bad = 0; for (var i = 0; i < d.length; i += 4) if (d[i + 3] === 255) { n++; if (d[i] !== 0 || d[i + 1] !== 255 || d[i + 2] !== 0) bad++; } return (n > 0) + " " + bad;'),
     ('a gradient given to a worker', 'try { var w = new Worker("data:text/javascript,"); w.postMessage(G()); return "posted"; } catch (e) { return e.name; }'),
     ('structuredClone of a gradient', 'try { structuredClone(G()); return "cloned"; } catch (e) { return e.name; }'),
    ]: add('%s %s' % (kind, q), b.replace('G()', '%s.createLinearGradient(0, 0, 10, 0)' % ctx).replace('CTX()', ctx))
js = r'''function OUT(s) { console.log(s); }
var CASES = @@CASES@@;
window.C = function () { var cv = document.createElement("canvas"); cv.width = 100; cv.height = 100; return cv.getContext("2d"); };
window.O = function () { return new OffscreenCanvas(100, 100).getContext("2d"); };
window.show = function (r) { if (r === undefined) return "undefined"; if (r === null) return "null"; if (typeof r === "object" || typeof r === "function") return Object.prototype.toString.call(r); return typeof r + " " + String(r); };
window.px = function (c, x, y) { var d = c.getImageData(x, y, 1, 1).data; return [d[0], d[1], d[2], d[3]].join(","); };
window.near = function (s, want, by) { var p = s.split(",").map(Number); for (var i = 0; i < 4; i++) if (Math.abs(p[i] - want[i]) > by) return "far: " + s; return "near " + want.join(","); };
for (var i = 0; i < CASES.length; i++) {
  var a; try { a = String((0, eval)("(function () { " + CASES[i][1] + " })")()); } catch (e) { a = "threw " + (e && e.name); }
  OUT("grad " + CASES[i][0] + " => " + a);
}
// in a worker
var src = 'var out = []; function ask(q, f) { var a; try { a = String(f()); } catch (e) { a = "threw " + (e && e.name); } out.push("grad worker " + q + " => " + a); }' +
  'ask("typeof CanvasGradient", function () { return typeof CanvasGradient; });' +
  'ask("a gradient", function () { var c = new OffscreenCanvas(10, 10).getContext("2d"); var g = c.createLinearGradient(0, 0, 10, 0); return Object.prototype.toString.call(g) + " " + (g instanceof CanvasGradient) + " " + (Object.getPrototypeOf(g) === CanvasGradient.prototype); });' +
  'ask("new CanvasGradient()", function () { return new CanvasGradient(); });' +
  'ask("addColorStop on another receiver", function () { var c = new OffscreenCanvas(10, 10).getContext("2d"); return c.createLinearGradient(0, 0, 10, 0).addColorStop.call({}, 0, "red"); });' +
  'ask("addColorStop(2, red)", function () { var c = new OffscreenCanvas(10, 10).getContext("2d"); return c.createLinearGradient(0, 0, 10, 0).addColorStop(2, "red"); });' +
  'ask("addColorStop(0, nonsense)", function () { var c = new OffscreenCanvas(10, 10).getContext("2d"); return c.createLinearGradient(0, 0, 10, 0).addColorStop(0, "nonsense"); });' +
  'ask("createLinearGradient(NaN)", function () { var c = new OffscreenCanvas(10, 10).getContext("2d"); return c.createLinearGradient(NaN, 0, 10, 0); });' +
  'ask("own names of the prototype", function () { return Object.getOwnPropertyNames(CanvasGradient.prototype).sort().join(","); });' +
  'ask("it paints", function () { var c = new OffscreenCanvas(10, 10).getContext("2d"); var g = c.createLinearGradient(0, 0, 10, 0); g.addColorStop(0, "#00ff00"); g.addColorStop(1, "#00ff00"); c.fillStyle = g; c.fillRect(0, 0, 10, 10); var d = c.getImageData(1, 1, 1, 1).data; return [d[0], d[1], d[2], d[3]].join(","); });' +
  'postMessage(out);';
var done = false;
function finish(lines) { if (done) return; done = true; for (var i = 0; i < lines.length; i++) OUT(lines[i]); OUT("grad the end => reached"); }
try {
  var w = new Worker(URL.createObjectURL(new Blob([src], {type: "text/javascript"})));
  w.onmessage = function (e) { finish(e.data); };
  w.onerror = function (e) { finish(["grad worker => failed"]); };
  setTimeout(function () { finish(["grad worker => no answer"]); }, 3000);
} catch (e) { finish(["grad worker => threw " + e.name]); }
'''
open('grad.js', 'w').write(js.replace('@@CASES@@', json.dumps(cases)))
open('grad.html', 'w').write('<!doctype html><html><head><style>html,body{margin:0}</style></head><body></body></html>\n')
print('grad', len(cases), 'cases')
