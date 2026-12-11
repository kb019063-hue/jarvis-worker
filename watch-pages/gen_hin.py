#!/usr/bin/env python3
"""hin.html and hin.js (#1053): what a node in a shadow tree, and a slotted node, inherit, and what the script's matchers answer there.
(1) A host with something said of it in the document (a rule, a style attribute, its parent's value, nothing), a tree with a child,
a grandchild, a slot and a nested host with its own tree; for 22 properties (inherited ones, ones that are not, custom properties
registered or not, em and percent and `bolder` and `currentcolor` and `inherit` that want the parent's value), the computed value of
the tree's child, the grandchild, the slotted node, the slot's fallback, and the child of the nested host's tree.
(2) Rules in the tree's sheet that name the host with a descendant, after the host's class, id and attribute are changed by script.
(3) matches, closest, querySelector(All) with :host, :scope, :root, a type, from an element of the tree, its root, a slotted node,
the document. python3 gen_hin.py; tools/watch/try.sh /path/hin"""
import json, itertools
PROPS = [('color', 'rgb(1, 2, 3)', 'rgb(9, 8, 7)'), ('font-size', '20px', '30px'), ('font-size', '2em', '150%'), ('font-weight', 'bolder', '900'), ('font-weight', '300', 'lighter'), ('line-height', '1.5', '30px'), ('line-height', '150%', '2em'),
         ('--v', 'in', 'out'), ('--len', '2em', '10px'), ('letter-spacing', '0.5em', '3px'), ('text-indent', '10%', '1em'), ('visibility', 'hidden', 'collapse'), ('cursor', 'pointer', 'help'), ('direction', 'rtl', 'ltr'),
         ('text-align', 'center', 'right'), ('white-space', 'pre', 'nowrap'), ('font-family', 'serif', 'monospace'), ('font-style', 'italic', 'oblique'), ('list-style-type', 'square', 'circle'), ('word-spacing', '1em', '4px'),
         ('border-color', 'currentcolor', 'rgb(4, 5, 6)'), ('width', '111px', '50%'), ('margin-left', '2em', '11px'), ('display', 'inline-block', 'flex'), ('background-color', 'rgb(7, 7, 7)', 'currentcolor'), ('opacity', '0.5', '0.25'),
         ('text-decoration-line', 'underline', 'overline'), ('border-collapse', 'collapse', 'separate'), ('quotes', '"a" "b"', 'none'), ('tab-size', '3', '5'), ('text-transform', 'uppercase', 'lowercase'), ('color-scheme', 'dark', 'light')]
# what the document says of the host: (label, how)
OUTER = [('nothing', None), ('a rule for the tag', 'x-h { P: V }'), ('a style attribute', 'INLINE'), ('its parent has it', 'PARENT'), ('a rule with !important', 'x-h { P: V !important }'), ('a rule for *', '* { P: V }'), ('inherit on the host, its parent has it', 'x-h { P: inherit } PARENT')]
# what the tree's sheet says: (label, rule with P: W)
INNER = [('nothing', ''), (':host', ':host { P: W }'), (':host, important', ':host { P: W !important }'), ('the child: inherit', '.inner { P: inherit }'), ('the child: its own', '.inner { P: W }'), ('the child: unset', '.inner { P: unset }'),
         ('the child: initial', '.inner { P: initial }'), ('slot', 'slot { P: W }'), ('::slotted', '::slotted(*) { P: W }'), (':host .inner', ':host .inner { P: W }'), (':host > .inner b', ':host > .inner b { P: W }'), ('the child: revert', '.inner { P: revert }')]
cases = []
for (p, v, w2), (ol, how), (il, rule) in itertools.product(PROPS, OUTER, INNER):
    if (PROPS.index((p, v, w2)) * 5 + OUTER.index((ol, how)) * 3 + INNER.index((il, rule)) * 7) % 3 and not (how in (None, 'x-h { P: V }', 'INLINE') and rule in ('', ':host { P: W }', '.inner { P: inherit }')): continue
    cases.append({'label': '%s: %s / %s | outside %s | inside %s' % (p, v, w2, ol, il), 'p': p, 'v': v, 'w': w2, 'how': how, 'rule': rule.replace('P', p, 1).replace('W', w2, 1) if rule else ''})
SEL = [':host', ':host b', ':host .inner', ':host > .inner', ':host > b', ':host(.c) b', ':host(.nomatch) b', ':host(x-h) .inner', 'b', '.inner b', '.inner > b', ':scope', ':scope b', ':scope > .inner', ':root', ':root b', 'x-h b', 'x-h', 'body b', 'body .inner',
       '.outer b', 'html b', '* b', ':host *', ':host > *', ':host :host', ':is(:host) b', ':where(:host) .inner', ':host:not(.z) b', ':not(:host) b', ':host-context(.outer) b', ':host b, i', 'i', ':host i', 'slot', ':host slot', '::slotted(i)', ':host(.c)', ':host(.c) > .inner > b',
       ':host .inner:has(b)', ':has(b)', ':host:has(b)', 'b:is(:host b)', 'b:not(:host b)', ':host ~ b', ':host + .inner', '#h b', '#h', '.c b', ':host-context(body) .inner', ':host(:not(.c)) b', ':host b:first-child', ':host .inner:only-child', ':HOST b']
open('hin.html', 'w').write('<!doctype html><html><head><meta charset="utf-8"><style id="doc"></style><style>html,body{margin:0} #out{width:400px;font:16px/20px monospace;color:rgb(50, 60, 70)}</style></head><body class="outer"><div id="out"></div></body></html>\n')
open('hin.js', 'w').write('function OUT(s) { console.log(s); }\nvar CASES = ' + json.dumps(cases) + ', SEL = ' + json.dumps(SEL) + r''';
var out = document.getElementById("out"), doc = document.getElementById("doc");
window.MAKE = function (c, inlineStyle, mode) {
  var wrap = document.createElement("div"); wrap.className = "wrap";
  var h = document.createElement("x-h"); h.id = "h"; h.className = "c"; h.setAttribute("data-a", "1");
  if (inlineStyle) h.setAttribute("style", inlineStyle);
  h.innerHTML = '<i id="lt">s</i>';
  var r = h.attachShadow({mode: mode || "open"});
  r.innerHTML = "<style>" + (c ? c.rule : "") + '</style><div class="inner" id="in"><b id="gb">g</b></div><slot id="sl"><u id="fb">f</u></slot><slot name="none" id="sl2"><u id="fb2">f</u></slot><x-n id="nh"></x-n>';
  var r2 = r.getElementById("nh").attachShadow({mode: "open"}); r2.innerHTML = '<p id="np" style="margin:0">n</p>';
  wrap.appendChild(h); out.appendChild(wrap);
  return {wrap: wrap, h: h, r: r, r2: r2};
};
window.CS = function (e, p) { return e ? getComputedStyle(e).getPropertyValue(p) : "no element"; };
for (var i = 0; i < CASES.length; i++) {
  var c = CASES[i], a = [];
  try {
    var sheet = "", inl = "", par = "";
    if (c.how) {
      if (c.how.indexOf("INLINE") >= 0) inl = c.p + ": " + c.v;
      if (c.how.indexOf("PARENT") >= 0) par = c.p + ": " + c.v;
      sheet = c.how.replace("INLINE", "").replace("PARENT", "").replace("P", c.p).replace("V", c.v);
    }
    doc.textContent = sheet;
    var t = MAKE(c, inl);
    if (par) t.wrap.setAttribute("style", par);
    a.push(["the host", CS(t.h, c.p)], ["the tree's child", CS(t.r.getElementById("in"), c.p)], ["the grandchild", CS(t.r.getElementById("gb"), c.p)], ["the slotted node", CS(t.h.firstChild, c.p)],
           ["the slot", CS(t.r.getElementById("sl"), c.p)], ["the fallback of an empty slot", CS(t.r.getElementById("fb2"), c.p)], ["the nested host", CS(t.r.getElementById("nh"), c.p)], ["the nested tree's child", CS(t.r2.getElementById("np"), c.p)]);
  } catch (e) { a.push(["threw", e.name]); }
  out.textContent = ""; doc.textContent = "";
  for (var j = 0; j < a.length; j++) OUT("hin " + c.label + " | " + a[j][0] + " => " + a[j][1]);
}
// (2) the host changes under a rule that names it with a descendant
var CH = [["class taken away", function (h) { h.className = ""; }], ["class changed to d", function (h) { h.className = "d"; }], ["class added", function (h) { h.classList.add("e"); }], ["id changed", function (h) { h.id = "h2"; }],
          ["attribute taken away", function (h) { h.removeAttribute("data-a"); }], ["attribute changed", function (h) { h.setAttribute("data-a", "2"); }], ["nothing changed", function (h) {}], ["the host moved into another parent", function (h) { var d = document.createElement("section"); d.className = "sec"; out.appendChild(d); d.appendChild(h); }]];
var RULES = [":host(.c) .inner", ":host(.c) > .inner b", ":host(.d) .inner", ":host(.e) b", ":host(#h) .inner", ":host(#h2) b", ":host([data-a]) .inner", ":host([data-a=\"2\"]) b", ":host(:not(.c)) .inner", ":host .inner", ":host(.c)", ":host(.c) slot", ":host(.c) ::slotted(i)",
             ":host-context(.sec) .inner", ":host(.c.e) .inner", ":host(.c) .inner, :host(.d) b", ":host(:is(.d, .e)) b", ":host(.c:not(.e)) .inner"];
for (var r = 0; r < RULES.length; r++) for (var k = 0; k < CH.length; k++) {
  var q = "hin changed | " + RULES[r] + " { color } | " + CH[k][0], ans;
  try {
    var t = MAKE({rule: RULES[r] + " { color: rgb(1, 2, 3) }"}, "");
    var before = [CS(t.h, "color"), CS(t.r.getElementById("in"), "color"), CS(t.r.getElementById("gb"), "color"), CS(t.h.firstChild, "color"), CS(t.r.getElementById("sl"), "color")].join(" / ");
    CH[k][1](t.h);
    ans = before + " then " + [CS(t.h, "color"), CS(t.r.getElementById("in"), "color"), CS(t.r.getElementById("gb"), "color"), CS(t.h.firstChild, "color"), CS(t.r.getElementById("sl"), "color")].join(" / ");
  } catch (e) { ans = "threw " + e.name; }
  out.textContent = "";
  OUT(q + " => " + ans);
}
// (3) the script's matchers
var t = MAKE(null, "");
var FROM = [["the grandchild", function () { return t.r.getElementById("gb"); }], ["the tree's child", function () { return t.r.getElementById("in"); }], ["the slotted node", function () { return t.h.firstChild; }], ["the host", function () { return t.h; }],
            ["the slot", function () { return t.r.getElementById("sl"); }], ["the nested tree's child", function () { return t.r2.getElementById("np"); }], ["the nested host", function () { return t.r.getElementById("nh"); }]];
var ROOTS = [["the tree's root", function () { return t.r; }], ["the tree's child", function () { return t.r.getElementById("in"); }], ["the document", function () { return document; }], ["the host", function () { return t.h; }], ["the nested tree's root", function () { return t.r2; }], ["a fragment", function () { var f = document.createDocumentFragment(); f.appendChild(document.createElement("div")).innerHTML = '<div class="inner"><b>x</b></div>'; return f; }]];
function ids(list) { var o = []; for (var n = 0; n < list.length; n++) o.push(list[n].id || list[n].tagName.toLowerCase()); return o.length + ": " + o.join(","); }
for (var s = 0; s < SEL.length; s++) {
  for (var f = 0; f < FROM.length; f++) {
    var e = FROM[f][1](), ans;
    try { ans = String(e.matches(SEL[s])); } catch (x) { ans = "threw " + x.name; }
    OUT("hin matches | " + SEL[s] + " | " + FROM[f][0] + " => " + ans);
    try { var cl = e.closest(SEL[s]); ans = cl ? (cl.id || cl.tagName.toLowerCase()) : "null"; } catch (x) { ans = "threw " + x.name; }
    OUT("hin closest | " + SEL[s] + " | " + FROM[f][0] + " => " + ans);
  }
  for (var f = 0; f < ROOTS.length; f++) {
    var e = ROOTS[f][1](), ans;
    try { ans = ids(e.querySelectorAll(SEL[s])); } catch (x) { ans = "threw " + x.name; }
    OUT("hin querySelectorAll | " + SEL[s] + " | " + ROOTS[f][0] + " => " + ans);
    try { var one = e.querySelector(SEL[s]); ans = one ? (one.id || one.tagName.toLowerCase()) : "null"; } catch (x) { ans = "threw " + x.name; }
    OUT("hin querySelector | " + SEL[s] + " | " + ROOTS[f][0] + " => " + ans);
  }
}
out.textContent = "";
OUT("hin the end => reached");
''')
print(len(cases), 'cases;', len(SEL), 'selectors')
