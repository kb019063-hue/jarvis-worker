#!/usr/bin/env python3
"""Lander's #998 whole-sheet page, and a broader delimiter page.

Run in an output directory: python3 /path/to/calc_eof_sheet_probe.py
Add --delimiters for the delimiter page, --vars for deferred-variable
sheet cases, or --tokens for comments and escaped delimiters in nested values.
Then use tools/watch/try.sh on that directory's eof2 or delimiters prefix.
"""
import json
import sys
OPEN = ['calc(1px + 2px', 'calc(1px', 'min(1px, 2px', 'calc((1px + 2px)', 'calc(1px + (2px', 'rgb(1, 2, 3', 'var(--u', 'var(--u, 3px', 'url(x', 'url("x"', '"abc', "'abc", '[a', '{a', '(1px', 'calc(1px + 2px)', '3px', 'translate(1px', 'attr(x', 'calc(1px +', 'calc(', 'calc(1px + 2px /* c', 'calc(1px + 2px /* c */', 'calc(1px + 2px\\', 'calc(1px + 2px ]', 'calc(1px + 2px }', 'calc(1px + [2px)', 'calc(1px + {2px)']
PROPS = ['width', 'margin-left', 'height', 'padding-left', 'color', 'background-image', 'content', '--x', 'transform']
if '--vars' in sys.argv:
    # Deferred var() beside the newly recovered function and rule boundary.
    OPEN = ['calc(var(--u)', 'calc(1px + var(--u, 2px)',
            r'c\61 lc(1px + var(--u, \32 px)', 'calc(1px + var(--u, [a])',
            'calc(1px + var(--u, {a})', 'calc(1px + var(--u, "a")',
            'calc(1px + var(--u, /*comment*/ 2px)',
            'calc(var(--u, 2px) !important', 'calc(1px + var(--u',
            r'calc(1px + \2b 2px + var(--u)',
            'calc(1px + var(--u) + 2px', 'calc(var(--u) + 1px)',
            'calc(var(--u, (1px))', 'calc(var(--u, 1px) }',
            'calc(var(--u, 1px) ]', 'calc(var(--u, 1px) ;']
def fits(p, v):
    if v.startswith(('rgb',)): return p in ('color', '--x')
    if v.startswith(('url',)): return p in ('background-image', 'content', '--x')
    if v[0] in '"\'': return p in ('content', '--x')
    if v.startswith('translate'): return p in ('transform', '--x')
    if v.startswith('attr'): return p in ('content', '--x')
    if v[0] in '[{': return p == '--x'
    return p in ('width', 'margin-left', 'height', 'padding-left', '--x')
sheets = []
for v in OPEN:
    for p in PROPS:
        if not fits(p, v): continue
        d = '%s: %s' % (p, v)
        sheets += ['#t { %s' % d, '#t { %s }' % d, '#t { %s } #u { color: rgb(9, 9, 9) }' % d, '#t { %s; top: 7px } #u { color: rgb(9, 9, 9) }' % d, '#t { top: 7px; %s } #u { color: rgb(9, 9, 9) }' % d,
                   '#t { %s }\n#u { color: rgb(9, 9, 9) }\n#t { top: 8px }' % d, '@media all { #t { %s } } #u { color: rgb(9, 9, 9) }' % d, '@media all { #t { %s' % d, '@media all { #t { %s } #u { color: rgb(9, 9, 9) }' % d,
                   '#u { color: rgb(9, 9, 9) } #t { %s' % d, '#u { color: rgb(9, 9, 9) } #t { %s }' % d, '#t { %s !important' % d, '#t { %s !important }' % d, '#t { %s;' % d, '#t { %s; }' % d, '#t { %s\n' % d, '#t { %s ' % d,
                   '#t { %s ) } #u { color: rgb(9, 9, 9) }' % d, '#t { %s } ) #u { color: rgb(9, 9, 9) } #t { top: 8px }' % d, '#t { & { %s } } #u { color: rgb(9, 9, 9) }' % d, '#t { & { %s' % d,
                   '@supports (display: block) { #t { %s } } #u { color: rgb(9, 9, 9) }' % d, '@layer a { #t { %s' % d, '#t { top: 7px; %s' % d, '#t { %s; top: 7px' % d]
for s in ['#t { width: 5px', '#t { width: 5px;', '#t {', '#t', '#t { width', '#t { width:', '#t { width: ', '@media all {', '@media all', '@media (min-width: 1px', '@media (min-width: 1px { #t { width: 5px } }', '@media (min-width: calc(1px + 2px { #t { width: 5px } }',
          '#t:is(#t { width: 5px }', '#t:is(#t { width: 5px } #u { color: rgb(9, 9, 9) }', '#t:not(.x { width: 5px', '#t[id { width: 5px }', '#t[id="t" { width: 5px }', '#t[id="t { width: 5px }', '#t { width: 5px } #u[id { color: rgb(9, 9, 9) }',
          '@import url(x', '@import "x', '@font-face { font-family: "x', '@keyframes k { from { width: calc(1px + 2px', '@keyframes k { from { width: calc(1px + 2px } to { width: 5px } } #u { color: rgb(9, 9, 9) }', '@namespace url(x',
          '#t { width: 5px } /* open', '#t { width: 5px } /* open #u { color: rgb(9, 9, 9) }', '#t { /* open width: 5px }', '#t { width: 5px /* open } #u { color: rgb(9, 9, 9) }', '#t { width: 5px } <!-- #u { color: rgb(9, 9, 9) }',
          '#t { width: calc(1px + 2px); height: calc(3px + 4px } #u { color: rgb(9, 9, 9) }', '#t { width: calc(1px + 2px; height: calc(3px + 4px) } #u { color: rgb(9, 9, 9) }', '#t { width: calc(1px + 2px; height: 9px; } #u { color: rgb(9, 9, 9) }',
          '#t { width: calc(1px + 2px } #u { color: rgb(9, 9, 9) } ) #t { top: 8px }', '#t { margin: calc(1px + 2px } #u { color: rgb(9, 9, 9) }', '#t { margin: 1px calc(1px + 2px', '#t { margin: 1px calc(1px + 2px }', '#t { max-height: calc(1px + 2px }',
          '#t { inset: calc(1px + 2px', '#t { top: calc(1px + 2px', '#t { top: calc(1px + 2px }', '#t { top: calc(1px + 2px } #u { color: rgb(9, 9, 9) }', '#t { font-size: calc(10px + 2px', '#t { font-size: calc(10px + 2px }', '#t { font-size: calc(10px + 2px } #u { color: rgb(9, 9, 9) }',
          '#t { line-height: calc(10px + 2px }', '#t { gap: calc(1px + 2px }', '#t { border-left-width: calc(1px + 2px }', '#t { min-width: calc(1px + 2px }', '#t { max-width: calc(1px + 2px } #u { color: rgb(9, 9, 9) }', '#t { opacity: calc(0.2 + 0.3 }', '#t { z-index: calc(1 + 2 }']:
    sheets.append(s)
# A separate, broader page stresses mismatched delimiters, recovery at EOF,
# intact nested blocks, and deferred var() substitution around the new path.
if '--delimiters' in sys.argv:
    sheets = []
    parts = ["}", "]", ";", "!", "{", "[", "(", "{}", "[]", "()",
             "{2px}", "[2px]", "(2px)", "/* } */", "\\}", '"}"']
    ends = [")", "] )", "} )", "))", "", ") !important"]
    for prop in ('width', 'height', 'margin-left', 'padding-left', '--x'):
        for part in parts:
            for end in ends:
                value = 'calc(1px + 2px ' + part + ' ' + end
                sheets.append('#t { color: red; %s: %s; top: 7px } #u { color: rgb(9, 9, 9) }' % (prop, value))
        for value in ('var(--u, calc(1px } ))', 'calc(var(--u, 1px } ) + 2px)',
                      'calc(1px + 2px } )', 'calc(1px + (2px } ))',
                      'calc(1px + [2px } ])', 'calc(1px + {2px } )',
                      r'c\61 lc(1px + 2px } )', r'CALC(1px + 2px } )',
                      'min(1px, calc(2px } ))', 'calc(1px + {2px } ] )',
                      'var(--u, "calc(1px } )")', 'calc(1px + 2px /* } */ )'):
            sheets.append('#t { %s: %s } #u { color: rgb(9, 9, 9) }' % (prop, value))
if '--tokens' in sys.argv:
    # Comments and escaped delimiters in and around nested functions, also
    # next to ordinary declarations and custom properties.
    decls = [
        ('margin', '1px calc(1px +/**/2px'), ('margin', '1px calc(1px/**/ + 2px'),
        ('margin', '1px calc(1px + 2px/*x*/'), ('padding', '1px calc(1px +/**/2px'),
        ('width', 'calc(1px +/**/2px'), ('width', 'calc(1px /*x*/ + 2px'),
        ('width', 'calc(1px + 2px/*x*/'), ('color', 'rgb(1/**/2 3)'),
        ('background-image', r'url(a\/**/b)'), ('background-image', 'url(a/**/b)'),
        ('content', '"a/**/b" "c"'), ('font-family', r'a\(b !important'),
        ('--x', r'a\(b !important'), ('--x', 'calc(1px +/**/2px'),
        ('--x', 'var(--u, calc(1px +/**/2px)'), ('--x', '"/*x*/" !important'),
        ('width', 'calc(var(--u, 1px) !important'),
        ('margin-left', 'calc(1px + var(--u, 2px)')]
    forms = ['#t { @D@', '#t { @D@ }', '#t { @D@; top: 7px',
             '#t { color: red; @D@', '#t { @D@ !important',
             '#t { @D@ } #u { color: rgb(9, 9, 9) }',
             '@media all { #t { @D@', '#t { @D@;']
    sheets = [form.replace('@D@', p + ': ' + v) for p, v in decls for form in forms]
seen = set(); sheets = [s for s in sheets if not (s in seen or seen.add(s))]
open(('delimiters' if '--delimiters' in sys.argv else 'eof2') + '.html', 'w').write('<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0}</style></head><body><div id="host" style="width:400px;font-size:16px;--u:8px"></div></body></html>\n')
open(('delimiters' if '--delimiters' in sys.argv else 'eof2') + '.js', 'w').write('function OUT(s) { console.log(s); }\nvar SHEETS = ' + json.dumps(sheets) + ''';
var READ = ["width", "height", "margin-left", "margin-top", "padding-left", "top", "color", "background-image", "content", "transform", "font-size", "line-height", "max-height", "min-width", "max-width", "opacity", "z-index", "border-left-width", "column-gap"];
function q(s) { return s.split(" => ").join(" =) ").split("\\n").join("\\\\n"); }
function rules(list, depth) { var out = []; for (var i = 0; i < list.length; i++) { var r = list[i]; out.push(r.cssText.split("\\n").join(" ")); } return out.length + " rule(s): " + out.join(" || "); }
var host = document.getElementById("host");
function ask(label, sheetOf) {
  var t = document.createElement("div"); t.id = "t"; t.setAttribute("style", "position: relative; border-left-style: solid"); var u = document.createElement("div"); u.id = "u"; host.appendChild(t); host.appendChild(u);
  var st = document.createElement("style"); document.head.appendChild(st);
  var sheet, err = null; try { sheet = sheetOf(st); } catch (e) { err = e.name; }
  if (err) OUT(label + " | rules => threw " + err); else { try { OUT(label + " | rules => " + rules(sheet.cssRules, 0)); } catch (e) { OUT(label + " | rules => threw " + e.name); } }
  var a = getComputedStyle(t), b = getComputedStyle(u), parts = [];
  for (var i = 0; i < READ.length; i++) { var v = a.getPropertyValue(READ[i]); if (v !== BASE[READ[i]]) parts.push(READ[i] + ": " + v); }
  OUT(label + " | #t computed, where it is not the plain box's => " + (parts.join("; ") || "nothing") + " | --x " + JSON.stringify(a.getPropertyValue("--x")));
  OUT(label + " | #u color => " + b.color);
  document.head.removeChild(st); host.removeChild(t); host.removeChild(u);
}
var BASE = {}; (function () { var t = document.createElement("div"); t.setAttribute("style", "position: relative; border-left-style: solid"); host.appendChild(t); var a = getComputedStyle(t); for (var i = 0; i < READ.length; i++) BASE[READ[i]] = a.getPropertyValue(READ[i]); host.removeChild(t); })();
for (var s = 0; s < SHEETS.length; s++) {
  (function (text) {
    ask("eof2 " + q(text) + " | a style element's text", function (st) { st.textContent = text; return st.sheet; });
    ask("eof2 " + q(text) + " | insertRule", function (st) { st.sheet.insertRule(text, 0); return st.sheet; });
    if (s % 3 === 0) ask("eof2 " + q(text) + " | replaceSync", function (st) { var c = new CSSStyleSheet(); c.replaceSync(text); document.adoptedStyleSheets = [c]; return c; });
    document.adoptedStyleSheets = [];
  })(SHEETS[s]);
}
OUT("eof2 the end => reached");
''')
import sys; sys.stderr.write('%d sheets\n' % len(sheets))