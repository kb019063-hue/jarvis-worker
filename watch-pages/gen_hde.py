#!/usr/bin/env python3
"""hde.html and hde.js (#1053): a compound that names the host, and then a descendant. The 150 compounds of the page `host`
(7603484260: what stands with :host in a compound, in a functional argument, after a combinator), each followed by ` .inner`,
` > .inner`, ` b`, ` > .inner > b`, ` *`, as a rule of the tree's sheet (does its margin-left reach the tree's child, the grandchild, the
slotted node, the host: a property that is not inherited, so a node no rule reaches says 0px on main too) and through matches() and querySelectorAll() from the tree's root. On main no such rule reaches the tree,
which is right wherever the browser refuses the compound for the host. python3 gen_hde.py; tools/watch/try.sh /path/hde"""
import json, re
src = open('../host/gen_block0.py').read()
def lst(name):
    m = re.search(r'^%s = \[\n(.*?)^\]' % name, src, re.S | re.M)
    return eval('[' + m.group(1) + ']')
inner, inner2 = lst('inner'), lst('inner2')
comp = []
for s in inner + inner2:
    if ',' in s and not re.search(r'\([^)]*,[^)]*\)', s): continue          # a list at the top: its branches are asked apart
    if '::' in s: continue                                                    # a pseudo-element takes no descendant
    if s not in comp: comp.append(s)
TAILS = [' .inner', ' > .inner', ' b', ' > .inner > b', ' *', ' > *', ' .inner b', ' slot', ' + .inner', ' ~ b']
sels = [c + t for c in comp for t in TAILS]
open('hde.html', 'w').write('<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0} #out{width:400px;color:rgb(50, 60, 70)}</style></head><body class="outer"><div id="out"></div></body></html>\n')
open('hde.js', 'w').write('function OUT(s) { console.log(s); }\nvar SELS = ' + json.dumps(sels) + r''';
var out = document.getElementById("out");
window.MAKE = function (rule) {
  var h = document.createElement("x-a"); h.id = "h"; h.className = "c d"; h.setAttribute("data-a", "1"); h.innerHTML = "<i>s</i>";
  var r = h.attachShadow({mode: "open"});
  r.innerHTML = "<style>" + rule + '</style><div class="inner" id="in"><b id="gb">g</b></div><slot id="sl"></slot>';
  out.appendChild(h); return {h: h, r: r};
};
window.COL = function (e) { var v = getComputedStyle(e).marginLeft; return v === "7px" ? "styled" : v === "0px" ? "not" : v; };
function ids(list) { var o = []; for (var n = 0; n < list.length; n++) o.push(list[n].id || list[n].tagName.toLowerCase()); return o.length + ": " + o.join(","); }
for (var i = 0; i < SELS.length; i++) {
  var s = SELS[i], a = [];
  try {
    var t = MAKE(s + " { margin-left: 7px }");
    a.push(["the rule: the host", COL(t.h)], ["the rule: the tree's child", COL(t.r.getElementById("in"))], ["the rule: the grandchild", COL(t.r.getElementById("gb"))], ["the rule: the slotted node", COL(t.h.firstChild)], ["the rule: the slot", COL(t.r.getElementById("sl"))]);
    var sheet = t.r.querySelector("style").sheet; a.push(["the rule is kept", sheet ? String(sheet.cssRules.length) : "no sheet"]);
    var q; try { q = String(t.r.getElementById("in").matches(s)); } catch (e) { q = "threw " + e.name; } a.push(["matches, the tree's child", q]);
    try { q = String(t.r.getElementById("gb").matches(s)); } catch (e) { q = "threw " + e.name; } a.push(["matches, the grandchild", q]);
    try { q = ids(t.r.querySelectorAll(s)); } catch (e) { q = "threw " + e.name; } a.push(["querySelectorAll from the tree's root", q]);
    try { var cl = t.r.getElementById("gb").closest(s); q = cl ? (cl.id || cl.tagName.toLowerCase()) : "null"; } catch (e) { q = "threw " + e.name; } a.push(["closest from the grandchild", q]);
  } catch (e) { a.push(["threw", e.name]); }
  out.textContent = "";
  for (var j = 0; j < a.length; j++) OUT("hde " + s + " | " + a[j][0] + " => " + a[j][1]);
}
OUT("hde the end => reached");
''')
print(len(comp), 'compounds,', len(sels), 'selectors')
