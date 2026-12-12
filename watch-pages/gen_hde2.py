#!/usr/bin/env python3
"""hde2.html and hde2.js (#1053 at 2b3ea3a, whose crossing asks whether a compound may be about the host at all): six :host forms,
each alone and inside :is(), :where(), :not(), in a list with another branch, nested twice, and as the head of a complex selector
inside :is(); each with nothing, a class the host has, one it has not, an attribute, a :not(), a list, a type and * beside it;
each followed by five tails (` .inner`, ` > .inner`, ` b`, ` > .inner > b`, ` *`). As a rule of the tree's sheet (does its
margin-left, which is not inherited, reach the host, the tree's child, the grandchild, the slotted node, the slot), and through
matches(), querySelectorAll() from the tree's root and closest(). python3 gen_hde2.py; tools/watch/try.sh /path/hde2"""
import json
H = [':host', ':host(.c)', ':host(.x)', ':host(x-a)', ':host-context(.outer)', ':host-context(.x)']
W = ['@', ':is(@)', ':where(@)', ':not(@)', ':is(@, .x)', ':is(.x, @)', ':where(.inner, @)', ':not(.x, @)', ':is(:is(@))', ':not(:not(@))', ':is(:not(@))', ':is(@ .inner)', ':is(@ > .inner, @)']
B = [('', ''), ('', '.c'), ('', '.x'), ('', '[data-a]'), ('', ':not(.x)'), ('', ':is(.c, .x)'), ('x-a', ''), ('*', '')]
T = [' .inner', ' > .inner', ' b', ' > .inner > b', ' *']
sels = []
for h in H:
    for w in W:
        for p, s in B:
            for t in T:
                x = p + w.replace('@', h) + s + t
                assert ' => ' not in x and ' | ' not in x
                if x not in sels: sels.append(x)
open('hde2.html', 'w').write('<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0} #out{width:400px;color:rgb(50, 60, 70)}</style></head><body class="outer"><div id="out"></div></body></html>\n')
open('hde2.js', 'w').write('function OUT(s) { console.log(s); }\nvar SELS = ' + json.dumps(sels) + r''';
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
  for (var j = 0; j < a.length; j++) OUT("hde2 " + s + " | " + a[j][0] + " => " + a[j][1]);
}
OUT("hde2 the end => reached");
''')
print(len(H), 'host forms,', len(W), 'wrappers,', len(sels), 'selectors')
