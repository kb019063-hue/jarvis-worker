#!/usr/bin/env python3
"""sel.html and sel.js (#1044): what is left of a selection after a script changes its Range, calls a method of
the selection, or changes the tree under it. Eleven ways to make a selection, 62 things done to it; asked of each:
the anchor, the focus, the direction, the type, isCollapsed, rangeCount, the range's ends, whether getRangeAt(0)
is still the object held before, and the text. One answer a line; a fresh tree for every case.
python3 gen_sel.py; tools/watch/try.sh /path/sel"""
import json
MAKE = [
 ['forwards over two paragraphs', 's.setBaseAndExtent(a, 1, b, 3);'],
 ['backwards over two paragraphs', 's.setBaseAndExtent(b, 3, a, 1);'],
 ['forwards in one text', 's.setBaseAndExtent(a, 1, a, 4);'],
 ['backwards in one text', 's.setBaseAndExtent(a, 4, a, 1);'],
 ['a caret', 's.collapse(a, 2);'],
 ['all children of p', 's.selectAllChildren(p);'],
 ['a range added', 'var r0 = document.createRange(); r0.setStart(a, 1); r0.setEnd(b, 3); s.addRange(r0);'],
 ['a caret extended forwards', 's.collapse(a, 1); s.extend(b, 3);'],
 ['a caret extended backwards', 's.collapse(b, 3); s.extend(a, 1);'],
 ['backwards over elements', 's.setBaseAndExtent(d, 2, p, 0);'],
 ['nothing selected', 's.removeAllRanges();'],
]
DO = [
 # the Range the selection holds, changed by script
 'r.setStart(a, 0)', 'r.setEnd(b, 5)', 'r.setStart(b, 5)', 'r.setEnd(a, 0)', 'r.setStart(a, 1)', 'r.setEnd(b, 3)', 'r.collapse(true)', 'r.collapse(false)', 'r.selectNode(q)', 'r.selectNodeContents(p)', 'r.selectNodeContents(a)',
 'r.setStartBefore(q)', 'r.setEndAfter(p)', 'r.setStartAfter(q)', 'r.setEndBefore(p)', 'r.deleteContents()', 'r.extractContents()', 'r.cloneContents()', 'r.insertNode(document.createTextNode("X"))',
 'r.surroundContents(document.createElement("i"))', 'r.detach()', 'r.setStart(loose, 0)', 'r.setEnd(loose, 1)', 'r.selectNode(loose.firstChild)', 'r.cloneRange().setStart(a, 0)',
 # the selection's own methods
 's.collapseToStart()', 's.collapseToEnd()', 's.extend(a, 0)', 's.extend(b, 6)', 's.extend(a, 2)', 's.extend(p, 1)', 's.deleteFromDocument()', 's.selectAllChildren(q)', 's.setPosition(b, 2)', 's.empty()', 's.removeRange(r)',
 's.addRange(fresh)', 's.setBaseAndExtent(b, 2, b, 2)', 's.setBaseAndExtent(b, 4, b, 2)', 's.collapse(null)', 's.collapse(loose, 0)', 's.extend(loose, 0)', 's.setBaseAndExtent(loose, 0, a, 1)', 's.selectAllChildren(loose)',
 's.modify("extend", "forward", "character")', 's.modify("extend", "backward", "character")', 's.modify("move", "forward", "character")',
 # the tree under it
 'a.data = "xy"', 'a.deleteData(0, 3)', 'a.insertData(0, "ZZ")', 'a.splitText(2)', 'a.replaceData(1, 2, "QQQQ")', 'p.remove()', 'q.remove()', 'a.remove()', 'p.textContent = "new"', 'p.innerHTML = "<i>x</i>"',
 'document.body.insertBefore(q, p)', 'p.appendChild(b)', 'q.insertBefore(a, b); q.normalize()', 'd.remove()', 'document.body.textContent = ""',
]
HTML = '<p id="p">abcdef</p><p id="q">ghijkl</p><div id="d"><span id="s1">mn</span><b id="s2">op</b></div>'
open('sel.html', 'w').write('<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0;font:16px/20px monospace}</style></head><body>' + HTML + '</body></html>\n')
open('sel.js', 'w').write('function OUT(s) { console.log(s); }\nvar MAKE = ' + json.dumps(MAKE) + ', DO = ' + json.dumps(DO) + ', HTML = ' + json.dumps(HTML) + ''';
var s = getSelection();
for (var i = 0; i < MAKE.length; i++) for (var j = 0; j < DO.length; j++) {
  s.removeAllRanges(); document.body.innerHTML = HTML;
  var p = document.getElementById("p"), q = document.getElementById("q"), d = document.getElementById("d"), a = p.firstChild, b = q.firstChild;
  var loose = document.createElement("div"); loose.textContent = "loose";
  var fresh = document.createRange(); fresh.setStart(b, 1); fresh.setEnd(b, 2);
  var N = [[a, "a"], [b, "b"], [p, "p"], [q, "q"], [d, "d"], [document.body, "body"], [loose, "loose"], [loose.firstChild, "loosetext"], [document.getElementById("s1"), "s1"], [document.getElementById("s2"), "s2"]];
  var point = function (n, off) { if (!n) return "null@" + off; for (var k = 0; k < N.length; k++) if (N[k][0] === n) return N[k][1] + "@" + off; return n.nodeName + (n.isConnected ? "" : "(out)") + "@" + off; };
  var label = "sel " + MAKE[i][0] + " | " + DO[j], r = null, made = "ok", did;
  try { (0, eval)("(function (s, a, b, p, q, d) { " + MAKE[i][1] + " })")(s, a, b, p, q, d); r = s.rangeCount ? s.getRangeAt(0) : null; } catch (e) { made = "threw " + e.name; }
  try { (0, eval)("(function (s, r, a, b, p, q, d, loose, fresh) { " + DO[j] + "; })")(s, r, a, b, p, q, d, loose, fresh); did = "ok"; } catch (e) { did = "threw " + e.name; }
  var ask = [
    ["made and done", function () { return made + ", " + did; }],
    ["anchor", function () { return point(s.anchorNode, s.anchorOffset); }],
    ["focus", function () { return point(s.focusNode, s.focusOffset); }],
    ["direction", function () { return String(s.direction); }],
    ["type and isCollapsed", function () { return s.type + " " + s.isCollapsed; }],
    ["rangeCount", function () { return String(s.rangeCount); }],
    ["the range", function () { if (!s.rangeCount) return "none"; var x = s.getRangeAt(0); return point(x.startContainer, x.startOffset) + " to " + point(x.endContainer, x.endOffset); }],
    ["the same Range object", function () { return r === null ? "none was held" : s.rangeCount ? String(s.getRangeAt(0) === r) : "none now"; }],
    ["the Range held before", function () { return r === null ? "none was held" : point(r.startContainer, r.startOffset) + " to " + point(r.endContainer, r.endOffset); }],
    ["the text", function () { return JSON.stringify(s.toString()); }]];
  for (var k = 0; k < ask.length; k++) { var ans; try { ans = ask[k][1](); } catch (e) { ans = "threw " + e.name; } OUT(label + " | " + ask[k][0] + " => " + ans); }
}
s.removeAllRanges();
OUT("sel the end => reached");
''')
import sys; sys.stderr.write('%d ways, %d things done, %d questions\n' % (len(MAKE), len(DO), len(MAKE) * len(DO) * 10 + 1))
