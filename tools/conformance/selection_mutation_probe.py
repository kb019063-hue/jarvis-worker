#!/usr/bin/env python3
"""What a script's mutation leaves of a selection, asked in three implementations.

Phase 911 kept a direction bit beside the live Range and followed the
Selection API draft when a script edits that Range; Chromium 158 turns the
selection forwards instead, and jsdom keeps the direction — a shape the
selection lane cannot grade because the two references disagree. This probe
asks the four things Phase 911 named as still open, one page per question so
no answer can see another's state, and prints all three engines' answers:

  A  the anchor, focus and direction after a script edits the selected Range
  B  whether a selection method replaces the Range object it held
  C  what a node outside the document does to setBaseAndExtent, collapse,
     extend, selectAllChildren and containsNode
  D  what an anchor or focus inside a shadow tree reports

jsdom has no `direction`, so those cells read `undefined` there; Chromium is
the oracle for the direction rows, both references for everything they agree
on. The suite pins the answers that were measured here.

Usage: python3 tools/conformance/selection_mutation_probe.py
"""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'selectors'))
import diff_selectors as reference

HTML = ('<!doctype html><p id="p">abcdef</p><p id="q">ghijkl</p>'
        '<div id="host"></div>')

SNAP = '''function point(n, off) {
  if (!n) return 'null@' + off;
  var name = n === a ? 'a' : n === b ? 'b' : n.nodeName;
  return name + '@' + off;
}
function snap() {
  var r = s.rangeCount ? s.getRangeAt(0) : null;
  return point(s.anchorNode, s.anchorOffset) + '-' + point(s.focusNode, s.focusOffset)
      + ' range=' + (r ? point(r.startContainer, r.startOffset) + '-' + point(r.endContainer, r.endOffset) : 'none')
      + ' direction=' + String(s.direction);
}
'''

SETUP = '''function OUT(s) { console.log(s); }
var p = document.getElementById('p'), q = document.getElementById('q');
var a = p.firstChild, b = q.firstChild;
var s = getSelection();
function attempt(label, body) {
  try { OUT(label + ' | hits=' + body()); }
  catch (e) { OUT(label + ' | hits=threw ' + (e && e.name)); }
}
'''

CASES = []


def case(name, body, html=HTML, extra=''):
    CASES.append({'name': name, 'html': html,
                  'code': SETUP + extra + SNAP + body})


# A — a script edits the selected Range: what the selection becomes.
case('a1 setStart on backward', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).setStart(a, 2);
  return snap();
});''')
case('a2 setEnd on backward', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).setEnd(a, 4);
  return snap();
});''')
case('a3 collapse then expand', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  r.collapse(true);
  var first = snap();
  r.setEnd(a, 5);
  return first + ' then ' + snap();
});''')
case('a4 setStart cross-node', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).setStart(b, 0);
  return snap();
});''')
case('a5 setEnd on forward', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 5);
  s.getRangeAt(0).setEnd(a, 3);
  return snap();
});''')
case('a6 setStart on forward', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 5);
  s.getRangeAt(0).setStart(a, 4);
  return snap();
});''')
case('a7 setStart to the end point', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).setStart(a, 5);
  return snap();
});''')
case('a8 two edits', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  r.setStart(a, 2);
  var first = snap();
  r.setEnd(a, 4);
  return first + ' then ' + snap();
});''')
case('a9 setStart then collapseToStart', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).setStart(a, 2);
  s.collapseToStart();
  return snap();
});''')
case('a10 deleteFromDocument on backward', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.deleteFromDocument();
  return snap();
});''')

case('a12 no-op setEnd on backward', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).setEnd(a, 5);
  return snap();
});""")
case('a13 no-op setStart on backward', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).setStart(a, 1);
  return snap();
});""")
case('a14 selectNode on backward', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).selectNode(q);
  return snap();
});""")
case('a15 selectNodeContents on backward', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).selectNodeContents(p);
  return snap();
});""")
case('a16 setStartBefore on backward', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).setStartBefore(q);
  return snap();
});""")

case('a17 insertNode on backward', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var span = document.createElement('span');
  s.getRangeAt(0).insertNode(span);
  return snap();
});""")

case('a18 deleteContents on backward', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).deleteContents();
  return snap();
});""")
case('a19 extractContents on backward', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).extractContents();
  return snap();
});""")
case('a20 range collapse on backward', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  s.getRangeAt(0).collapse(true);
  return snap();
});""")
case('a21 surroundContents on backward', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 3, a, 1);
  var span = document.createElement('span');
  s.getRangeAt(0).surroundContents(span);
  return snap();
});""")

case('a22 setBaseAndExtent equal points', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 2, a, 2);
  return snap();
});""")
case('a23 extend to the anchor point', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.extend(a, 1);
  return snap();
});""")
case('a24 extend one step back to the anchor', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 4, a, 1);
  s.extend(a, 4);
  return snap();
});""")

case('a25 DOM deleteData collapsing the whole backward range', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  a.deleteData(0, 6);
  return snap();
});""")
case('a26 DOM deleteData collapsing a backward range in a span', """
attempt('answer', function () {
  s.setBaseAndExtent(b, 4, a, 1);
  a.deleteData(0, 6);
  return snap();
});""")

case('a28 collapseToStart then editing the old range', """
attempt('answer', function () {
  s.setBaseAndExtent(b, 4, a, 1);
  s.collapseToStart();
  var r = s.getRangeAt(0);
  r.setEnd(a, 5);
  return snap() + ' sameAsHeld=' + String(s.getRangeAt(0) === r) + ' heldEnd=' + r.endOffset;
});""")

case('a29 insertNode on a caret', """
attempt('answer', function () {
  s.collapse(a, 2);
  s.getRangeAt(0).insertNode(document.createTextNode('X'));
  return snap() + ' type=' + s.type + ' collapsed=' + s.isCollapsed;
});""")
case('a30 insertNode on a forward selection', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.getRangeAt(0).insertNode(document.createTextNode('X'));
  return snap();
});""")

# B — does the method keep the Range object it held?
case('b1 identity after collapseToStart', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  s.collapseToStart();
  return String(s.getRangeAt(0) === r);
});''')
case('b2 identity after collapseToEnd', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  s.collapseToEnd();
  return String(s.getRangeAt(0) === r);
});''')
case('b3 identity after collapse', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  s.collapse(p, 2);
  return String(s.getRangeAt(0) === r);
});''')
case('b4 identity after extend', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  s.extend(b, 1);
  return String(s.getRangeAt(0) === r);
});''')
case('b5 identity after setBaseAndExtent', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  s.setBaseAndExtent(b, 2, a, 3);
  return String(s.getRangeAt(0) === r);
});''')
case('b6 identity after deleteFromDocument', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  s.deleteFromDocument();
  return String(s.getRangeAt(0) === r);
});''')
case('b7 identity after selectAllChildren', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  s.selectAllChildren(p);
  return String(s.getRangeAt(0) === r);
});''')
case('b8 identity after addRange', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  s.removeAllRanges();
  s.addRange(r);
  return String(s.getRangeAt(0) === r) + ' count=' + s.rangeCount;
});''')
case('b9 identity after a script edit', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  r.setStart(a, 2);
  return String(s.getRangeAt(0) === r);
});''')
case('b10 identity after addRange of another', '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  var n = document.createRange();
  n.setStart(a, 1);
  n.setEnd(a, 3);
  s.addRange(n);
  return String(s.rangeCount) + ' same=' + String(s.getRangeAt(0) === r) + ' other=' + String(s.getRangeAt(0) === n);
});''')

case('b3b identity after valid collapse', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 5, a, 1);
  var r = s.getRangeAt(0);
  s.collapse(p, 0);
  return String(s.getRangeAt(0) === r);
});""")

# C — a node whose root is not the document.
DISCONNECTED_SETUP = '''
var disc = document.createElement('p');
disc.appendChild(document.createTextNode('zz'));
var dt = disc.firstChild;
'''
case('c1 setBaseAndExtent anchor disconnected', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.setBaseAndExtent(dt, 0, a, 2);
  return snap();
});''')
case('c2 setBaseAndExtent focus disconnected', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.setBaseAndExtent(a, 2, dt, 1);
  return snap();
});''')
case('c3 collapse to disconnected text', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.collapse(dt, 0);
  return snap();
});''')
case('c4 collapse to disconnected element', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.collapse(disc, 0);
  return snap();
});''')
case('c5 empty collapse to disconnected', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.removeAllRanges();
  s.collapse(dt, 0);
  return snap();
});''')
case('c6 empty setBaseAndExtent disconnected', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.removeAllRanges();
  s.setBaseAndExtent(dt, 0, dt, 1);
  return snap();
});''')
case('c7 extend to disconnected', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.extend(dt, 1);
  return snap();
});''')
case('c8 empty extend to disconnected', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.removeAllRanges();
  s.extend(dt, 1);
  return snap();
});''')
case('c9 selectAllChildren of disconnected', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.selectAllChildren(disc);
  return snap();
});''')
case('c10 containsNode of disconnected', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  return String(s.containsNode(disc, true)) + ',' + String(s.containsNode(disc, false));
});''')
case('c11 setBaseAndExtent both disconnected', DISCONNECTED_SETUP + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.setBaseAndExtent(dt, 1, dt, 0);
  return snap();
});''')

case('c12 collapse disconnected with a bad offset', DISCONNECTED_SETUP + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.collapse(dt, 99);
  return snap();
});""")
case('c13 setBaseAndExtent disconnected with bad offsets', DISCONNECTED_SETUP + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.setBaseAndExtent(dt, 99, a, 99);
  return snap();
});""")
case('c14 setBaseAndExtent connected bad offset, disconnected focus', DISCONNECTED_SETUP + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.setBaseAndExtent(a, 99, dt, 1);
  return snap();
});""")
case('c15 selectAllChildren document control', """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.selectAllChildren(document.body);
  return snap();
});""")

case('c16 setBaseAndExtent good anchor bad disconnected focus', DISCONNECTED_SETUP + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.setBaseAndExtent(a, 1, dt, 99);
  return snap();
});""")

case('c17 extend disconnected with a bad offset', DISCONNECTED_SETUP + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.extend(dt, 99);
  return snap();
});""")
# D — an anchor or focus inside a shadow tree.
SHADOW_OPEN = '''
var host = document.getElementById('host');
var sr = host.attachShadow({ mode: 'open' });
var span = document.createElement('span');
span.appendChild(document.createTextNode('inner'));
sr.appendChild(span);
var inner = span.firstChild;
function where(n) {
  if (!n) return 'null';
  var top = n;
  while (top.parentNode) top = top.parentNode;
  return n.nodeName + '/' + top.nodeName;
}
function snap2() {
  var r = s.rangeCount ? s.getRangeAt(0) : null;
  return where(s.anchorNode) + '@' + s.anchorOffset + '-' + where(s.focusNode) + '@' + s.focusOffset
      + ' range=' + (r ? where(r.startContainer) + '@' + r.startOffset + '-' + where(r.endContainer) + '@' + r.endOffset : 'none')
      + ' direction=' + String(s.direction)
      + ' anchorIsA=' + String(s.anchorNode === a) + ' focusIsA=' + String(s.focusNode === a);
}
'''
case('c18 selectAllChildren of shadow content', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.selectAllChildren(span);
  return snap2();
});""")

case('d1 setBaseAndExtent into open shadow', SHADOW_OPEN + '''
attempt('answer', function () {
  s.setBaseAndExtent(inner, 0, inner, 3);
  return snap2() + ' anchorIsInner=' + String(s.anchorNode === inner);
});''', html=HTML.replace('<div id="host"></div>', '<div id="host"></div>'))
case('d2 collapse into open shadow', SHADOW_OPEN + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.collapse(inner, 1);
  return snap2() + ' anchorIsInner=' + String(s.anchorNode === inner);
});''')
case('d3 extend into open shadow', SHADOW_OPEN + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.extend(inner, 2);
  return snap2() + ' focusIsInner=' + String(s.focusNode === inner);
});''')
case('d4 setBaseAndExtent light anchor shadow focus', SHADOW_OPEN + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, inner, 2);
  return snap2() + ' focusIsInner=' + String(s.focusNode === inner);
});''')
SHADOW_CLOSED = '''
var host = document.getElementById('host');
var sr = host.attachShadow({ mode: 'closed' });
var span = document.createElement('span');
span.appendChild(document.createTextNode('inner'));
sr.appendChild(span);
var inner = span.firstChild;
function where(n) {
  if (!n) return 'null';
  var top = n;
  while (top.parentNode) top = top.parentNode;
  return n.nodeName + '/' + top.nodeName;
}
function snap2() {
  var r = s.rangeCount ? s.getRangeAt(0) : null;
  return where(s.anchorNode) + '@' + s.anchorOffset + '-' + where(s.focusNode) + '@' + s.focusOffset
      + ' range=' + (r ? where(r.startContainer) + '@' + r.startOffset + '-' + where(r.endContainer) + '@' + r.endOffset : 'none')
      + ' direction=' + String(s.direction)
      + ' anchorIsA=' + String(s.anchorNode === a) + ' focusIsA=' + String(s.focusNode === a);
}
'''
case('d5 setBaseAndExtent into closed shadow', SHADOW_CLOSED + '''
attempt('answer', function () {
  s.setBaseAndExtent(inner, 0, inner, 3);
  return snap2() + ' anchorIsInner=' + String(s.anchorNode === inner);
});''')
case('d6 collapse into closed shadow', SHADOW_CLOSED + '''
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.collapse(inner, 1);
  return snap2() + ' anchorIsInner=' + String(s.anchorNode === inner);
});''')


case('d7 setBaseAndExtent shadow anchor light focus', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(inner, 0, a, 1);
  return snap2();
});""")
case('d8 setBaseAndExtent light anchor shadow focus again', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, inner, 2);
  return snap2();
});""")
case('d9 extend back to light from a shadow selection', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(inner, 0, inner, 3);
  s.extend(a, 2);
  return snap2();
});""")
case('d10 extend into shadow with range', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.extend(inner, 2);
  return snap2();
});""")
case('d11 collapse to light from a shadow selection', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(inner, 0, inner, 3);
  s.collapse(a, 2);
  return snap2();
});""")
case('d12 containsNode of shadow content from light', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  return String(s.containsNode(inner, true)) + ',' + String(s.containsNode(span, true));
});""")
case('d13 addRange into shadow', SHADOW_OPEN + """
attempt('answer', function () {
  s.removeAllRanges();
  var r = document.createRange();
  r.setStart(inner, 0);
  r.setEnd(inner, 3);
  s.addRange(r);
  return snap2();
});""")
case('d14 selectAllChildren of the shadow host', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.selectAllChildren(host);
  return snap2();
});""")

case('d15 cross-tree SBE discriminating', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(inner, 0, a, 1);
  var r = s.rangeCount ? s.getRangeAt(0) : null;
  return 'type=' + s.type + ' collapsed=' + s.isCollapsed + ' text=' + JSON.stringify(String(s))
      + ' anchorIsInner=' + String(s.anchorNode === inner) + ' focusIsInner=' + String(s.focusNode === inner)
      + ' focusIsA=' + String(s.focusNode === a)
      + ' range=' + (r ? 'startIsInner=' + String(r.startContainer === inner) + ' startIsA=' + String(r.startContainer === a)
                         + ' endIsInner=' + String(r.endContainer === inner) + ' endIsA=' + String(r.endContainer === a) : 'none')
      + ' direction=' + String(s.direction);
});""")
case('d16 cross-tree SBE the other way discriminating', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, inner, 2);
  var r = s.rangeCount ? s.getRangeAt(0) : null;
  return 'type=' + s.type + ' collapsed=' + s.isCollapsed + ' text=' + JSON.stringify(String(s))
      + ' anchorIsInner=' + String(s.anchorNode === inner) + ' anchorIsA=' + String(s.anchorNode === a)
      + ' focusIsInner=' + String(s.focusNode === inner)
      + ' range=' + (r ? 'startIsInner=' + String(r.startContainer === inner) + ' startIsA=' + String(r.startContainer === a)
                         + ' endIsInner=' + String(r.endContainer === inner) + ' endIsA=' + String(r.endContainer === a) : 'none')
      + ' direction=' + String(s.direction);
});""")
case('d17 cross-tree extend discriminating', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.extend(inner, 2);
  var r = s.rangeCount ? s.getRangeAt(0) : null;
  return 'type=' + s.type + ' collapsed=' + s.isCollapsed + ' text=' + JSON.stringify(String(s))
      + ' anchorIsA=' + String(s.anchorNode === a) + ' focusIsInner=' + String(s.focusNode === inner)
      + ' range=' + (r ? 'startIsInner=' + String(r.startContainer === inner) + ' startIsA=' + String(r.startContainer === a)
                         + ' endIsInner=' + String(r.endContainer === inner) + ' endIsA=' + String(r.endContainer === a) : 'none')
      + ' direction=' + String(s.direction);
});""")

HTML_HOST_FIRST = ('<!doctype html><div id="host"></div><p id="p">abcdef</p>'
                   '<p id="q">ghijkl</p>')
case('d18 host first SBE shadow anchor', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(inner, 0, a, 1);
  return snap2();
});""", html=HTML_HOST_FIRST)
case('d19 host first SBE shadow focus', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, inner, 2);
  return snap2();
});""", html=HTML_HOST_FIRST)
case('d20 host first extend into shadow', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.extend(inner, 2);
  return snap2();
});""", html=HTML_HOST_FIRST)

case('d21 tie mapped shadow against the host boundary', SHADOW_OPEN + """
attempt('answer', function () {
  var idx = Array.prototype.indexOf.call(document.body.childNodes, document.getElementById('host'));
  s.setBaseAndExtent(document.body, idx, inner, 0);
  return snap2() + ' idx=' + idx;
});""")
case('d22 shadow boundary against the host itself', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(inner, 2, document.getElementById('host'), 1);
  return snap2();
});""")
case('d23 extend into shadow with a bad offset', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(a, 1, a, 4);
  s.extend(inner, 99);
  return snap2();
});""")

case('d22b shadow against the host start boundary', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(inner, 2, document.getElementById('host'), 0);
  return snap2();
});""")
case('d22c host start boundary against shadow', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(document.getElementById('host'), 0, inner, 2);
  return snap2();
});""")
case('d24 extend from shadow with a bad offset on the light side', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(inner, 0, inner, 3);
  s.extend(a, 99);
  return snap2();
});""")

case('d25a host start against shadow in a host with light children', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(document.getElementById('host'), 0, inner, 0);
  return snap2();
});""", html='<!doctype html><div id="host">XY</div><p id="p">abcdef</p><p id="q">ghijkl</p>')
case('d25b shadow against host start with light children', SHADOW_OPEN + """
attempt('answer', function () {
  s.setBaseAndExtent(inner, 0, document.getElementById('host'), 0);
  return snap2();
});""", html='<!doctype html><div id="host">XY</div><p id="p">abcdef</p><p id="q">ghijkl</p>')
case('d25c light text against shadow with light children', SHADOW_OPEN + """
attempt('answer', function () {
  var xy = document.getElementById('host').firstChild;
  s.setBaseAndExtent(xy, 1, inner, 2);
  return snap2() + ' xy=' + (xy && xy.nodeName);
});""", html='<!doctype html><div id="host">XY</div><p id="p">abcdef</p><p id="q">ghijkl</p>')

def run_engine(cases):
    answers = {}
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        for item in cases:
            page = tmp / (item['name'] + '.html')
            script = tmp / (item['name'] + '.js')
            page.write_text(item['html'])
            script.write_text(item['code'])
            proc = subprocess.run(
                [str(ROOT / 'build' / 'litebird'), '--run-script', str(script), str(page)],
                capture_output=True, text=True, timeout=30)
            got = {}
            for line in proc.stdout.splitlines():
                if ' | hits=' in line:
                    key, value = line.split(' | hits=', 1)
                    got[key] = value
            answers[item['name']] = got
    return answers


def main():
    for path in (ROOT / 'build' / 'litebird',):
        if not path.exists():
            sys.exit('build/litebird is missing: run make -j4 build/litebird first')
    jsdom = reference.run_jsdom(CASES, ROOT / 'build' / 'jsdom', 4, 60)
    chromium = reference.run_chromium(CASES, str(ROOT / 'build' / 'reference'), 120)
    engine = run_engine(CASES)
    failed = False
    for item in CASES:
        name = item['name']
        print('==', name)
        for label, answers in (('jsdom', jsdom), ('chromium', chromium)):
            answer = answers[name]
            if answer.error:
                print(' ', label, 'ERROR', str(answer.error)[:200])
                failed = True
                continue
            print(' ', label, answer.answers.get('answer', answer.answers))
        print('  engine', engine[name].get('answer', engine[name]))
    # The references disagree on purpose in some rows; this probe only fails
    # when an engine did not answer at all.
    for item in CASES:
        name = item['name']
        if 'answer' not in engine[name]:
            print('ENGINE MISSING', name, engine[name])
            failed = True
        for label, answers in (('jsdom', jsdom), ('chromium', chromium)):
            if answers[name].error or 'answer' not in answers[name].answers:
                print('REFERENCE MISSING', label, name)
                failed = True
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
