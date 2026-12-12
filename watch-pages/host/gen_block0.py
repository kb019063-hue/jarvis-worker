import json
# the rule in the shadow tree's sheet: (label, selector)
inner = [
 ':host', ':host(.c)', ':host(#h)', ':host([data-a])', ':host(x-a)', ':host(:not(.c))', ':host(.c.d)', ':host(.nomatch)', ':host(*)', ':host(.c):not(.z)',
 ':host-context(.outer)', ':host-context(body)', ':host-context(.nomatch)', ':host:host', ':is(:host)', ':where(:host)', ':host, .zz', ':not(:host)',
 ':host()', ':host(.a .b)', ':host .inner', ':host > .inner', '*', ':host(.c)::before', ':HOST', ':host:not(.nomatch)', ':host(.C)', ':root',
 ':host(:host)', ':host(.c), :host(.d)', 'x-a', '.c',
 ':host.c', ':host[data-a]', ':host#h', 'x-a:host', ':host:hover', ':host:first-child', ':host:is(.c)', ':host:where(.c)', ':host(.c):host(.d)', ':host(.c).d',
 '*:host', ':host:host(.c)', ':host:not(:host)', ':host(:is(.c, .zz))', ':host(:not(.nomatch))', ':host(.c:not(.z))', ':host:not(.c)', ':host-context(.outer):not(.z)', ':host:empty', ':host:root',
]
# what the document says of the host
outer = [('nothing', ''), ('tag', 'x-a { P }'), ('class', '.c { P }'), ('id', '#h%d { P }'), ('tag important', 'x-a { P !important }'), ('star', '* { P }'), ('inline', 'INLINE')]
props = [('color', 'rgb(1, 2, 3)', 'rgb(9, 8, 7)'), ('width', '111px', '222px'), ('display', 'inline-block', 'table'), ('--v', 'in', 'out'), ('margin-left', '11px', '22px')]
imps = ['', ' !important']
# What else stands in a compound with :host, in lists with a branch that matches, in the last compound of a complex selector, with the universal selector.
inner2 = [
 '*|*:host', '|*:host', '*|x-a:host', ':host*', '*:host(.c)', '*:host(*)', '*:host-context(.outer)', '*:host:not(.z)', '*:is(:host)', '*:where(:host)', ':is(*):host', ':not(*):host',
 ':host:is(*)', ':host:where(*)', ':host:not(*)', ':host:not(:not(*))', ':host(*):not(.z)', ':host(*).c',
 ':is(:host, .inner)', ':is(.inner, :host)', ':where(:host, .inner)', ':is(:host(.c), .inner)', ':is(:host(.nomatch), .inner)', ':not(:host, .zz)', ':not(.zz, :host)', ':not(.inner, .zz)', ':is(:host):not(.z)', ':is(:host, .inner):not(.z)',
 ':host:is(:host)', ':host:is(:host(.c))', ':host:where(:host)', ':host:not(:host(.nomatch))', ':host:not(:host(.c))', ':host(.c):is(:host)', ':is(:host):is(:host)', ':is(:is(:host))', ':not(:not(:host))', ':is(:not(:not(:host)))',
 '.outer :host', 'body :host', '* :host', 'html > body :host', ':host :host', ':host > :host', '#out > :host', '.nomatch :host', ':host + .inner', ':host ~ .inner', ':host(.c) .inner', ':host-context(.outer) .inner', ':host-context(.outer) > .inner',
 ':host, *', '*, :host', ':host, .inner', ':host(.nomatch), .inner', ':host, :host(.c)',
 ':host:has(.inner)', ':host:has(*)', ':host(:has(i))', ':host:has(i)', '::slotted(i)', ':host ::slotted(i)', ':host::slotted(i)', ':host(.c) ::slotted(*)',
 ':scope', ':host:scope', ':scope > .inner', ':scope .inner', ':host:defined', ':host:not(:defined)', ':host:only-child', ':host:nth-child(1)', ':host:last-child', ':host:focus', ':host:lang(en)', ':host:dir(ltr)',
 ':host::after', ':host::part(x)', ':host(.c)::first-line', ':host:host:host', ':host(.c):host(.d):host(#nomatch)', ':host(x-a.c[data-a])', ':host( .c )', ':host(.c,.d)', ':host(.c, .nomatch)', ':host-context(.outer .nomatch)', ':host-context(*)', ':host-context(x-a)', ':host-context(.c)',
]
rules2 = [
 ':host { & { P } }', ':host { &:not(.z) { P } }', ':host { &.c { P } }', ':host { & .inner { P } }', ':host { .inner & { P } }', ':host { > .inner { P } }', ':host { *& { P } }', ':host { &:host { P } }', ':host { &:host(.c) { P } }',
 ':host(.c) { & { P } }', ':host(.nomatch) { & { P } }', '.inner { :host & { P } }', '.inner { :host(.c) > & { P } }', ':host { :is(&) { P } }', ':host { :not(&) { P } }', ':host { & & { P } }',
 '@media all { :host { P } }', '@media all { *:host { P } }', '@supports (color: red) { :host { P } }', '@layer a { :host { P } }', '@layer a { :host { P } } @layer b { :host(.c) { P } }', '@scope { :host { P } }', '@scope (:host) { :scope { P } }', '@scope (:host) { .inner { P } }',
 '@media all { :host { & { P } } }', '@namespace url(http://www.w3.org/1999/xhtml); *|*:host { P }', '@namespace h url(http://www.w3.org/1999/xhtml); h|x-a:host { P }', '@namespace h url(http://www.w3.org/1999/xhtml); h|*:host { P }',
 '@namespace s url(http://www.w3.org/2000/svg); :host { P }', '@namespace url(http://www.w3.org/2000/svg); :host { P }', '@namespace url(http://www.w3.org/2000/svg); :host(x-a) { P }', '@namespace url(http://www.w3.org/2000/svg); .inner { P }',
]
assert not set(inner2) & set(inner), set(inner2) & set(inner)
outer2 = [o for o in outer if o[0] in ('nothing', 'tag', 'class', 'inline')]
props2 = [p for p in props if p[0] in ('color', 'width', '--v')]
cases = []
for sel in inner:
    for (olabel, orule) in outer:
        for (prop, vin, vout) in props:
            for imp in (imps if olabel in ('nothing', 'tag', 'tag important', 'inline') else imps[:1]):
                cases.append({'q': '%s { %s%s } | outside %s' % (sel, prop, imp, olabel), 'sel': sel, 'prop': prop, 'vin': vin, 'vout': vout, 'imp': imp, 'outer': olabel, 'orule': orule})
old_hosts = len(cases)
for (sel, rule) in [(x, '') for x in inner2] + [('', r) for r in rules2]:
    for (olabel, orule) in outer2:
        for (prop, vin, vout) in props2:
            for imp in (imps if olabel in ('nothing', 'tag', 'inline') else imps[:1]):
                cases.append({'q': '%s | outside %s' % ((rule.replace('P', prop + imp)) if rule else '%s { %s%s }' % (sel, prop, imp), olabel), 'sel': sel, 'rule': rule, 'prop': prop, 'vin': vin, 'vout': vout, 'imp': imp, 'outer': olabel, 'orule': orule})
assert len({c['q'] for c in cases}) == len(cases)
js = '''function OUT(s) { console.log(s); }
var CASES = @@CASES@@;
function show(v) { return v === undefined ? "undefined" : JSON.stringify(String(v)); }
var out = document.getElementById("out"), sheet = document.getElementById("doc").sheet;
for (var i = 0; i < CASES.length; i++) {
  var c = CASES[i], q = c.q.split(" => ").join(" =\\u200b> ");
  var host = document.createElement("x-a"); host.id = "h" + i; host.className = "c d"; host.setAttribute("data-a", "1");
  var light = document.createElement("i"); light.textContent = "l"; host.appendChild(light);
  if (c.outer === "inline") host.style.setProperty(c.prop, c.vout);
  else if (c.orule) { try { sheet.insertRule(c.orule.replace("%d", i).replace("P", c.prop + ": " + c.vout).replace(" !important", " !important"), sheet.cssRules.length); } catch (e) {} }
  out.appendChild(host);
  var root, made = "ok";
  try { root = host.attachShadow({mode: i % 2 ? "open" : "closed"}); } catch (e) { made = "threw " + e.name; }
  if (root) {
    var st = document.createElement("style"); st.textContent = c.rule ? c.rule.split("P").join(c.prop + ": " + c.vin + c.imp) : c.sel + " { " + c.prop + ": " + c.vin + c.imp + " }";
    var inner = document.createElement("b"); inner.className = "inner"; inner.textContent = "x";
    root.appendChild(st); root.appendChild(inner); root.appendChild(document.createElement("slot"));
    var cs = getComputedStyle(host);
    OUT(q + " | host => " + show(cs.getPropertyValue(c.prop)));
    OUT(q + " | inner => " + show(getComputedStyle(inner).getPropertyValue(c.prop)));
    OUT(q + " | light child => " + show(getComputedStyle(light).getPropertyValue(c.prop)));
    if (c.prop === "width" || c.prop === "margin-left") { var r = host.getBoundingClientRect(), R = out.getBoundingClientRect(); OUT(q + " | host box => " + Math.round(r.width) + " at " + Math.round(r.left - R.left)); }
    var rules; try { rules = st.sheet ? st.sheet.cssRules.length : "no sheet"; } catch (e) { rules = "threw " + e.name; }
    OUT(q + " | rules in the sheet => " + rules);
  } else OUT(q + " | attachShadow => " + made);
  out.removeChild(host);
  if (c.orule && c.outer !== "inline") { try { sheet.deleteRule(sheet.cssRules.length - 1); } catch (e) {} }
}
// the other doors, and what a selector says from outside
function door(name, fill) {
  var host = document.createElement("x-b"); out.appendChild(host);
  var a;
  try { var root = host.attachShadow({mode: "open"}); fill(root, host); a = show(getComputedStyle(host).width) + " " + show(getComputedStyle(host).getPropertyValue("--v")); } catch (e) { a = "threw " + e.name; }
  OUT("door: " + name + " => " + a); out.removeChild(host);
}
door("a style element", function (root) { var st = document.createElement("style"); st.textContent = ":host { width: 111px; --v: in }"; root.appendChild(st); });
door("innerHTML of the root", function (root) { root.innerHTML = "<style>:host { width: 111px; --v: in }</style><b>x</b>"; });
door("insertRule into the root's sheet", function (root) { var st = document.createElement("style"); root.appendChild(st); st.sheet.insertRule(":host { width: 111px; --v: in }", 0); });
door("textContent set after the element is in", function (root) { var st = document.createElement("style"); root.appendChild(st); st.textContent = ":host { width: 111px; --v: in }"; });
door("adoptedStyleSheets", function (root) { var s = new CSSStyleSheet(); s.replaceSync(":host { width: 111px; --v: in }"); root.adoptedStyleSheets = [s]; });
door("two style elements, the later wins", function (root) { root.innerHTML = "<style>:host { width: 111px; --v: in }</style><style>:host { width: 112px; --v: later }</style>"; });
door("the style element taken out again", function (root) { var st = document.createElement("style"); st.textContent = ":host { width: 111px; --v: in }"; root.appendChild(st); getComputedStyle(root.host).width; root.removeChild(st); });
door("the rule deleted again", function (root) { var st = document.createElement("style"); st.textContent = ":host { width: 111px; --v: in }"; root.appendChild(st); getComputedStyle(root.host).width; st.sheet.deleteRule(0); });
door("a media rule around it", function (root) { root.innerHTML = "<style>@media all { :host { width: 111px; --v: in } }</style>"; });
door("a media rule that does not match", function (root) { root.innerHTML = "<style>@media print { :host { width: 111px; --v: in } }</style>"; });
door("a disabled sheet", function (root) { var st = document.createElement("style"); st.textContent = ":host { width: 111px; --v: in }"; root.appendChild(st); st.sheet.disabled = true; });
door("a host inside another host's tree: the outer tree's :host", function (root, host) { root.innerHTML = "<style>:host { width: 111px; --v: outer }</style><x-c id=k></x-c>"; var k = root.getElementById("k"); k.attachShadow({mode: "open"}).innerHTML = "<b>y</b>"; OUT("door: ...and the inner host => " + show(getComputedStyle(k).width) + " " + show(getComputedStyle(k).getPropertyValue("--v"))); });
door("a host inside another host's tree: the inner tree's :host", function (root, host) { root.innerHTML = "<x-c id=k></x-c>"; var k = root.getElementById("k"); k.attachShadow({mode: "open"}).innerHTML = "<style>:host { width: 113px; --v: inner }</style>"; OUT("door: ...and the inner host => " + show(getComputedStyle(k).width) + " " + show(getComputedStyle(k).getPropertyValue("--v"))); });
var h2 = document.createElement("x-d"); h2.className = "c"; out.appendChild(h2); var r2 = h2.attachShadow({mode: "open"}); r2.innerHTML = "<style>:host { --v: in }</style><b class=inner>x</b>";
[":host", ":host(.c)", "x-d", ":host-context(body)", ":not(:host)"].forEach(function (sel) {
  var a; try { a = String(h2.matches(sel)); } catch (e) { a = "threw " + e.name; } OUT("from outside: host.matches(" + sel + ") => " + a);
  try { a = String(document.querySelector(sel) === h2); } catch (e) { a = "threw " + e.name; } OUT("from outside: document.querySelector(" + sel + ") is the host => " + a);
  try { a = String(r2.querySelector(sel)); } catch (e) { a = "threw " + e.name; } OUT("from inside: root.querySelector(" + sel + ") => " + a);
  try { a = String(r2.querySelector(".inner").matches(sel)); } catch (e) { a = "threw " + e.name; } OUT("from inside: inner.matches(" + sel + ") => " + a);
});
OUT("the end => reached");
'''.replace('@@CASES@@', json.dumps(cases))
open('host.js', 'w').write(js)
open('host.html', 'w').write('<!doctype html><html><head><style id="doc">html,body{margin:0}</style></head><body class="outer"><div id="out" style="width:400px"></div></body></html>\n')
print(len(cases), 'hosts;', old_hosts, 'of the page of 10 December 06:00,', len(inner2), 'selectors and', len(rules2), 'whole rules more')
