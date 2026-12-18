// Phase 1081: Selection.prototype.modify over right-to-left paragraphs,
// RTL-script runs, and mixed-direction lines — the two gap families Phase
// 1064's finding left open on row 935, measured against Chromium 158
// (535 rows across four probe pages, 0 differences).
//
// What the suite pins:
//   A. left and right split by granularity in a right-to-left paragraph
//      (Chromium 158, selection_modifier.cc): character, word and
//      lineboundary mirror by the focus paragraph's direction (right steps
//      backward, left steps forward), while sentence, line, paragraph,
//      sentenceboundary, paragraphboundary and documentboundary take right
//      as forward and left as backward regardless of direction — for both
//      move and extend.
//   B. Lines that apply_bidi_to_line rewrote into visual order carry each
//      piece's source slice on LineBox::sources, so word, sentence,
//      sentenceboundary, line, lineboundary, paragraph and
//      paragraphboundary all move over Hebrew text (in dir="rtl" and in a
//      left-to-right paragraph alike). Uncased alphabetic scripts and
//      decimal digits join into one word run ("אבג123דהו" and inline
//      <span>אבג</span><b>abc</b><span>דהו</span> are each one word), and
//      character crosses an inline sibling seam without stalling at the
//      shared boundary.
//   C. caret_x on a rewritten line reads the piece's visual x (measuring
//      the logical tail on an odd-level piece), line_edge picks the
//      logical first or last boundary rather than the visual array ends,
//      lineboundary keeps raw text@0 like paragraphboundary, a forward
//      paragraph step on the last segment lands on the segment's end, and
//      a column outside a line's inline span clamps to the logical edge on
//      that side (q1/q7 -> q4@11 on a right-aligned mixed-RTL line, and
//      past the right of a mixed-LTR line onto its logical end).
TEST(selection_modify_moves_over_rtl_runs_and_bidi_lines) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load("<!doctype html><html><head><meta charset=\"utf-8\">"
              "<style>html,body{margin:0;width:800px;font:16px/20px monospace}p{margin:0}</style></head><body>"
              "<p id=\"q1\">one two three. Four five</p>"
              "<p id=\"q4\" dir=\"rtl\">\u05d0\u05d1\u05d2 \u05d3\u05d4\u05d5 abc</p>"
              "<p id=\"q7\">\u05d0\u05d1\u05d2 \u05d3\u05d4\u05d5</p>"
              "</body></html>");
    page.js.eval(R"JS(
        var s = getSelection();
        var N = [];
        ['q1', 'q4', 'q7'].forEach(function (id) {
            var el = document.getElementById(id);
            N.push([el.firstChild, id]);
        });
        function node(id) { return document.getElementById(id).firstChild; }
        function pt(n, off) {
            if (!n) return 'null@' + off;
            for (var k = 0; k < N.length; k++) if (N[k][0] === n) return N[k][1] + '@' + off;
            return (n.id || n.nodeName || '?') + ':' + off;
        }
        function mv(id, off, dir, gran) {
            s.collapse(node(id), off);
            s.modify('move', dir, gran);
            return pt(s.anchorNode, s.anchorOffset) + ' ' + pt(s.focusNode, s.focusOffset) +
                   ' ' + s.direction + ' ' + s.type;
        }
        function ex(id, off, dir, gran) {
            s.collapse(node(id), off);
            s.modify('extend', dir, gran);
            return pt(s.anchorNode, s.anchorOffset) + ' ' + pt(s.focusNode, s.focusOffset) +
                   ' ' + s.direction + ' ' + s.type;
        }
    )JS");

    // A — In dir="rtl" (q4: "אבג דהו abc", length 11), character, word and
    // lineboundary mirror: right is backward, left is forward.
    assert(page.js.eval("mv('q4', 2, 'right', 'character')").to_string() == "q4@1 q4@1 none Caret");
    assert(page.js.eval("mv('q4', 2, 'left', 'character')").to_string() == "q4@3 q4@3 none Caret");
    assert(page.js.eval("mv('q4', 0, 'right', 'character')").to_string() == "q1@24 q1@24 none Caret");
    assert(page.js.eval("mv('q4', 10, 'left', 'character')").to_string() == "q4@11 q4@11 none Caret");

    assert(page.js.eval("mv('q4', 2, 'right', 'word')").to_string() == "q4@0 q4@0 none Caret");
    assert(page.js.eval("mv('q4', 5, 'right', 'word')").to_string() == "q4@4 q4@4 none Caret");
    assert(page.js.eval("mv('q4', 8, 'right', 'word')").to_string() == "q4@4 q4@4 none Caret");
    assert(page.js.eval("mv('q4', 10, 'right', 'word')").to_string() == "q4@8 q4@8 none Caret");
    assert(page.js.eval("mv('q4', 0, 'right', 'word')").to_string() == "q1@24 q1@24 none Caret");
    assert(page.js.eval("mv('q4', 0, 'left', 'word')").to_string() == "q4@3 q4@3 none Caret");
    assert(page.js.eval("mv('q4', 2, 'left', 'word')").to_string() == "q4@3 q4@3 none Caret");
    assert(page.js.eval("mv('q4', 5, 'left', 'word')").to_string() == "q4@7 q4@7 none Caret");
    assert(page.js.eval("mv('q4', 8, 'left', 'word')").to_string() == "q4@11 q4@11 none Caret");

    assert(page.js.eval("mv('q4', 2, 'right', 'lineboundary')").to_string() == "q4@0 q4@0 none Caret");
    assert(page.js.eval("mv('q4', 8, 'right', 'lineboundary')").to_string() == "q4@0 q4@0 none Caret");
    assert(page.js.eval("mv('q4', 0, 'left', 'lineboundary')").to_string() == "q4@11 q4@11 none Caret");
    assert(page.js.eval("mv('q4', 8, 'left', 'lineboundary')").to_string() == "q4@11 q4@11 none Caret");

    // The other six granularities do NOT mirror in dir="rtl": right is
    // forward and left is backward.
    assert(page.js.eval("mv('q4', 2, 'right', 'sentence')").to_string() == "q4@11 q4@11 none Caret");
    assert(page.js.eval("mv('q4', 8, 'right', 'sentence')").to_string() == "q4@11 q4@11 none Caret");
    assert(page.js.eval("mv('q4', 2, 'left', 'sentence')").to_string() == "q4@0 q4@0 none Caret");
    assert(page.js.eval("mv('q4', 0, 'left', 'sentence')").to_string() == "q1@15 q1@15 none Caret");

    assert(page.js.eval("mv('q4', 2, 'right', 'sentenceboundary')").to_string() == "q4@11 q4@11 none Caret");
    assert(page.js.eval("mv('q4', 2, 'left', 'sentenceboundary')").to_string() == "q4@0 q4@0 none Caret");
    assert(page.js.eval("mv('q4', 0, 'left', 'sentenceboundary')").to_string() == "q4@0 q4@0 none Caret");

    assert(page.js.eval("mv('q4', 2, 'right', 'paragraphboundary')").to_string() == "q4@11 q4@11 none Caret");
    assert(page.js.eval("mv('q4', 8, 'right', 'paragraphboundary')").to_string() == "q4@11 q4@11 none Caret");
    assert(page.js.eval("mv('q4', 2, 'left', 'paragraphboundary')").to_string() == "q4@0 q4@0 none Caret");
    assert(page.js.eval("mv('q4', 0, 'left', 'paragraphboundary')").to_string() == "q4@0 q4@0 none Caret");

    assert(page.js.eval("mv('q4', 2, 'right', 'line')").to_string() == "q7@7 q7@7 none Caret");
    assert(page.js.eval("mv('q4', 2, 'left', 'line')").to_string() == "q1@24 q1@24 none Caret");
    assert(page.js.eval("mv('q4', 2, 'right', 'paragraph')").to_string() == "q7@7 q7@7 none Caret");
    assert(page.js.eval("mv('q4', 2, 'left', 'paragraph')").to_string() == "q1@24 q1@24 none Caret");

    assert(page.js.eval("mv('q4', 5, 'right', 'documentboundary')").to_string() == "q7@7 q7@7 none Caret");
    assert(page.js.eval("mv('q4', 5, 'left', 'documentboundary')").to_string() == "q1@0 q1@0 none Caret");

    // Extend on q4: mirrored granularities flip backward on right, the
    // unmirrored six extend forward on right, and lineboundary keeps text@0.
    assert(page.js.eval("ex('q4', 2, 'right', 'word')").to_string() == "q4@2 q4@0 backward Range");
    assert(page.js.eval("ex('q4', 2, 'left', 'word')").to_string() == "q4@2 q4@3 forward Range");
    assert(page.js.eval("ex('q4', 0, 'right', 'word')").to_string() == "q4:0 q1@24 backward Range");
    assert(page.js.eval("ex('q4', 5, 'right', 'lineboundary')").to_string() == "q4@5 q4@0 backward Range");
    assert(page.js.eval("ex('q4', 0, 'right', 'lineboundary')").to_string() == "q4@0 q4@0 none Caret");
    assert(page.js.eval("ex('q4', 5, 'left', 'lineboundary')").to_string() == "q4@5 q4@11 forward Range");
    assert(page.js.eval("ex('q4', 2, 'right', 'sentence')").to_string() == "q4@2 q4@11 forward Range");
    assert(page.js.eval("ex('q4', 2, 'left', 'sentence')").to_string() == "q4@2 q4@0 backward Range");
    assert(page.js.eval("ex('q4', 2, 'right', 'paragraphboundary')").to_string() == "q4@2 q4@11 forward Range");
    assert(page.js.eval("ex('q4', 2, 'left', 'paragraphboundary')").to_string() == "q4@2 q4@0 backward Range");

    // B — Hebrew in a left-to-right paragraph (q7: "אבג דהו", length 7):
    // right is forward, every granularity moves over the rewritten line,
    // and line/paragraph left from q7 clamps onto q4's logical end (q4@11),
    // not the visually leftmost boundary (q4@8). Also paragraph forward on
    // the last segment stops at its own end (q7@7).
    assert(page.js.eval("mv('q7', 0, 'right', 'word')").to_string() == "q7@3 q7@3 none Caret");
    assert(page.js.eval("mv('q7', 2, 'right', 'word')").to_string() == "q7@3 q7@3 none Caret");
    assert(page.js.eval("mv('q7', 5, 'right', 'word')").to_string() == "q7@7 q7@7 none Caret");
    assert(page.js.eval("mv('q7', 5, 'left', 'word')").to_string() == "q7@4 q7@4 none Caret");
    assert(page.js.eval("mv('q7', 2, 'left', 'word')").to_string() == "q7@0 q7@0 none Caret");
    assert(page.js.eval("mv('q7', 0, 'left', 'word')").to_string() == "q4@11 q4@11 none Caret");
    assert(page.js.eval("mv('q7', 2, 'right', 'sentence')").to_string() == "q7@7 q7@7 none Caret");
    assert(page.js.eval("mv('q7', 2, 'left', 'sentence')").to_string() == "q7@0 q7@0 none Caret");
    assert(page.js.eval("mv('q7', 0, 'left', 'sentence')").to_string() == "q4@0 q4@0 none Caret");
    assert(page.js.eval("mv('q7', 2, 'right', 'lineboundary')").to_string() == "q7@7 q7@7 none Caret");
    assert(page.js.eval("mv('q7', 2, 'left', 'lineboundary')").to_string() == "q7@0 q7@0 none Caret");
    assert(page.js.eval("mv('q7', 2, 'right', 'paragraphboundary')").to_string() == "q7@7 q7@7 none Caret");
    assert(page.js.eval("mv('q7', 2, 'left', 'paragraphboundary')").to_string() == "q7@0 q7@0 none Caret");
    assert(page.js.eval("mv('q7', 2, 'right', 'line')").to_string() == "q7@7 q7@7 none Caret");
    assert(page.js.eval("mv('q7', 2, 'left', 'line')").to_string() == "q4@11 q4@11 none Caret");
    assert(page.js.eval("mv('q7', 2, 'right', 'paragraph')").to_string() == "q7@7 q7@7 none Caret");
    assert(page.js.eval("mv('q7', 2, 'left', 'paragraph')").to_string() == "q4@11 q4@11 none Caret");
    assert(page.js.eval("mv('q1', 2, 'right', 'line')").to_string() == "q4@11 q4@11 none Caret");
    assert(page.js.eval("mv('q1', 2, 'right', 'paragraph')").to_string() == "q4@11 q4@11 none Caret");

    // Split-fragment mixed-bidi words, inline-sibling seams, multi-line RTL
    // (<br>), and out-of-span clamping past a mixed-LTR line's right edge.
    TestPage page2(TestPage::WithUrl{});
    page2.load("<!doctype html><html><head><meta charset=\"utf-8\">"
               "<style>html,body{margin:0;width:240px;font:16px/20px monospace}p{margin:0}</style></head><body>"
               "<p id=\"s1\" dir=\"rtl\">\u05d0\u05d1\u05d2123\u05d3\u05d4\u05d5</p>"
               "<p id=\"s2\">\u05d0\u05d1\u05d2123\u05d3\u05d4\u05d5</p>"
               "<p id=\"s3\" dir=\"rtl\"><span id=\"a\">\u05d0\u05d1\u05d2</span><b id=\"b\">abc</b><span id=\"c\">\u05d3\u05d4\u05d5</span></p>"
               "<p id=\"brp\" dir=\"rtl\">\u05d0\u05d1\u05d2 \u05d3\u05d4\u05d5 \u05d6\u05d7\u05d8<br>\u05d0\u05d1\u05d2 \u05d3\u05d4\u05d5 \u05d6\u05d7\u05d8</p>"
               "<p id=\"mltr\">abc \u05d0\u05d1\u05d2 \u05d3\u05d4\u05d5</p>"
               "<p id=\"wide\">01234567890123456789012</p>"
               "</body></html>");
    page2.js.eval(R"JS(
        var s = getSelection();
        var M = [];
        ['s1', 's2', 'a', 'b', 'c', 'mltr', 'wide'].forEach(function (id) {
            M.push([document.getElementById(id).firstChild, id]);
        });
        var brp = document.getElementById('brp');
        M.push([brp.childNodes[0], 'br0']);
        M.push([brp.childNodes[2], 'br2']);
        function nd(name) {
            for (var i = 0; i < M.length; i++) if (M[i][1] === name) return M[i][0];
            return null;
        }
        function pt(n, o) {
            if (!n) return 'null';
            for (var i = 0; i < M.length; i++) if (M[i][0] === n) return M[i][1] + '@' + o;
            return (n.id || n.nodeName) + ':' + o;
        }
        function run(name, off, type, dir, gran) {
            s.collapse(nd(name), off);
            s.modify(type, dir, gran);
            return pt(s.anchorNode, s.anchorOffset) + ' ' + pt(s.focusNode, s.focusOffset) + ' ' + s.direction;
        }
    )JS");

    // One source fragment split into three bidi runs ("אבג" | "123" | "דהו")
    // stays one word in both paragraph directions.
    assert(page2.js.eval("run('s1', 4, 'move', 'right', 'word')").to_string() == "s1@0 s1@0 none");
    assert(page2.js.eval("run('s1', 4, 'move', 'left', 'word')").to_string() == "s1@9 s1@9 none");
    assert(page2.js.eval("run('s2', 4, 'move', 'right', 'word')").to_string() == "s2@9 s2@9 none");
    assert(page2.js.eval("run('s2', 4, 'move', 'left', 'word')").to_string() == "s2@0 s2@0 none");

    // Composed inline siblings in dir="rtl": one word across <span>/<b>/<span>,
    // character steps across the shared boundaries without stalling, and
    // lineboundary lands on a@0 / c@3.
    assert(page2.js.eval("run('a', 1, 'move', 'left', 'word')").to_string() == "c@3 c@3 none");
    assert(page2.js.eval("run('c', 1, 'move', 'right', 'word')").to_string() == "a@0 a@0 none");
    assert(page2.js.eval("run('a', 3, 'move', 'left', 'character')").to_string() == "b@1 b@1 none");
    assert(page2.js.eval("run('b', 0, 'move', 'right', 'character')").to_string() == "a@2 a@2 none");
    assert(page2.js.eval("run('c', 0, 'move', 'right', 'character')").to_string() == "b@2 b@2 none");
    assert(page2.js.eval("run('b', 1, 'move', 'right', 'lineboundary')").to_string() == "a@0 a@0 none");
    assert(page2.js.eval("run('b', 1, 'move', 'left', 'lineboundary')").to_string() == "c@3 c@3 none");

    // C — Multi-line RTL (<br>): caret_x reads the visual x from right to
    // left, so line forward/backward preserves the offset on matching lines.
    assert(page2.js.eval("run('br0', 0, 'move', 'forward', 'line')").to_string() == "br2@0 br2@0 none");
    assert(page2.js.eval("run('br0', 2, 'move', 'forward', 'line')").to_string() == "br2@2 br2@2 none");
    assert(page2.js.eval("run('br0', 5, 'move', 'forward', 'line')").to_string() == "br2@5 br2@5 none");
    assert(page2.js.eval("run('br0', 11, 'move', 'forward', 'line')").to_string() == "br2@11 br2@11 none");
    assert(page2.js.eval("run('br2', 0, 'move', 'backward', 'line')").to_string() == "br0@0 br0@0 none");
    assert(page2.js.eval("run('br2', 5, 'move', 'backward', 'line')").to_string() == "br0@5 br0@5 none");
    assert(page2.js.eval("run('br2', 11, 'move', 'backward', 'line')").to_string() == "br0@11 br0@11 none");

    // Column past the right edge of a mixed-LTR line ("abc אבג דהו") clamps
    // to its logical end (mltr@11), not the visual-rightmost glyph (mltr@4).
    assert(page2.js.eval("run('wide', 20, 'move', 'backward', 'line')").to_string() == "mltr@11 mltr@11 none");
    assert(page2.js.eval("run('wide', 0, 'move', 'backward', 'line')").to_string() == "mltr@0 mltr@0 none");

    // D — Fragment-seam endpoints on non-rewritten lines and base-direction
    // line-edge caret placement on RTL lines with Latin text (smod2's
    // wrapping LTR w1 -> wrapping dir="rtl" w2 and r1 -> r2).
    TestPage page3(TestPage::WithUrl{});
    page3.load("<!doctype html><html><head><meta charset=\"utf-8\">"
               "<style>html,body{margin:0}</style></head><body>"
               "<div style=\"font:16px/20px monospace;width:300px\">"
               "<p id=\"r1\" dir=\"rtl\">abc def ghi</p>"
               "<p id=\"r2\" dir=\"rtl\">\u05d0\u05d1\u05d2 \u05d3\u05d4\u05d5 abc \u05d6\u05d7\u05d8</p>"
               "<p id=\"w1\">a line that wraps at the edge of this narrow box and goes on to a third line of words here</p>"
               "<p id=\"w2\" dir=\"rtl\">a right to left line that wraps at the edge of this narrow box and goes on further</p>"
               "</div></body></html>");
    page3.js.eval(R"JS(
        var s = getSelection();
        var P = [];
        ['r1', 'r2', 'w1', 'w2'].forEach(function (id) {
            P.push([document.getElementById(id).firstChild, id]);
        });
        function nd(id) { return document.getElementById(id).firstChild; }
        function pt(n, o) {
            if (!n) return 'null';
            for (var i = 0; i < P.length; i++) if (P[i][0] === n) return P[i][1] + '@' + o;
            return (n.id || n.nodeName) + ':' + o;
        }
        function step(id, off, type, dir, gran) {
            s.collapse(nd(id), off);
            s.modify(type, dir, gran);
            return pt(s.anchorNode, s.anchorOffset) + ' ' + pt(s.focusNode, s.focusOffset) + ' ' + s.direction;
        }
    )JS");

    assert(page3.js.eval("step('w1', 40, 'move', 'forward', 'paragraph')").to_string() == "w2@10 w2@10 none");
    assert(page3.js.eval("step('w1', 40, 'move', 'right', 'paragraph')").to_string() == "w2@10 w2@10 none");
    assert(page3.js.eval("step('w1', 0, 'move', 'forward', 'paragraph')").to_string() == "w2@31 w2@31 none");
    assert(page3.js.eval("step('w1', 30, 'move', 'forward', 'paragraph')").to_string() == "w2@31 w2@31 none");
    assert(page3.js.eval("step('w1', 15, 'move', 'forward', 'paragraph')").to_string() == "w2@15 w2@15 none");
    assert(page3.js.eval("step('w1', 21, 'move', 'forward', 'paragraph')").to_string() == "w2@21 w2@21 none");
    assert(page3.js.eval("step('w1', 45, 'move', 'forward', 'paragraph')").to_string() == "w2@15 w2@15 none");
    assert(page3.js.eval("step('w1', 51, 'move', 'forward', 'paragraph')").to_string() == "w2@21 w2@21 none");
    assert(page3.js.eval("step('w1', 63, 'move', 'forward', 'paragraph')").to_string() == "w2@2 w2@2 none");
    assert(page3.js.eval("step('w1', 69, 'move', 'forward', 'paragraph')").to_string() == "w2@8 w2@8 none");
    assert(page3.js.eval("step('w1', 72, 'move', 'forward', 'paragraph')").to_string() == "w2@11 w2@11 none");
    assert(page3.js.eval("step('w1', 81, 'move', 'forward', 'paragraph')").to_string() == "w2@20 w2@20 none");
    assert(page3.js.eval("step('w1', 87, 'move', 'forward', 'paragraph')").to_string() == "w2@26 w2@26 none");
    assert(page3.js.eval("step('w2', 0, 'move', 'backward', 'paragraph')").to_string() == "w1@90 w1@90 none");
    assert(page3.js.eval("step('w2', 31, 'move', 'backward', 'paragraph')").to_string() == "w1@61 w1@61 none");
    assert(page3.js.eval("step('w2', 0, 'move', 'forward', 'line')").to_string() == "w2@32 w2@32 none");
    assert(page3.js.eval("step('r1', 0, 'move', 'forward', 'paragraph')").to_string() == "r2@0 r2@0 none");
    assert(page3.js.eval("step('r1', 0, 'extend', 'forward', 'paragraph')").to_string() == "r1@0 r2:0 forward");

    // E — Preserved newlines in <pre> (RTL and LTR) and same-block <br>
    // segment crossings (smod3's pre1 at offset 7 before '\n').
    TestPage page4(TestPage::WithUrl{});
    page4.load("<!doctype html><html><head><meta charset=\"utf-8\">"
               "<style>html,body{margin:0}</style></head><body>"
               "<div style=\"font:16px/20px monospace;width:300px\">"
               "<pre dir=\"rtl\" id=\"pre1\">\u05d0\u05d1\u05d2 \u05d3\u05d4\u05d5\n\u05d6\u05d7\u05d8 abc</pre>"
               "<pre id=\"pr1\">first line\nsecond line\nthird</pre>"
               "<p id=\"brs\" dir=\"rtl\">\u05d0\u05d1\u05d2<br>\u05d3\u05d4\u05d5</p>"
               "</div></body></html>");
    page4.js.eval(R"JS(
        var s = getSelection();
        var P = [
            [document.getElementById('pre1').firstChild, 'pre1'],
            [document.getElementById('pr1').firstChild, 'pr1'],
            [document.getElementById('brs').childNodes[0], 'brs0'],
            [document.getElementById('brs').childNodes[2], 'brs2'],
        ];
        function nd(k) {
            for (var i = 0; i < P.length; i++) if (P[i][1] === k) return P[i][0];
            return null;
        }
        function pt(n, o) {
            if (!n) return 'null';
            for (var i = 0; i < P.length; i++) if (P[i][0] === n) return P[i][1] + '@' + o;
            return (n.id || n.nodeName) + ':' + o;
        }
        function step(k, off, type, dir, gran) {
            s.collapse(nd(k), off);
            s.modify(type, dir, gran);
            return pt(s.anchorNode, s.anchorOffset) + ' ' + pt(s.focusNode, s.focusOffset) + ' ' + s.direction;
        }
    )JS");

    assert(page4.js.eval("step('pre1', 7, 'move', 'forward', 'lineboundary')").to_string() == "pre1@7 pre1@7 none");
    assert(page4.js.eval("step('pre1', 7, 'move', 'forward', 'paragraphboundary')").to_string() == "pre1@7 pre1@7 none");
    assert(page4.js.eval("step('pre1', 7, 'move', 'left', 'lineboundary')").to_string() == "pre1@7 pre1@7 none");
    assert(page4.js.eval("step('pre1', 7, 'move', 'right', 'paragraphboundary')").to_string() == "pre1@7 pre1@7 none");
    assert(page4.js.eval("step('pre1', 7, 'extend', 'forward', 'lineboundary')").to_string() == "pre1@7 pre1@7 none");
    assert(page4.js.eval("step('pre1', 7, 'extend', 'forward', 'paragraphboundary')").to_string() == "pre1@7 pre1@7 none");
    assert(page4.js.eval("step('pre1', 7, 'extend', 'left', 'lineboundary')").to_string() == "pre1@7 pre1@7 none");
    assert(page4.js.eval("step('pre1', 7, 'extend', 'right', 'paragraphboundary')").to_string() == "pre1@7 pre1@7 none");
    assert(page4.js.eval("step('pre1', 7, 'move', 'backward', 'lineboundary')").to_string() == "pre1@0 pre1@0 none");
    assert(page4.js.eval("step('pre1', 7, 'move', 'backward', 'paragraphboundary')").to_string() == "pre1@0 pre1@0 none");
    assert(page4.js.eval("step('pre1', 7, 'move', 'forward', 'character')").to_string() == "pre1@8 pre1@8 none");
    assert(page4.js.eval("step('pre1', 7, 'move', 'forward', 'word')").to_string() == "pre1@8 pre1@8 none");
    assert(page4.js.eval("step('pre1', 7, 'move', 'forward', 'sentence')").to_string() == "pre1@8 pre1@8 none");
    assert(page4.js.eval("step('pre1', 7, 'move', 'forward', 'sentenceboundary')").to_string() == "pre1@8 pre1@8 none");
    assert(page4.js.eval("step('pr1', 10, 'move', 'forward', 'lineboundary')").to_string() == "pr1@10 pr1@10 none");
    assert(page4.js.eval("step('pr1', 10, 'move', 'forward', 'paragraphboundary')").to_string() == "pr1@10 pr1@10 none");
    assert(page4.js.eval("step('pr1', 10, 'move', 'forward', 'paragraph')").to_string() == "pr1@21 pr1@21 none");
    assert(page4.js.eval("step('brs0', 3, 'move', 'forward', 'word')").to_string() == "brs2@0 brs2@0 none");
    assert(page4.js.eval("step('brs0', 1, 'extend', 'left', 'word'); s.modify('extend', 'left', 'word');"
                         " pt(s.anchorNode, s.anchorOffset) + ' ' + pt(s.focusNode, s.focusOffset)").to_string() ==
           "brs0@1 brs:2");

    // F — Preserved-newline sentenceboundary backward, anonymous-block
    // character backward, backward line-extend at line start and inline
    // seams, pre-line intra-line collapsed space, and <br> element carets
    // (smod4).
    TestPage page5(TestPage::WithUrl{});
    page5.load("<!doctype html><html><head><meta charset=\"utf-8\">"
               "<style>html,body{margin:0}</style></head><body>"
               "<div style=\"font:16px/20px monospace;width:300px\">"
               "<pre id=\"p1\">abc def\nghi jkl\nmno</pre>"
               "<p id=\"w2\" style=\"white-space:pre-line\">abc   def\n  ghi  </p>"
               "<p id=\"s1\">abc <span id=\"s1s\" style=\"white-space:pre\">def\nghi</span> jkl</p>"
               "<pre id=\"r1\" dir=\"rtl\">\u05d0\u05d1\u05d2 abc\n\u05d3\u05d4\u05d5 123\n\u05d6\u05d7\u05d8</pre>"
               "<div id=\"d1\">before<div id=\"d1i\">inner block</div>after</div>"
               "<p id=\"b1\">abc<br>def<br><br>ghi</p>"
               "</div></body></html>");
    page5.js.eval(R"JS(
        var s = getSelection();
        var P = [
            [document.getElementById('p1').firstChild, 'p1'],
            [document.getElementById('w2').firstChild, 'w2'],
            [document.getElementById('s1').childNodes[0], 's1a'],
            [document.getElementById('s1s').firstChild, 's1s'],
            [document.getElementById('s1').childNodes[2], 's1b'],
            [document.getElementById('r1').firstChild, 'r1'],
            [document.getElementById('d1').childNodes[0], 'd1a'],
            [document.getElementById('d1i').firstChild, 'd1i'],
            [document.getElementById('d1').childNodes[2], 'd1b'],
            [document.getElementById('b1'), 'b1el'],
            [document.getElementById('b1').childNodes[0], 'b1_0'],
            [document.getElementById('b1').childNodes[2], 'b1_2'],
            [document.getElementById('b1').childNodes[5], 'b1_5'],
        ];
        function nd(k) {
            for (var i = 0; i < P.length; i++) if (P[i][1] === k) return P[i][0];
            return null;
        }
        function pt(n, o) {
            if (!n) return 'null';
            for (var i = 0; i < P.length; i++) if (P[i][0] === n) return P[i][1] + '@' + o;
            return (n.id || n.nodeName) + ':' + o;
        }
        function step(k, off, type, dir, gran) {
            s.collapse(nd(k), off);
            s.modify(type, dir, gran);
            return pt(s.anchorNode, s.anchorOffset) + ' ' + pt(s.focusNode, s.focusOffset) + ' ' + s.direction;
        }
    )JS");

    // 1. sentenceboundary backward steps across intra-block '\n' and '<br>',
    //    clamping only at block boundaries.
    assert(page5.js.eval("step('p1', 8, 'move', 'backward', 'sentenceboundary')").to_string() == "p1@0 p1@0 none");
    assert(page5.js.eval("step('p1', 8, 'move', 'left', 'sentenceboundary')").to_string() == "p1@0 p1@0 none");
    assert(page5.js.eval("step('p1', 8, 'extend', 'backward', 'sentenceboundary')").to_string() == "p1@8 p1@0 backward");
    assert(page5.js.eval("step('p1', 16, 'move', 'backward', 'sentenceboundary')").to_string() == "p1@8 p1@8 none");
    assert(page5.js.eval("step('w2', 12, 'move', 'backward', 'sentenceboundary')").to_string() == "w2@0 w2@0 none");
    assert(page5.js.eval("step('w2', 0, 'move', 'backward', 'sentenceboundary')").to_string() == "w2@0 w2@0 none");
    assert(page5.js.eval("step('s1s', 4, 'move', 'backward', 'sentenceboundary')").to_string() == "s1a@0 s1a@0 none");
    assert(page5.js.eval("step('s1s', 4, 'extend', 'backward', 'sentenceboundary')").to_string() == "s1s@4 s1a@0 backward");
    assert(page5.js.eval("step('b1_2', 0, 'move', 'backward', 'sentenceboundary')").to_string() == "b1_0@0 b1_0@0 none");

    // 2. character backward from anonymous-block text lands on the previous
    //    block's end without joining across block boundaries in present().
    assert(page5.js.eval("step('d1a', 0, 'move', 'backward', 'character')").to_string() == "r1@19 r1@19 none");
    assert(page5.js.eval("step('d1a', 0, 'move', 'left', 'character')").to_string() == "r1@19 r1@19 none");
    assert(page5.js.eval("step('d1b', 0, 'move', 'backward', 'character')").to_string() == "d1i@11 d1i@11 none");
    assert(page5.js.eval("step('d1b', 0, 'move', 'left', 'character')").to_string() == "d1i@11 d1i@11 none");
    assert(page5.js.eval("step('d1i', 11, 'move', 'forward', 'character')").to_string() == "d1b@0 d1b@0 none");

    // 3. backward line-extend keeps text@0 when target is the range start,
    //    and hits s1s@0 on extend while canonicalizing move onto s1a@4.
    assert(page5.js.eval("step('p1', 8, 'extend', 'backward', 'line')").to_string() == "p1@8 p1@0 backward");
    assert(page5.js.eval("step('p1', 8, 'extend', 'left', 'line')").to_string() == "p1@8 p1@0 backward");
    assert(page5.js.eval("step('s1b', 1, 'extend', 'backward', 'line')").to_string() == "s1b@1 s1s@0 backward");
    assert(page5.js.eval("step('s1b', 1, 'move', 'backward', 'line')").to_string() == "s1a@4 s1a@4 none");

    // 4. intra-line collapsed space in white-space:pre-line resolves to its
    //    own line rather than falling through to the node's last line.
    assert(page5.js.eval("step('w2', 5, 'move', 'backward', 'paragraphboundary')").to_string() == "w2@0 w2@0 none");
    assert(page5.js.eval("step('w2', 5, 'move', 'left', 'paragraphboundary')").to_string() == "w2@0 w2@0 none");
    assert(page5.js.eval("step('w2', 5, 'move', 'forward', 'lineboundary')").to_string() == "w2@9 w2@9 none");

    // 5. element caret after <br> canonicalizes onto the text line start on
    //    lineboundary / paragraphboundary backward.
    assert(page5.js.eval("step('b1el', 5, 'move', 'backward', 'lineboundary')").to_string() == "b1_5@0 b1_5@0 none");
    assert(page5.js.eval("step('b1el', 5, 'move', 'left', 'lineboundary')").to_string() == "b1_5@0 b1_5@0 none");
    assert(page5.js.eval("step('b1el', 5, 'move', 'backward', 'paragraphboundary')").to_string() == "b1_5@0 b1_5@0 none");
}
