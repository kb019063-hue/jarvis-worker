#!/usr/bin/env python3
"""asel.html and asel.js (#1047): an attribute selector as it is written, read back from a rule of a sheet, from the selectorText setter, and what it matches (querySelectorAll, the cascade). python3 gen_asel.py; tools/watch/try.sh /path/asel"""
import json, itertools
NAMES = ['a', 'data-x', 'A', 'Data-X', 'title', '*|a', '|a', '\\61 ', 'xml\\:lang', 'ns|a']
MATCH = ['=', '~=', '|=', '^=', '$=', '*=']
VALUES = ['b', '"b"', "'b'", '"B"', '""', "''", '"x y"', "'it\\'s'", '"q\\"q"', '\\62 ', 'b\\ c', '"1"', '1', '-b', '--b', '"en-US"', 'en', '"\\\\"', '"a\\a b"', 'é', '"]"', "'\"'", '"\'"']
FLAGS = ['', ' i', ' I', ' s', ' S', 'i', ' x', ' i s']
def spaced(name, m, v, f, how):
    if how == 0: return '[%s%s%s%s]' % (name, m, v, f)
    if how == 1: return '[ %s %s %s%s ]' % (name, m, v, f)
    if how == 2: return '[\t%s%s\n%s%s\t]' % (name, m, v, f)
    if how == 3: return '[%s/**/%s/**/%s%s]' % (name, m, v, f)
    return '[   %s%s   %s  %s   ]' % (name, m, v, f.strip() and ' ' + f.strip())
S = []
def add(s):
    if s not in S: S.append(s)
for name in NAMES:
    for how in range(5): add(['[%s]', '[ %s ]', '[\t%s\n]', '[%s/**/]', '[   %s   ]'][how] % name)
i = 0
for name, m, v, f in itertools.product(NAMES, MATCH, VALUES, FLAGS):
    i += 1
    # every pair of (matcher, value), (value, flag), (name, flag) is met; the whole product would be 11,040
    if not (name in ('a', 'data-x') and f in ('', ' i') or m == '=' and f in ('', ' s', 'i') and name in ('A', 'title', '*|a') or v in ('b', '"b"') or i % 23 == 0): continue
    add(spaced(name, m, v, f, i % 5))
    if i % 7 == 0: add(spaced(name, m, v, f, (i + 2) % 5))
for s in ['[a=]', '[=b]', '[a b]', '[a="b"', '[a="b', '[a', '[', '[]', '[a==b]', '[a=b=c]', '[a="b""c"]', '[a="b" "c"]', '[a~="b c"]', '[a=b c]', '[a|b]', '[a|="b"]', '[a |= "b"]', '[a| ="b"]', '[a ="b"]', '[a= "b"]',
          '[a="b"]/**/', '[a="b" i]/* c */', '[a="b"/**/i]', '[a="b"i]', '[a=b/**/ i]', '[a="\\0"]', '[a="\\110000"]', '[a="\\d800"]', '[a="b\\\nc"]', '[a="b\nc"]', '[-a=b]', '[--a=b]', '[1a=b]', '[a\\=b]', '[a="b"][a="b"]',
          '[a="b"],[ A = b ]', '[A="B" i][title~=World]', '[a = b]:hover', '[a = "b"]::before', '[lang|=en]', '[LANG|="EN" i]', '[class~=k]', '[id=e1]', '[ID="E1" i]', '[type="TEXT"]', '[type=text s]', '[TYPE=TEXT]', '[dir="LTR"]']:
    add(s)
CTX = ['%s', 'div%s', 'p %s', '%s > span', ':is(%s, p)', ':not(%s)', '%s%s', 'div /* x */ %s', ':where( %s )', '*%s::after', ':has(%s)', 'svg|rect%s']
Q = []
for n, s in enumerate(S):
    for cx in ([CTX[0]] + [CTX[1 + (n + k) % (len(CTX) - 1)] for k in range(2)]):
        sel = cx.replace('%s', s)
        Q.append(sel)
open('asel.html', 'w').write('''<!DOCTYPE html><html><head><meta charset="utf-8"><title>asel</title><style id="st"></style><style id="st2">@namespace svg url(http://www.w3.org/2000/svg); @namespace ns url(http://example.org/ns); q { color: red }</style></head><body>
<div id="e1" a="b" data-x="1" title="Hello World" lang="en-US" class="k"><span id="e2" a="B" Data-X="b"></span><p id="e3" a="b c" title="it's"><span id="e4" a="" data-x="b"></span></p></div>
<p id="e5" a="-b" data-x="q&quot;q" lang="en"><input id="e6" type="TEXT" a="1" dir="LTR"><span id="e7" a="x y" title="b"></span></p>
<svg id="e8" a="b"><rect id="e9" a="b" data-x="b"></rect></svg><div id="e10" a="é" title="]" data-x="--b"></div>
</body></html>
''')
open('asel.js', 'w').write('function OUT(s) { console.log(s); }\nvar Q = ' + json.dumps(Q) + ''';
window.SHOW = function (s) { return JSON.stringify(String(s)); };
var st = document.getElementById("st"), st2 = document.getElementById("st2");
document.getElementById("e9").setAttributeNS("http://example.org/ns", "ns:a", "b");
document.getElementById("e2").setAttributeNS("http://www.w3.org/XML/1998/namespace", "xml:lang", "b");
var all = document.querySelectorAll("[id]");
for (var i = 0; i < Q.length; i++) {
  var s = Q[i], q = "asel " + SHOW(s), a;
  try { st.textContent = s + " { color: rgb(1, 2, 3) }"; var rs = st.sheet.cssRules; a = rs.length + (rs.length ? " " + SHOW(rs[0].selectorText) + " " + SHOW(rs[0].cssText) : ""); } catch (e) { a = "threw " + e.name; }
  OUT(q + " | in a sheet => " + a);
  try { var got = []; for (var j = 0; j < all.length; j++) if (getComputedStyle(all[j]).color === "rgb(1, 2, 3)") got.push(all[j].id); a = got.join(","); } catch (e) { a = "threw " + e.name; }
  OUT(q + " | the cascade matches => " + a);
  try { st.textContent = ""; var r = st2.sheet.cssRules[st2.sheet.cssRules.length - 1]; r.selectorText = "q"; r.selectorText = s; a = SHOW(r.selectorText); } catch (e) { a = "threw " + e.name; }
  // back to a selector that matches nothing: this rule comes after the first sheet, and left as it was set it would
  // override the next selector's colour wherever both match (it did, in the first run of this page: see the note)
  try { st2.sheet.cssRules[st2.sheet.cssRules.length - 1].selectorText = "q"; } catch (e) {}
  OUT(q + " | selectorText set => " + a);
  try { var m = document.querySelectorAll(s), ids = []; for (var k = 0; k < m.length; k++) ids.push(m[k].id || m[k].tagName); a = ids.join(","); } catch (e) { a = "threw " + e.name; }
  OUT(q + " | querySelectorAll => " + a);
}
OUT("asel the end => reached");
''')
import sys; sys.stderr.write('%d selectors, %d questions\n' % (len(Q), 4 * len(Q) + 1))
