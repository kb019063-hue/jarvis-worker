function OUT(s) { console.log(s); }
// createPattern with sources that are ready only after something asynchronous: a loaded image, a broken one, bitmaps, an SVG image,
// a canvas whose control was transferred, things of another document. Each source x 6 repetitions x 2 contexts: what the call answers,
// and for a pattern the pixels of a 4x4 fill. An image that fires neither load nor error within 300 ms is asked as it is. The sources are made first, in a fixed order; nothing is printed before all are settled.
var PNG = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAFklEQVR4nAXBAQEAAACAEP9PFyIJhQZA0Qb6h/GnRgAAAABJRU5ErkJggg==';
var SVG = 'data:image/svg+xml,' + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="2" height="2"><rect width="1" height="2" fill="rgb(255,0,0)"/><rect x="1" width="1" height="2" fill="rgb(0,0,255)"/></svg>');
var SVG0 = 'data:image/svg+xml,' + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg"><rect width="1" height="2" fill="rgb(255,0,0)"/></svg>');
var SRC = [], pending = 0, done = false;
function ctx0(kind) { if (kind === 'a canvas') { var c = document.createElement('canvas'); c.width = 4; c.height = 4; return c.getContext('2d'); } return new OffscreenCanvas(4, 4).getContext('2d'); }
var ATONCE = (function () { var out = []; ['a canvas', 'an OffscreenCanvas'].forEach(function (kind) { var i = new Image(); i.src = PNG; var r; try { var q = ctx0(kind).createPattern(i, 'repeat'); r = q === null ? 'null' : Object.prototype.toString.call(q); } catch (e) { r = 'threw ' + e.name; } out.push('pla an image asked in the task that set its src | on ' + kind + ' | complete ' + i.complete + ' | createPattern => ' + r); }); return out; })();

function add(name, value) { SRC.push([name, value]); }
function later(name, start) { var slot = [name, undefined]; SRC.push(slot); pending++; var settled = false; start(function (v) { if (settled) return; settled = true; slot[1] = v; pending--; if (pending === 0) finish(); }); }
function img(src, how) { return function (settle) { var i = how === 'element' ? document.createElement('img') : new Image(); i.onload = function () { i.__loaded = true; settle(i); }; i.onerror = function () { i.__failed = true; settle(i); }; i.src = src; setTimeout(function () { settle(i); }, 300); }; }
function painted() { var c = document.createElement('canvas'); c.width = 2; c.height = 2; var x = c.getContext('2d'); x.fillStyle = 'rgb(255, 0, 0)'; x.fillRect(0, 0, 1, 2); x.fillStyle = 'rgb(0, 0, 255)'; x.fillRect(1, 0, 1, 2); return c; }
later('an image element with a PNG, after its load', img(PNG, 'element'));
later('new Image() with a PNG, after its load', img(PNG));
later('an image with a broken PNG, after its error', img('data:image/png;base64,AAAA'));
later('an image with an SVG of 2 by 2, after its load', img(SVG));
later('an image with an SVG that has no size, after its load', img(SVG0));
later('an image whose src was taken away after its load', function (settle) { img(PNG)(function (i) { i.removeAttribute('src'); settle(i); }); });
later('an image whose src was changed after its load, asked at once', function (settle) { img(PNG)(function (i) { i.onload = i.onerror = null; i.src = SVG; settle(i); }); });
later('an image in the document, after its load', function (settle) { img(PNG, 'element')(function (i) { document.body.appendChild(i); settle(i); }); });
later('an image with width and height attributes of 0, after its load', function (settle) { img(PNG, 'element')(function (i) { i.width = 0; i.height = 0; settle(i); }); });
later('a bitmap of a painted canvas', function (settle) { try { createImageBitmap(painted()).then(settle, function (e) { settle('rejected ' + e.name); }); } catch (e) { settle('threw ' + e.name); } });
later('a bitmap of a loaded image', function (settle) { img(PNG)(function (i) { try { createImageBitmap(i).then(settle, function (e) { settle('rejected ' + e.name); }); } catch (e) { settle('threw ' + e.name); } }); });
later('a bitmap that was closed', function (settle) { try { createImageBitmap(painted()).then(function (b) { b.close(); settle(b); }, function (e) { settle('rejected ' + e.name); }); } catch (e) { settle('threw ' + e.name); } });
later('a bitmap of an ImageData', function (settle) { try { createImageBitmap(new ImageData(new Uint8ClampedArray([255, 0, 0, 255, 0, 0, 255, 255, 255, 0, 0, 255, 0, 0, 255, 255]), 2, 2)).then(settle, function (e) { settle('rejected ' + e.name); }); } catch (e) { settle('threw ' + e.name); } });
later('an SVG image element with a PNG, after its load or 300 ms', function (settle) { var s = document.createElementNS('http://www.w3.org/2000/svg', 'image'); s.onload = function () { settle(s); }; s.onerror = function () { settle(s); }; s.setAttribute('href', PNG); s.setAttribute('width', '2'); s.setAttribute('height', '2'); setTimeout(function () { settle(s); }, 300); });
later('an SVG image element in an svg in the document, after its load or 300 ms', function (settle) { var g = document.createElementNS('http://www.w3.org/2000/svg', 'svg'), s = document.createElementNS('http://www.w3.org/2000/svg', 'image'); s.onload = function () { settle(s); }; s.onerror = function () { settle(s); }; s.setAttribute('href', PNG); s.setAttribute('width', '2'); s.setAttribute('height', '2'); g.appendChild(s); document.body.appendChild(g); setTimeout(function () { settle(s); }, 300); });
add('a canvas whose control went to an OffscreenCanvas', (function () { try { var c = document.createElement('canvas'); c.width = 2; c.height = 2; c.transferControlToOffscreen(); return c; } catch (e) { return 'threw ' + e.name; } })());
add('the OffscreenCanvas that took a canvas over, painted', (function () { try { var c = document.createElement('canvas'); c.width = 2; c.height = 2; var o = c.transferControlToOffscreen(); var x = o.getContext('2d'); x.fillStyle = 'rgb(255, 0, 0)'; x.fillRect(0, 0, 2, 2); return o; } catch (e) { return 'threw ' + e.name; } })());
add('an OffscreenCanvas after transferToImageBitmap', (function () { try { var o = new OffscreenCanvas(2, 2); var x = o.getContext('2d'); x.fillStyle = 'rgb(255, 0, 0)'; x.fillRect(0, 0, 2, 2); o.transferToImageBitmap(); return o; } catch (e) { return 'threw ' + e.name; } })());
add('the bitmap that transferToImageBitmap gave', (function () { try { var o = new OffscreenCanvas(2, 2); var x = o.getContext('2d'); x.fillStyle = 'rgb(255, 0, 0)'; x.fillRect(0, 0, 2, 2); return o.transferToImageBitmap(); } catch (e) { return 'threw ' + e.name; } })());
later('a canvas of a frame, painted', function (settle) { var f = document.getElementById('fr'); var go = function () { try { var c = f.contentDocument.getElementById('c'); var x = c.getContext('2d'); x.fillStyle = 'rgb(0, 0, 255)'; x.fillRect(0, 0, 2, 2); settle(c); } catch (e) { settle('threw ' + e.name); } }; if (f.contentDocument && f.contentDocument.getElementById('c')) go(); else { f.onload = go; setTimeout(function () { go(); }, 300); } });
later('an image made by the frame\'s Image, after its load', function (settle) { try { var W = document.getElementById('fr').contentWindow; var i = new W.Image(); i.onload = function () { settle(i); }; i.onerror = function () { settle(i); }; i.src = PNG; setTimeout(function () { settle(i); }, 300); } catch (e) { settle('threw ' + e.name); } });
later('a canvas of a document made by createHTMLDocument', function (settle) { try { var d = document.implementation.createHTMLDocument(''); var c = d.createElement('canvas'); c.width = 2; c.height = 2; var x = c.getContext('2d'); x.fillStyle = 'rgb(0, 0, 255)'; x.fillRect(0, 0, 2, 2); settle(c); } catch (e) { settle('threw ' + e.name); } });
later('an image of a document made by createHTMLDocument, 300 ms after src', function (settle) { try { var d = document.implementation.createHTMLDocument(''); var i = d.createElement('img'); i.onload = function () { settle(i); }; i.onerror = function () { settle(i); }; i.src = PNG; setTimeout(function () { settle(i); }, 300); } catch (e) { settle('threw ' + e.name); } });
var REPS = [['"repeat"', 'repeat'], ['"no-repeat"', 'no-repeat'], ['""', ''], ['null', null], ['undefined', undefined], ['"bogus"', 'bogus']];
function ctx(kind) { if (kind === 'a canvas') { var c = document.createElement('canvas'); c.width = 4; c.height = 4; return c.getContext('2d'); } return new OffscreenCanvas(4, 4).getContext('2d'); }
function finish() {
  if (done) return; done = true;
  SRC.forEach(function (s) {
    var name = s[0], v = s[1];
    OUT('pla ' + name + ' | the source => ' + (typeof v === 'string' ? v : v === undefined ? 'never settled' : Object.prototype.toString.call(v) + (v.__failed ? ', its error fired' : v.__loaded ? ', its load fired' : '') + ('complete' in v ? ', complete ' + v.complete + ', natural ' + v.naturalWidth + 'x' + v.naturalHeight : '') + ('width' in v && !('complete' in v) && typeof v.width === 'number' ? ', ' + v.width + 'x' + v.height : '')));
    if (typeof v === 'string' || v === undefined) return;
    ['a canvas', 'an OffscreenCanvas'].forEach(function (kind) {
      REPS.forEach(function (r) {
        var key = 'pla ' + name + ' | on ' + kind + ' | ' + r[0], x, p;
        try { x = ctx(kind); } catch (e) { OUT(key + ' | the context => threw ' + e.name); return; }
        try { p = x.createPattern(v, r[1]); } catch (e) { OUT(key + ' | createPattern => threw ' + e.name); return; }
        OUT(key + ' | createPattern => ' + (p === null ? 'null' : Object.prototype.toString.call(p)));
        if (p === null) return;
        try { x.fillStyle = p; x.fillRect(0, 0, 4, 4); var d = x.getImageData(0, 0, 4, 4).data, rows = []; for (var y = 0; y < 4; y++) { var row = []; for (var q = 0; q < 4; q++) { var o = (y * 4 + q) * 4; row.push(d[o] + ',' + d[o + 1] + ',' + d[o + 2] + ',' + d[o + 3]); } rows.push(row.join(' ')); } OUT(key + ' | the fill => ' + rows.join(' / ')); } catch (e) { OUT(key + ' | the fill => threw ' + e.name); }
      });
    });
  });
  ATONCE.forEach(OUT);
  OUT('pla the end => reached');
}
setTimeout(function () { finish(); }, 3000);
