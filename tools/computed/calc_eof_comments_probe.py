#!/usr/bin/env python3
"""eofc.html and eofc.js (#998): (1) a sheet whose last rule is not closed, with a comment between two tokens of a
declaration: what rules there are, their text, what two boxes compute; (2) `!important` after an escaped parenthesis,
through every door a declaration comes in by. python3 gen_eofc.py; tools/watch/try.sh /path/eofc"""
import json
import sys
# (property, token, token, what the browser does): 'two' = two tokens, a value; 'not' = not a value (joined, it would be one)
PAIRS = [('margin', '1px', '2px', 'two'), ('padding', '1px', '2px', 'two'), ('margin', '3px', '4px 5px', 'two'), ('font', '12px', 'serif', 'two'), ('border', '1px', 'solid', 'two'),
         ('outline', '2px', 'solid', 'two'), ('font-family', 'a', 'b', 'two'), ('flex', '1', '2', 'two'), ('columns', '2', '100px', 'two'), ('border-radius', '1px', '2px', 'two'),
         ('background-position', '1px', '2px', 'two'), ('transition', 'width', '1s', 'two'), ('text-decoration', 'underline', 'red', 'two'), ('border-left', 'solid', '3px', 'two'),
         ('margin', '0', '5px', 'two'), ('inset', '1px', '2px', 'two'), ('gap', '1px', '2px', 'two'), ('border-width', '1px', '2px', 'two'), ('width', 'calc(1px + 2px)', '', 'two'),
         ('transform', 'translate(1px)', 'rotate(10deg)', 'two'), ('content', '"a"', '"b"', 'two'), ('width', '5px', '', 'two'), ('color', 'rgb(1, 2, 3)', '', 'two'),
         ('width', '1', 'px', 'not'), ('width', '10', '0px', 'not'), ('margin-left', '-', '1px', 'not'), ('color', 'r', 'ed', 'not'), ('color', '#f', '00', 'not'), ('z-index', '1', '2', 'not'),
         ('display', 'bl', 'ock', 'not'), ('opacity', '0.', '5', 'not'), ('top', '7', 'px', 'not'), ('height', '+', '5px', 'not'), ('line-height', '1', '0px', 'not')]
NAMES = [('wid/**/th', '5px'), ('margin-/**/left', '5px'), ('-/**/-x', '5px'), ('width/**/', '5px'), ('/**/width', '5px')]
FORMS = [('the last rule', '#t { @D@'), ('closed', '#t { @D@ }'), ('a rule before it', '#u { color: rgb(9, 9, 9) } #t { @D@'), ('in @media', '@media all { #t { @D@'),
         ('a declaration after it', '#t { @D@; min-height: 7px'), ('a declaration before it', '#t { min-height: 7px; @D@'), ('important', '#t { @D@ !important'), ('a semicolon', '#t { @D@;'),
         ('a newline', '#t { @D@\n'), ('a comment left open', '#t { @D@ /* open'), ('in @layer', '@layer a { #t { @D@'), ('in @supports', '@supports (display: block) { #t { @D@'),
         ('in @media, closed', '@media all { #t { @D@ } }')]
if '--wide' in sys.argv:
    PAIRS += [('margin', '1px', '-2px', 'two'), ('content', '"a/**/b"', '"c"', 'two'),
              ('background-image', 'url(a/**/b)', '', 'two'), ('font-family', 'a', '"b"', 'two'),
              ('width', 'calc(1px +', '2px)', 'two'), ('width', 'calc(1px+', '2px)', 'not')]
    NAMES += [('wid/*:*/th', '5px'), ('/*:*/width', '5px')]
sheets = []
for p, a, b, kind in PAIRS:
    for c in ('/**/', '/* ; */', '/* } */', ' /**/ '):
        if c != '/**/' and (p, a) not in (('margin', '1px'), ('font', '12px'), ('width', '1'), ('color', 'r')): continue
        for name, form in FORMS:
            sheets.append(['%s, %s | %s' % (kind, 'spaces round the comment' if c == ' /**/ ' else 'comment ' + c, name), form.replace('@D@', '%s: %s%s%s' % (p, a, c, b))])
for n, v in NAMES:
    for name, form in FORMS:
        sheets.append(['name | ' + name, form.replace('@D@', '%s: %s' % (n, v))])
# (2) the priority after an escaped parenthesis
BANG = [('font-family', 'a\\(b'), ('--x', 'a\\(b'), ('--x', '\\('), ('background-image', 'url(a\\(b)'), ('content', 'counter(a\\()'), ('animation-name', 'a\\('), ('grid-area', 'a\\('),
        ('counter-reset', 'a\\( 2'), ('will-change', 'a\\('), ('transition-property', 'a\\('), ('font-family', 'a\\(b\\)'), ('font-family', 'a\\)b'), ('--x', '(a)'), ('--x', 'a\\28 b'),
        ('font-family', 'a\\28 b'), ('width', '5px'), ('content', '"("'), ('content', '"\\\\("'), ('--x', '"a" \\('), ('font-family', '\\(')]
if '--wide' in sys.argv:
    BANG += [('--x', v) for v in (r'a\(b\)', r'a\\(b)', r'a\29 b',
             '"unclosed (', '"closed ("', 'var(--x, (a))', 'var(--x, (a)',
             'calc(1px + 2px)', 'calc(1px + 2px', r'url(a\(b)',
             'url("(")', '/* ( */ a', 'a /* ( */', '"!important"')]
    BANG += [('width', v) for v in ('calc(1px + 2px)', 'calc(1px + 2px',
             r'c\61 lc(1px + \2b 2px', r'c\61 lc(1px + \2b 2px)')]
open('eofc.html', 'w').write('<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0}</style></head><body><div id="host" style="width:400px;font-size:16px;--u:8px"></div></body></html>\n')
open('eofc.js', 'w').write('function OUT(s) { console.log(s); }\nvar SHEETS = ' + json.dumps(sheets) + ';\nvar BANG = ' + json.dumps(BANG) + r''';
var READ = ["width", "height", "min-height", "margin-top", "margin-right", "margin-left", "padding-top", "padding-left", "top", "left", "color", "content", "transform", "font-size", "font-family", "line-height", "opacity", "z-index", "display",
  "border-top-width", "border-left-width", "border-top-style", "border-left-style", "outline-width", "outline-style", "flex-grow", "flex-shrink", "column-count", "column-width", "column-gap", "row-gap", "border-top-left-radius",
  "background-position", "transition-property", "transition-duration", "text-decoration-line", "text-decoration-color"];
function q(s) { return s.split(" => ").join(" =) ").split("\n").join("\\n"); }
function show(v) { return v === undefined ? "undefined" : v === null ? "null" : JSON.stringify(String(v)); }
function rules(list) { var out = []; for (var i = 0; i < list.length; i++) out.push(list[i].cssText.split("\n").join(" ")); return out.length + " rule(s): " + out.join(" || "); }
var host = document.getElementById("host");
var BASE = {}; (function () { var t = document.createElement("div"); t.setAttribute("style", "position: relative"); host.appendChild(t); var a = getComputedStyle(t); for (var i = 0; i < READ.length; i++) BASE[READ[i]] = a.getPropertyValue(READ[i]); host.removeChild(t); })();
function ask(label, sheetOf) {
  var t = document.createElement("div"); t.id = "t"; t.setAttribute("style", "position: relative"); var u = document.createElement("div"); u.id = "u"; host.appendChild(t); host.appendChild(u);
  var st = document.createElement("style"); document.head.appendChild(st);
  var sheet, err = null; try { sheet = sheetOf(st); } catch (e) { err = e.name; }
  if (err) OUT(label + " | rules => threw " + err); else { try { OUT(label + " | rules => " + rules(sheet.cssRules)); } catch (e) { OUT(label + " | rules => threw " + e.name); } }
  try {
    var a = getComputedStyle(t), parts = [];
    for (var i = 0; i < READ.length; i++) { var v = a.getPropertyValue(READ[i]); if (v !== BASE[READ[i]]) parts.push(READ[i] + ": " + v); }
    OUT(label + " | #t computed, where it is not the plain box's => " + (parts.join("; ") || "nothing") + " | --x " + JSON.stringify(a.getPropertyValue("--x")));
    OUT(label + " | #u color => " + getComputedStyle(u).color);
  } catch (e) { OUT(label + " | computed => threw " + e.name); }
  document.adoptedStyleSheets = []; document.head.removeChild(st); host.removeChild(t); host.removeChild(u);
}
for (var s = 0; s < SHEETS.length; s++) {
  (function (kind, text) {
    var label = "eofc " + q(text) + " | " + kind;
    ask(label + " | a style element's text", function (st) { st.textContent = text; return st.sheet; });
    ask(label + " | insertRule", function (st) { st.sheet.insertRule(text, 0); return st.sheet; });
    if (s % 3 === 0) ask(label + " | replaceSync", function (st) { var c = new CSSStyleSheet(); c.replaceSync(text); document.adoptedStyleSheets = [c]; return c; });
  })(SHEETS[s][0], SHEETS[s][1]);
}
function decl(label, p, style, el) {
  try {
    OUT(label + " | value => " + show(style.getPropertyValue(p)));
    OUT(label + " | priority => " + show(style.getPropertyPriority(p)));
    OUT(label + " | declarations => " + style.length);
    if (el) OUT(label + " | computed => " + show(getComputedStyle(el).getPropertyValue(p)));
  } catch (e) { OUT(label + " | value => threw " + e.name); }
}
for (var b = 0; b < BANG.length; b++) {
  (function (p, v) {
    var tails = [" !important", "!important", " ! important", " !IMPORTANT ", " !important;", " !important; min-height: 7px", ""];
    for (var k = 0; k < tails.length; k++) {
      var d = p + ": " + v + tails[k], label = "bang " + q(d);
      var e1 = document.createElement("div"); e1.setAttribute("style", d); host.appendChild(e1); decl(label + " | a style attribute", p, e1.style, e1); host.removeChild(e1);
      var e2 = document.createElement("div"); e2.style.cssText = d; decl(label + " | cssText =", p, e2.style, null);
      var forms = [["a rule", "#t { " + d + " }"], ["the last rule", "#t { " + d], ["a rule, and one after it", "#t { " + d + " } #u { color: rgb(9, 9, 9) }"]];
      for (var f = 0; f < forms.length; f++) {
        var st = document.createElement("style"); st.textContent = forms[f][1]; document.head.appendChild(st);
        var t = document.createElement("div"); t.id = "t"; var u = document.createElement("div"); u.id = "u"; host.appendChild(t); host.appendChild(u);
        try {
          var r = st.sheet.cssRules;
          OUT(label + " | " + forms[f][0] + " | rules => " + r.length);
          if (r.length) decl(label + " | " + forms[f][0], p, r[0].style, t); else OUT(label + " | " + forms[f][0] + " | value => no rule");
          OUT(label + " | " + forms[f][0] + " | #u color => " + getComputedStyle(u).color);
        } catch (e) { OUT(label + " | " + forms[f][0] + " | rules => threw " + e.name); }
        host.removeChild(t); host.removeChild(u); document.head.removeChild(st);
      }
    }
  })(BANG[b][0], BANG[b][1]);
}
OUT("eofc the end => reached");
''')
print('eofc', len(sheets), 'sheets;', len(BANG), 'declarations with a priority')
