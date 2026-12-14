#!/usr/bin/env python3
"""A value that is not closed when the input ends (#998): every door a declaration comes through."""
import json
from pathlib import Path
JS = r'''function OUT(s) { console.log(s); }
var CASES = @@CASES@@;
function q(s) { return s.split(" => ").join(" =\u200b> ").split("\n").join("\\n").split("\t").join("\\t"); }
function show(v) { return v === undefined ? "undefined" : v === null ? "null" : JSON.stringify(String(v)); }
function tryit(f) { try { return f(); } catch (e) { return "threw " + e.name; } }
function camel(p) { return p.replace(/-([a-z])/g, function (m, c) { return c.toUpperCase(); }); }
var host = document.getElementById("host");
for (var c = 0; c < CASES.length; c++) {
  var p = CASES[c][0], text = CASES[c][1], pre = CASES[c][2] || "", label = "eof " + (pre ? pre + " | " : "") + p + ": " + text;
  var el = document.createElement("div"); el.setAttribute("style", pre + p + ": " + text); host.appendChild(el);
  var cs = getComputedStyle(el);
  OUT(q(label) + " | attr | value => " + show(el.style.getPropertyValue(p)));
  OUT(q(label) + " | attr | priority => " + show(el.style.getPropertyPriority(p)));
  OUT(q(label) + " | attr | cssText => " + show(el.style.cssText));
  OUT(q(label) + " | attr | computed => " + show(cs.getPropertyValue(p)));
  OUT(q(label) + " | attr | box => " + Math.round(el.getBoundingClientRect().width * 100) / 100 + " " + Math.round(el.getBoundingClientRect().height * 100) / 100);
  host.removeChild(el);
  var e2 = document.createElement("div"); e2.style.cssText = pre + p + ": " + text;
  OUT(q(label) + " | cssText= | value => " + show(e2.style.getPropertyValue(p)));
  OUT(q(label) + " | cssText= | cssText => " + show(e2.style.cssText));
  var e3 = document.createElement("div"); if (pre) e3.setAttribute("style", pre); var r3 = tryit(function () { return e3.style.setProperty(p, text); });
  OUT(q(label) + " | setProperty | value => " + show(e3.style.getPropertyValue(p)) + (r3 === undefined ? "" : " " + r3));
  OUT(q(label) + " | setProperty | cssText => " + show(e3.style.cssText));
  if (p.indexOf("--") !== 0) { var e4 = document.createElement("div"); e4.style[camel(p)] = text; OUT(q(label) + " | setter | value => " + show(e4.style.getPropertyValue(p)) + " " + show(e4.style[camel(p)])); }
  var st = document.createElement("style"); st.textContent = "#t" + c + " { " + pre + p + ": " + text + " } #u" + c + " { color: rgb(9, 9, 9) }"; document.head.appendChild(st);
  var e5 = document.createElement("div"); e5.id = "t" + c; host.appendChild(e5);
  var rules = st.sheet ? st.sheet.cssRules : [], rule = rules[0];
  OUT(q(label) + " | sheet, closed | rules => " + rules.length + (rule ? " " + show(rule.cssText) : ""));
  OUT(q(label) + " | sheet, closed | computed => " + show(getComputedStyle(e5).getPropertyValue(p)));
  st.textContent = "#t" + c + " { " + pre + p + ": " + text;
  rules = st.sheet ? st.sheet.cssRules : []; rule = rules[0];
  OUT(q(label) + " | sheet, at its end | rules => " + rules.length + (rule ? " " + show(rule.cssText) : ""));
  OUT(q(label) + " | sheet, at its end | value => " + (rule ? show(rule.style.getPropertyValue(p)) : "no rule"));
  OUT(q(label) + " | sheet, at its end | computed => " + show(getComputedStyle(e5).getPropertyValue(p)));
  st.textContent = "";
  var r6 = tryit(function () { return st.sheet.insertRule("#t" + c + " { " + pre + p + ": " + text, 0); });
  rules = st.sheet ? st.sheet.cssRules : []; rule = rules[0];
  OUT(q(label) + " | insertRule | result => " + r6 + " " + rules.length + (rule ? " " + show(rule.cssText) : ""));
  OUT(q(label) + " | insertRule | computed => " + show(getComputedStyle(e5).getPropertyValue(p)));
  host.removeChild(e5); document.head.removeChild(st);
  OUT(q(label) + " | CSS.supports | two arguments, one => " + tryit(function () { return CSS.supports(p, text); }) + " " + tryit(function () { return CSS.supports("(" + p + ": " + text + ")"); }) + " " + tryit(function () { return CSS.supports("(" + p + ": " + text); }));
}
OUT("eof the end => reached");
'''
CALC = ['calc(1px + 2px', 'calc(1px', 'calc(', 'calc(1px +', 'calc(1px + ', 'calc((1px + 2px) * 2', 'calc((1px + 2px', 'calc(1px + (2px * 3', 'calc(1px + 2px)', 'calc(1px + 2px) ',
        'min(1px, 2px', 'max(1px, 2px', 'clamp(1px, 2px, 3px', 'calc(min(1px, 2px', 'calc(1em + 10%', 'calc(100% - 10px', 'calc(1px + 2', 'calc(1 + 2px', 'calc(1px * 2', 'calc(2 * 1px',
        'calc(1px / 0', 'calc(1px+2px', 'calc(1px + 2px /* c', 'calc(1px + 2px /* c */', 'calc(1px /* a:b */ + 2px', 'calc(1/**/px', 'calc(1px + 2px !important', 'calc(1px + 2px; height: 7px',
        'calc(1px + 2px }', 'calc(1px + 2px\n', 'calc(1px + 2px\t ', 'calc(1px + var(--u', 'var(--u', 'var(--u, 5px', 'calc(var(--u) + 1px', 'calc(1px + 2px\\', 'calc(1px + "x', 'calc(1px + url(x',
        'CALC(1PX + 2PX', '-webkit-calc(1px + 2px', 'calc(1px + 2px))', 'calc[1px', 'calc(1px + 2px]', 'calc({1px', 'calc(1e1px', 'calc(.5px + .5px', 'calc(+1px - -1px', 'calc(1px - 1px',
        'calc(infinity * 1px', 'calc(pi * 1px', 'calc(sin(30deg) * 10px', 'calc(mod(7px, 3px)', 'calc(round(7.4px, 1px', 'calc(abs(-5px', 'calc(1px + 2px) !important', 'calc(1px + 2px !IMPORTANT',
        'calc( 1px + 2px', 'calc(1px  +  2px ', 'calc(1px + 2px;', 'calc(1px + 2px);', 'calc(1px + 2px /', 'calc(1px + 2px /*', 'calc(1px + 2px /* */ ', 'calc(1px +/**/2px', 'calc(1px + 2px\\)', 'calc(1px + 2p\\78',
        'calc(calc(1px + 2px', 'calc(calc(1px + 2px)', 'calc(1px + 2px', '1px', 'calc(3px', 'calc(50%', 'calc(1em', 'calc(1vw + 1px', 'calc(10px - 20px', 'calc(-5px', 'calc(1px * (2 + 3', 'calc(1px * (2 + 3)']
LENGTH_PROPS = [('width', ''), ('height', ''), ('margin-left', ''), ('padding-left', ''), ('font-size', ''), ('line-height', ''), ('top', 'position:relative;'), ('border-left-width', 'border-left-style:solid;'),
                ('flex-basis', ''), ('letter-spacing', ''), ('text-indent', ''), ('--x', ''), ('margin', ''), ('padding', ''), ('border-radius', ''), ('gap', ''), ('inset', 'position:relative;'), ('min-width', ''), ('max-height', ''), ('border-width', 'border-style:solid;')]
cases = []
for i, (p, pre) in enumerate(LENGTH_PROPS):
    for j, v in enumerate(CALC):
        if i > 3 and j % 3 != i % 3 and j > 8: continue
        cases.append([p, v, pre])
# the declaration before or after it, and what follows the colon
for v in ('calc(1px + 2px', 'calc(1px'):
    cases.append(['width', v, 'height: 5px; '])
    cases.append(['width', v, 'height: calc(2px + 3px; '])
    cases.append(['width', v, 'width: 9px; '])
    cases.append(['width', v, '/* width: 4px; */ '])
    cases.append(['width', v, 'color: red; /* a:b */ '])
    cases.append(['width', v, 'content: "a:b;c"; '])
    cases.append(['width', v, 'background: url(a:b); '])
    cases.append(['width', v, '--y: {a:b}; '])
    cases.append(['width', v, 'height: 5px;; ; '])
    cases.append(['width', v, 'bogus; '])
    cases.append(['width', v, 'bogus: calc(1px; '])
    cases.append(['WIDTH', v, ''])
    cases.append(['width ', v, ''])
    cases.append(['width/**/', v, ''])
OTHER = [
    ('opacity', ['calc(0.2 + 0.3', 'calc(1 / 4', 'calc(0.5', 'min(0.2, 0.5']), ('z-index', ['calc(1 + 2', 'calc(3', 'max(1, 2']), ('order', ['calc(1 + 2']), ('flex-grow', ['calc(1 + 2', 'calc(2']),
    ('font-weight', ['calc(300 + 400', 'calc(700']), ('transition-duration', ['calc(1s + 1s', 'calc(100ms']), ('rotate', ['calc(10deg + 5deg', 'calc(1turn']), ('aspect-ratio', ['calc(1 + 1) / calc(2', '2 / calc(1 + 1']),
    ('color', ['rgb(1, 2, 3', 'rgb(1 2 3 / 50%', 'rgba(1, 2, 3, 0.5', 'hsl(120 50% 50%', 'rgb(calc(1 + 2), 2, 3', 'rgb(calc(1 + 2) 2 3', 'rgb(1, 2, calc(1 + 2', 'color-mix(in srgb, red, blue', 'light-dark(red, blue', 'rgb(1, 2', '#f00', 'rgb(1 2 3 /']),
    ('background-color', ['rgb(1, 2, 3', 'hsl(0 100% 50%']), ('background-image', ['url(x.png', 'url("x.png"', 'url("x.png', 'linear-gradient(red, blue', 'linear-gradient(to right, rgb(1, 2, 3', 'image-set("a.png" 1x', 'url(']),
    ('content', ['"abc', "'abc", 'attr(x', 'counter(c', '"a" attr(x', 'url(x.png']), ('transform', ['translate(10px, 20px', 'translateX(calc(1px + 2px', 'rotate(45deg', 'matrix(1, 0, 0, 1, 0, 0', 'scale(2', 'translate(10px', 'translateX(10px) rotate(5deg']),
    ('translate', ['calc(1px + 2px', 'calc(1px + 2px) calc(3px']), ('scale', ['calc(1 + 1']), ('grid-template-columns', ['repeat(2, 1fr', 'minmax(10px, 1fr', 'fit-content(10px', 'repeat(2, calc(1px + 2px', 'calc(10px + 5px']),
    ('transition-timing-function', ['cubic-bezier(0, 0, 1, 1', 'steps(2, start']), ('filter', ['blur(2px', 'drop-shadow(1px 1px red', 'blur(calc(1px + 1px']), ('clip-path', ['inset(1px', 'circle(5px', 'polygon(0 0, 10px 10px']),
    ('font-family', ['"Georgia', 'a, "b']), ('box-shadow', ['1px 1px rgb(1, 2, 3', 'calc(1px + 1px) 1px red', '1px calc(1px + 1px']), ('border', ['calc(1px + 2px) solid rgb(1, 2, 3', 'calc(1px + 2px']),
    ('font', ['calc(10px + 2px) serif', '12px/calc(10px + 2px', '12px "Georgia']), ('background', ['rgb(1, 2, 3', 'url(x.png) rgb(1, 2, 3']), ('animation-delay', ['calc(1s + 1s']), ('tab-size', ['calc(1 + 2', 'calc(1px + 2px']),
    ('line-height', ['calc(1 + 0.5', 'calc(2']), ('width', ['fit-content(10px', 'anchor-size(width', 'env(safe-area-inset-top', 'env(safe-area-inset-top, 4px', 'attr(x px', 'var(--u, calc(1px + 2px', 'calc(1px + env(safe-area-inset-top']),
    ('--x', ['(', '[', '{', '"', "'", 'url(', 'a(b[c{d', 'calc(1px) calc(2px', ' ', '/*', 'x /* y', '\\', 'a\\', '!important', 'a !important', ')', ']', '}', 'a;b', 'url(a b', 'bad-url( x y']),
]
for p, vals in OTHER:
    for v in vals:
        cases.append([p, v, ''])
out = Path('build/998-eof-probe')
out.mkdir(parents=True, exist_ok=True)
(out / 'eof.js').write_text(JS.replace('@@CASES@@', json.dumps(cases)))
(out / 'eof.html').write_text('<!doctype html><html><head><style>html,body{margin:0}</style></head><body><div id="host" style="width:400px;font-size:16px;--u:8px"></div></body></html>\n')
print('eof', len(cases), 'declarations in', out)