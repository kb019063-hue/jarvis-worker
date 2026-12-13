// Phase 911: selections have direction independently of their ordered Range.
// The two references agree on base/extent, collapse, and addRange transitions;
// jsdom preserves direction through live Range edits, while Chromium resets it.
// Phase 1044 re-measured those edits against Chromium 158 and flipped this
// suite to them: a script edit of the held Range — setStart, setEnd, and the
// rest — leaves the selection forwards, where this suite used to pin jsdom's
// preserved backwards direction. insertNode, which moves the points only as a
// side effect, still leaves a backwards selection backwards (below).
TEST(backwards_selection_keeps_its_anchor) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><p id='p'>abcdef</p><p id='q'>ghijkl</p></body></html>");
    page.js.eval("var s = getSelection(); var a = document.getElementById('p').firstChild;"
                 "var b = document.getElementById('q').firstChild;");
    assert(page.js.eval("s.direction").to_string() == "none");
    page.js.eval("s.setBaseAndExtent(a, 1, a, 5)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "1:5:forward");
    page.js.eval("s.setBaseAndExtent(a, 5, a, 1)");
    assert(page.js.eval("s.anchorNode === a && s.focusNode === a").to_string() == "true");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "5:1:backward");
    assert(page.js.eval("var r = s.getRangeAt(0); r.startOffset + ':' + r.endOffset + ':' + s.toString()").to_string() == "1:5:bcde");
    page.js.eval("r.setStart(a, 2); r.setEnd(a, 4)");
    assert(page.js.eval("s.getRangeAt(0) === r").to_string() == "true");
    // Chromium resets the direction on a script edit of the held Range
    // (phase 1044): forwards now, where jsdom would keep it backwards.
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "2:4:forward");
    page.js.eval("r.collapse(true)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "2:2:none");
    page.js.eval("r.setEnd(a, 5)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "2:5:forward");
    page.js.eval("s.collapseToStart(); s.getRangeAt(0).setEnd(a, 4)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "2:4:forward");
    page.js.eval("s.setBaseAndExtent(b, 3, a, 2)");
    assert(page.js.eval("s.anchorNode === b && s.anchorOffset === 3 && s.focusNode === a && s.focusOffset === 2").to_string() == "true");
    assert(page.js.eval("s.getRangeAt(0).startContainer === a && s.getRangeAt(0).endContainer === b").to_string() == "true");
    assert(page.js.eval("(function(){try { s.setBaseAndExtent(a, 99, b, 2); } catch(e) { return e.name; }})()").to_string() == "IndexSizeError");
    assert(page.js.eval("s.anchorNode === b && s.focusNode === a && s.direction === 'backward'").to_string() == "true");
    page.js.eval("s.collapseToEnd(); s.getRangeAt(0).setStart(b, 1)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "1:3:forward");
    page.js.eval("s.removeAllRanges(); var n = document.createRange(); n.setStart(a, 1); n.setEnd(a, 4); s.addRange(n)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "1:4:forward");
    page.js.eval("s.setBaseAndExtent(a, 5, a, 1); s.addRange(n)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "5:1:backward");
    page.js.eval("s.selectAllChildren(document.getElementById('p'))");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "0:1:forward");
    page.js.eval("s.setBaseAndExtent(a, 5, a, 1); s.collapse(a, 2); s.getRangeAt(0).setEnd(a, 4)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "2:4:forward");
    page.js.eval("s.setBaseAndExtent(a, 5, a, 1); s.removeAllRanges(); s.addRange(n)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "1:4:forward");

    // DOM mutations move the live Range's points without swapping selection ends.
    TestPage changed;
    changed.load("<!doctype html><html><body><p id='p'>abcdef</p><p id='q'>ghijkl</p></body></html>");
    changed.js.eval("var s = getSelection(), p = document.getElementById('p'), q = document.getElementById('q');"
                    "var a = p.firstChild, b = q.firstChild; s.setBaseAndExtent(b, 4, a, 2); a.deleteData(0, 1)");
    assert(changed.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + (s.anchorNode === b) + ':' + (s.focusNode === a)").to_string() == "4:1:true:true");
    changed.js.eval("q.remove()");
    assert(changed.js.eval("s.anchorNode.nodeName + ':' + s.anchorOffset + ':' + (s.focusNode === a) + ':' + s.focusOffset").to_string() == "BODY:1:true:1");
}
