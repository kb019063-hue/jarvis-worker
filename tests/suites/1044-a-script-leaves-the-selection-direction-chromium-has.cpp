// Phase 1044: what a script leaves the selection reading, Chromium 158's
// way. Every expectation below was measured against Chromium 158 with
// tools/conformance/selection_mutation_probe.py (86 cases; the rows this
// suite pins all read engine == Chromium there):
//
//   A. A script edit of the Range a selection holds resets the direction
//      to forwards — setStart, setEnd (even a no-op), selectNode,
//      selectNodeContents — while insertNode, which only moves the points
//      as a side effect, leaves a two-ended selection's direction alone
//      (a1, a12, a13, a14, a15, a17, a30) and reads forwards on the
//      caret it turns into a one-character selection (a29). jsdom
//      preserves the direction instead, so those rows are reference
//      disagreements; Chromium is the oracle.
//   B. collapseToStart and collapseToEnd hand the selection a NEW Range:
//      getRangeAt(0) !== the one it held (both references agree — b1, b2).
//   C. A node outside the document's tree is ignored, and the offset is
//      looked at first: a bad offset throws IndexSizeError even on a
//      detached node, a good one leaves the selection alone (c1, c3, c9,
//      c12).
//   D. A shadow tree counts as being in the document's tree: same-tree
//      shadow selections are taken (d1, c18), a cross-tree extend
//      collapses onto the new focus with no direction (d9, d17), a
//      cross-tree setBaseAndExtent collapses onto the later end and keeps
//      the raw comparison as its direction (d16), and an offset past the
//      end of a shadow node throws like any other (d23).
//
// Chromium's `type` and `toString` on the cross-tree setBaseAndExtent
// read its internal spanning state (type="Range", the whole document's
// text); this suite pins the ends and the direction, which agree, and
// leaves those two to the phase's recorded gaps.
//
// The body this suite's nodes hang from is q.parentNode, not
// document.body: TestPage's own page is still in the document, and
// document.body answers with that one (empty) body.
TEST(a_script_leaves_the_selection_direction_chromium_has) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><p id='p'>abcdef</p><p id='q'>ghijkl</p><div id='host'></div></body></html>");
    page.js.eval("var s = getSelection(); var a = document.getElementById('p').firstChild;"
                 "var q = document.getElementById('q'); var bodyOfQ = q.parentNode;"
                 "var shadow = document.getElementById('host').attachShadow({mode:'open'});"
                 "var span = document.createElement('span'); span.textContent = 'inner';"
                 "shadow.appendChild(span); var inner = span.firstChild;");

    // A — a script edit of the held Range leaves it forwards.
    page.js.eval("s.setBaseAndExtent(a, 5, a, 1)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "5:1:backward");
    page.js.eval("var r = s.getRangeAt(0); r.setStart(a, 2)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "2:5:forward");
    page.js.eval("r.setEnd(a, 4)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "2:4:forward");
    page.js.eval("r.setEnd(a, 4)"); // a no-op edit resets just the same
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "2:4:forward");
    page.js.eval("r.selectNode(q)");
    assert(page.js.eval("s.anchorNode === bodyOfQ && s.anchorOffset === 1 &&"
                        " s.focusOffset === 2 && s.direction === 'forward'").to_string() == "true");
    page.js.eval("r.selectNodeContents(document.getElementById('p'))");
    assert(page.js.eval("s.anchorNode === document.getElementById('p') && s.anchorOffset === 0 &&"
                        " s.focusOffset === 1 && s.direction === 'forward'").to_string() == "true");

    // B — collapseToStart and collapseToEnd hand back a NEW Range.
    page.js.eval("s.setBaseAndExtent(a, 5, a, 1); var held = s.getRangeAt(0); s.collapseToStart()");
    assert(page.js.eval("s.getRangeAt(0) === held").to_string() == "false");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "1:1:none");
    page.js.eval("s.setBaseAndExtent(a, 1, a, 5); held = s.getRangeAt(0); s.collapseToEnd()");
    assert(page.js.eval("s.getRangeAt(0) === held").to_string() == "false");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "5:5:none");

    // C — a node outside the document's tree is ignored, after the offset
    // has been checked.
    page.js.eval("var disc = document.createElement('p');"
                 "var dt = document.createTextNode('xy'); disc.appendChild(dt);"
                 "s.setBaseAndExtent(a, 1, a, 4)");
    page.js.eval("s.setBaseAndExtent(dt, 0, a, 2)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "1:4:forward");
    page.js.eval("s.collapse(dt, 0)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "1:4:forward");
    page.js.eval("s.selectAllChildren(disc)");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "1:4:forward");
    assert(page.js.eval("(function(){try { s.collapse(dt, 99); } catch(e) { return e.name; }})()")
               .to_string() == "IndexSizeError");
    assert(page.js.eval("s.anchorOffset + ':' + s.focusOffset + ':' + s.direction").to_string() == "1:4:forward");

    // D — a shadow tree counts as being in the document's tree.
    page.js.eval("s.setBaseAndExtent(inner, 0, inner, 3)");
    assert(page.js.eval("s.rangeCount === 1 && s.anchorNode === inner && s.anchorOffset === 0 &&"
                        " s.focusOffset === 3 && s.direction === 'forward'").to_string() == "true");
    page.js.eval("s.selectAllChildren(span)");
    assert(page.js.eval("s.anchorNode === span && s.anchorOffset === 0 && s.focusOffset === 1 &&"
                        " s.direction === 'forward'").to_string() == "true");
    // A cross-tree extend collapses onto the new focus, directionless.
    page.js.eval("s.setBaseAndExtent(a, 1, a, 4); s.extend(inner, 2)");
    assert(page.js.eval("s.type === 'Caret' && s.anchorNode === inner && s.anchorOffset === 2 &&"
                        " s.focusNode === inner && s.focusOffset === 2 && s.direction === 'none'").to_string() == "true");
    page.js.eval("s.setBaseAndExtent(inner, 0, inner, 3); s.extend(a, 2)");
    assert(page.js.eval("s.anchorNode === a && s.anchorOffset === 2 && s.focusNode === a &&"
                        " s.focusOffset === 2 && s.direction === 'none'").to_string() == "true");
    // A cross-tree setBaseAndExtent collapses onto the later end and keeps
    // the raw comparison as its direction (forward: base a@1 is before
    // inner@2 in composed order).
    page.js.eval("s.setBaseAndExtent(a, 1, inner, 2)");
    assert(page.js.eval("s.isCollapsed && s.anchorNode === inner && s.anchorOffset === 2 &&"
                        " s.focusNode === inner && s.focusOffset === 2 && s.direction === 'forward'").to_string() == "true");
    // An offset past the end of a shadow node throws, like any other.
    assert(page.js.eval("(function(){try { s.extend(inner, 99); } catch(e) { return e.name; }})()")
               .to_string() == "IndexSizeError");

    // insertNode moves the points as a side effect and leaves the
    // direction alone: the selection stays backwards (a17). It splits a,
    // so it runs last — after it, `a` holds only the first half.
    page.js.eval("s.setBaseAndExtent(a, 5, a, 1);"
                 "var inserted = document.createElement('span');"
                 "s.getRangeAt(0).insertNode(inserted)");
    assert(page.js.eval("s.anchorNode.nodeName === '#text' && s.anchorOffset === 4 &&"
                        " s.focusNode === a && s.focusOffset === 1 && s.direction === 'backward'").to_string() == "true");

    // insertNode on a CARET makes a selection of one character and reads
    // forwards (a29) — the line this phase was sent back for: the ends
    // were right and only the direction was left at `none`. It needs a
    // fresh tree because it splits the text it runs on.
    TestPage caretPage;
    caretPage.load("<!doctype html><html><body><p id='p'>abcdef</p><p id='q'>ghijkl</p></body></html>");
    caretPage.js.eval("var s = getSelection(); var a = document.getElementById('p').firstChild;"
                      "s.collapse(a, 2);"
                      "s.getRangeAt(0).insertNode(document.createTextNode('X'))");
    assert(caretPage.js.eval("s.type === 'Range' && s.isCollapsed === false && s.anchorNode === a &&"
                             " s.anchorOffset === 2 && s.focusNode === document.getElementById('p') &&"
                             " s.focusOffset === 2 && s.direction === 'forward'").to_string() == "true");

    // A range the tree moves into a caret has no direction left (a25).
    TestPage changed;
    changed.load("<!doctype html><html><body><p id='p'>abcdef</p><p id='q'>ghijkl</p></body></html>");
    changed.js.eval("var s = getSelection(); var a = document.getElementById('p').firstChild;"
                    "s.setBaseAndExtent(a, 5, a, 1); a.deleteData(0, 6)");
    assert(changed.js.eval("s.anchorNode === a && s.anchorOffset === 0 && s.focusOffset === 0 &&"
                           " s.direction === 'none'").to_string() == "true");
}
