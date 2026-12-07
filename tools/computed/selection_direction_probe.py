"""Compare direction and live-Range transitions with the pinned references.

Run after make diff-selection installs jsdom and Chromium. This probe prints
both independent answers, including direction (which jsdom does not expose).
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'selectors'))
import diff_selectors as reference

HTML = '<!doctype html><p id="p">abcdef</p><p id="q">ghijkl</p>'
CODE = '''function OUT(s) { console.log(s); }
var a = document.getElementById('p').firstChild;
var b = document.getElementById('q').firstChild;
var s = getSelection();
function point(n, off) { return (n === a ? 'a' : n === b ? 'b' : n ? n.nodeName : 'null') + '@' + off; }
function snap(name) {
  var r = s.rangeCount ? s.getRangeAt(0) : null;
  OUT(name + ' | hits=' + point(s.anchorNode, s.anchorOffset) + '-' + point(s.focusNode, s.focusOffset)
      + ' range=' + (r ? point(r.startContainer, r.startOffset) + '-' + point(r.endContainer, r.endOffset) : 'none')
      + ' direction=' + String(s.direction));
}
s.removeAllRanges(); snap('empty');
s.setBaseAndExtent(a, 1, a, 5); snap('forward');
s.setBaseAndExtent(a, 5, a, 1); snap('backward');
var r = s.getRangeAt(0); r.setStart(a, 2); snap('range-start');
r.setEnd(a, 4); snap('range-end');
r.collapse(true); snap('range-collapse');
r.setEnd(a, 5); snap('range-expand');
s.collapseToStart(); snap('collapse-start');
s.getRangeAt(0).setEnd(a, 4); snap('expand-after-collapse');
s.setBaseAndExtent(b, 3, a, 2); snap('cross-node');
try { s.setBaseAndExtent(a, 99, b, 2); } catch (e) { OUT('error | hits=' + e.name); } snap('after-error');
s.collapseToEnd(); snap('collapse-end');
s.setBaseAndExtent(a, 5, a, 1); s.selectAllChildren(a); snap('select-all');
s.setBaseAndExtent(a, 5, a, 1); s.removeAllRanges(); var n = document.createRange();
n.setStart(a, 1); n.setEnd(a, 4); s.addRange(n); snap('add-range');
s.setBaseAndExtent(a, 5, a, 1); s.deleteFromDocument(); snap('delete');
s.getRangeAt(0).setEnd(a, 2); snap('expand-after-delete');
s.setBaseAndExtent(a, 2, a, 2); s.getRangeAt(0).setStart(a, 1); snap('equal-then-expand');
s.setBaseAndExtent(a, 2, a, 1); s.addRange(n); snap('add-when-present');
s.collapse(a, 1); s.getRangeAt(0).setEnd(a, 2); snap('collapse-then-expand');
s.setBaseAndExtent(b, 4, a, 1); s.collapseToEnd(); s.getRangeAt(0).setStart(b, 1); snap('end-then-expand');
'''
MUTATION = """function OUT(s) { console.log(s); }
var s = getSelection(), p = document.getElementById('p'), q = document.getElementById('q');
var a = p.firstChild, b = q.firstChild;
s.setBaseAndExtent(b, 4, a, 2); a.deleteData(0, 1);
OUT('delete-data | hits=' + s.anchorOffset + ':' + s.focusOffset + ':' + (s.anchorNode === b) + ':' + (s.focusNode === a));
q.remove();
OUT('remove-node | hits=' + s.anchorNode.nodeName + ':' + s.anchorOffset + ':' + (s.focusNode === a) + ':' + s.focusOffset);
"""
case = [{'name': 'selection-direction', 'html': HTML, 'code': CODE},
        {'name': 'tree-mutations', 'html': HTML, 'code': MUTATION}]
jsdom = reference.run_jsdom(case, ROOT / 'build/jsdom', 2, 40)
chromium = reference.run_chromium(case, str(ROOT / 'build/reference'), 40)
for label, result in [('jsdom', jsdom), ('chromium', chromium)]:
    for item in case:
        answer = result[item['name']]
        print(label, item['name'], 'error:', answer.error)
        for key, value in answer.answers.items():
            print(' ', key, value)
        if answer.error or not answer.answers:
            sys.exit(1)
