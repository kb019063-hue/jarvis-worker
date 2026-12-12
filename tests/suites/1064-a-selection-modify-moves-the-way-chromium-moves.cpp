// Phase 1064: Selection.prototype.modify, Chromium 158's way. Every
// expectation below was measured against Chromium 158 with
// build/probe1064*.py (four probes, 502 questions); the rows this suite
// pins all read engine == Chromium there. jsdom has no Selection.modify,
// so Chromium is the only oracle.
//
// What the suite pins:
//   A. modify never throws: wrong arity, bad or wrong-typed type,
//      direction or granularity are all no-ops that leave the selection
//      alone, the words are case-insensitive, and direction "none" never
//      moves. An empty selection (rangeCount 0) is a no-op too.
//   B. character steps one grapheme cluster (emoji skin tone and ZWJ
//      family count as one), crosses blocks and <br> directly, clamps at
//      the document's edges, and reads a block's first text from its
//      visible start — a leading run of spaces is not part of it
//      (g2 end -> h3@3, not h3@0).
//   C. word runs by composed inline segment: forward to the run end
//      (skipping spaces), backward to the nearest non-space run start;
//      CJK script runs split per script; a space glued to a combining
//      mark still splits (k@2 -> k@4).
//   D. sentence breaks per run — after [.!?] + spaces unless the next
//      non-space is lowercase (SB8: "bar. baz" does not break) — and
//      sentenceboundary differs from sentence (s@10 forward: 17 for
//      sentenceboundary, 10 for sentence's run boundary).
//   E. line maps the caret's pixel column onto the target line's
//      grapheme boundaries (latin rows: nearest, ties resolved as
//      Chromium does), <br> and block changes are line boundaries, and
//      the column carries across blocks. lineboundary stops at the
//      line's visible end (trailing spaces excluded); paragraph walks
//      <br>-split segments at the same column.
//   G. left and right are visual directions — right steps forward in a
//      left-to-right paragraph and backward in a right-to-left one (and
//      left the other way round) — and paragraphboundary stops at the
//      paragraph's end or start without crossing, a backward extend
//      landing on the text at the line's start (the landing session's
//      smodf page after its return, LOST 0; the RTL rows through
//      tools/watch/chrome.sh).
//   F. move on a two-ended selection collapses onto the document-order
//      end going forward and the start going backward, while the other
//      granularities step from the focus first; extend keeps the anchor
//      and moves the focus raw, reporting direction and type as
//      Chromium does (Caret after move, Range after extend). A position
//      before a block's first content reads as (parent, offset) when it
//      lands as a range's later end (b0-ext-bwd: P@0) and as an element
//      line-start target (line extend: (l,2)), while an element start
//      point descends into its first text on a successful modify
//      ((p,0) reads a@1 after move-fwd) and a no-move canonicalizes
//      nothing ((p,0) bwd stays P@0).
//
// Rows measured but deliberately not pinned here: left/right on the
// sentence and paragraphboundary granularities of a right-to-left
// paragraph (Chromium resolves the pair without the mirror there — the
// landing session's smod page records what it answers), and every
// word/sentence/line/paragraph row over Hebrew text (this engine lays
// no line pieces onto an RTL-script run, so those granularities do not
// move there; character steps do, and the pins below hold), line/paragraph
// steps
// whose target is a heading or a CJK/emoji run depend on font metrics
// the engine and Chromium render differently (the finding records the
// numbers), the stale-caret-x chain on repeated line calls is
// Chromium-only, and Range.toString's "\n" joins are a pre-existing
// gap outside modify.
//
// The body the nodes hang from is the loaded page's own tree: TestPage's
// wrapper body is not it, so nothing here goes through document.body.
TEST(a_selection_modify_moves_the_way_chromium_moves) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load("<!doctype html><html><head><meta charset=\"utf-8\">"
              "<style>html,body{margin:0;font:16px/20px monospace}p{margin:0}</style></head><body>"
              "<p id=\"p\">abcdef</p><p id=\"q\">ghijkl</p>"
              "<div id=\"d\"><span id=\"s1\">mn</span><b id=\"s2\">op</b></div>"
              "<p id=\"w\">foo bar. baz-qux 123</p>"
              "<p id=\"s\">One. Two! Three? Four</p>"
              "<p id=\"c\">日本語のテキストです</p>"
              "<p id=\"e\">a\U0001F44D\U0001F3FD b\U0001F468‍\U0001F469‍\U0001F467‍\U0001F466c</p>"
              "<p id=\"k\">éx ́y</p>"
              "<p id=\"l\">line1<br>line2 line3</p>"
              "<p id=\"r\" style=\"width:120px\">wrapping words go here and there today</p>"
              "<h1 id=\"h1\">Head one</h1><p id=\"hp\">body text</p><h2 id=\"h2\">Head two</h2>"
              "<p id=\"u\">ab</p><p id=\"v\"> cd</p>"
              "<p id=\"g2\">xy</p><p id=\"h3\">   z</p><p id=\"u3\">ab  </p>"
              "<p id=\"wp\">a . b</p><p id=\"ds\">a  b</p>"
              "</body></html>");
    page.js.eval(R"JS(
        var s = getSelection();
        var N = [];
        function reg(id, name) {
            var n = document.getElementById(id);
            if (n) N.push([n.firstChild || n, name]);
        }
        reg('p', 'a'); reg('q', 'b');
        N.push([document.getElementById('s1').firstChild, 'mn']);
        N.push([document.getElementById('s2').firstChild, 'op']);
        ['w', 's', 'c', 'e', 'k', 'l', 'hp', 'u', 'v', 'g2', 'h3', 'u3', 'wp', 'ds'].forEach(function (id) {
            var el = document.getElementById(id);
            N.push([el.firstChild, id]);
            for (var i = 0; i < el.childNodes.length; i++) N.push([el.childNodes[i], id + '#' + i]);
        });
        N.push([document.getElementById('r').firstChild, 'r']);
        N.push([document.getElementById('h1').firstChild, 'h1']);
        N.push([document.getElementById('h2').firstChild, 'h2']);
        function node(id) { return document.getElementById(id).firstChild; }
        function el(id) { return document.getElementById(id); }
        function pt(n, off) {
            if (!n) return 'null@' + off;
            for (var k = 0; k < N.length; k++) if (N[k][0] === n) return N[k][1] + '@' + off;
            return (n.nodeName || '?') + '@' + off;
        }
        function hits() {
            return 'anchor=' + pt(s.anchorNode, s.anchorOffset) +
                   ' focus=' + pt(s.focusNode, s.focusOffset) +
                   ' dir=' + String(s.direction) + ' type=' + s.type;
        }
        function chain(type, dir, gran, steps) {
            var out = [];
            for (var i = 0; i < steps; i++) {
                s.modify(type, dir, gran);
                out.push(pt(s.focusNode, s.focusOffset));
            }
            return out.join(' ');
        }
    )JS");

    // A — validation: nothing throws, nothing moves.
    assert(page.js.eval("typeof s.modify").to_string() == "function");
    assert(page.js.eval("(function(){s.collapse(node('w'), 12);"
                        " try { s.modify(); } catch (e) { return 'threw'; }"
                        " try { s.modify('move'); } catch (e) { return 'threw'; }"
                        " try { s.modify('move', 'forward'); } catch (e) { return 'threw'; }"
                        " return 'ok';})()").to_string() == "ok");
    assert(page.js.eval("s.collapse(node('w'), 12); s.modify('move', 'forward', 'bogus'); hits()").to_string() ==
           "anchor=w@12 focus=w@12 dir=none type=Caret");
    assert(page.js.eval("s.modify('move', 'sideways', 'character'); hits()").to_string() ==
           "anchor=w@12 focus=w@12 dir=none type=Caret");
    assert(page.js.eval("s.modify('sideways', 'forward', 'character'); hits()").to_string() ==
           "anchor=w@12 focus=w@12 dir=none type=Caret");
    assert(page.js.eval("s.modify('move', 'forward', 42); hits()").to_string() ==
           "anchor=w@12 focus=w@12 dir=none type=Caret");
    assert(page.js.eval("s.modify(null, 'forward', 'character'); hits()").to_string() ==
           "anchor=w@12 focus=w@12 dir=none type=Caret");
    // A wrong-typed argument is a no-op; the words are case-insensitive.
    assert(page.js.eval("s.modify('MOVE', 'FORWARD', 'CHARACTER'); hits()").to_string() ==
           "anchor=w@13 focus=w@13 dir=none type=Caret");
    // direction "none" never moves, for any granularity.
    assert(page.js.eval("s.collapse(node('w'), 5); s.modify('move', 'none', 'character');"
                        " s.modify('move', 'none', 'word'); s.modify('move', 'none', 'line');"
                        " s.modify('move', 'none', 'paragraph'); s.modify('extend', 'none', 'character');"
                        " hits()").to_string() == "anchor=w@5 focus=w@5 dir=none type=Caret");
    // heading and wordboundary are permanent no-ops.
    assert(page.js.eval("s.modify('move', 'forward', 'heading'); s.modify('move', 'backward', 'heading');"
                        " s.modify('move', 'forward', 'wordboundary');"
                        " s.modify('move', 'backward', 'wordboundary'); hits()").to_string() ==
           "anchor=w@5 focus=w@5 dir=none type=Caret");
    // An empty selection is a no-op, invalid arguments included.
    assert(page.js.eval("s.removeAllRanges(); s.modify('move', 'forward', 'character');"
                        " s.modify('move', 'forward', 'bogus'); s.modify('extend', 'forward', 'word');"
                        " s.rangeCount + ':' + s.type").to_string() == "0:None");

    // B — character: one grapheme cluster per step.
    assert(page.js.eval("s.collapse(node('w'), 0); chain('move', 'forward', 'character', 30)").to_string() ==
           "w@1 w@2 w@3 w@4 w@5 w@6 w@7 w@8 w@9 w@10 w@11 w@12 w@13 w@14 w@15 w@16 w@17 w@18 w@19 w@20 s@0 "
           "s@1 s@2 s@3 s@4 s@5 s@6 s@7 s@8 s@9");
    assert(page.js.eval("s.collapse(node('w'), 20); chain('move', 'backward', 'character', 30)").to_string() ==
           "w@19 w@18 w@17 w@16 w@15 w@14 w@13 w@12 w@11 w@10 w@9 w@8 w@7 w@6 w@5 w@4 w@3 w@2 w@1 w@0 "
           "op@2 op@1 mn@2 mn@1 mn@0 b@6 b@5 b@4 b@3 b@2");
    // Emoji: a skin-tone modifier and a ZWJ family are one cluster each.
    assert(page.js.eval("s.collapse(node('e'), 0); chain('move', 'forward', 'character', 7)").to_string() ==
           "e@1 e@5 e@6 e@7 e@18 e@19 k@0");
    // Character crosses blocks and <br> directly.
    assert(page.js.eval("s.collapse(el('p').lastChild, 6); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=b@0 focus=b@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('q').firstChild, 0); s.modify('move', 'backward', 'character'); hits()").to_string() ==
           "anchor=a@6 focus=a@6 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('l').childNodes[0], 5); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=l#2@0 focus=l#2@0 dir=none type=Caret");
    // Clamps at the document's edges.
    assert(page.js.eval("s.collapse(node('p'), 0); s.modify('move', 'backward', 'character');"
                        " s.modify('move', 'backward', 'character'); hits()").to_string() ==
           "anchor=a@0 focus=a@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('ds'), 4); s.modify('move', 'forward', 'character');"
                        " s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=ds@4 focus=ds@4 dir=none type=Caret");
    // A block's first text reads from its visible start: collapse does not
    // canonicalize (canon-h3-0), a modify onto it does (g2 end -> h3@3),
    // and stepping back from there returns to g2@2.
    assert(page.js.eval("s.collapse(el('h3'), 0); hits()").to_string() ==
           "anchor=P@0 focus=P@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('g2'), 2); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=h3@3 focus=h3@3 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('h3'), 3); s.modify('move', 'backward', 'character'); hits()").to_string() ==
           "anchor=g2@2 focus=g2@2 dir=none type=Caret");

    // C — word: run ends forward, non-space run starts backward.
    assert(page.js.eval("s.collapse(node('w'), 0); chain('move', 'forward', 'word', 14)").to_string() ==
           "w@3 w@7 w@8 w@12 w@13 w@16 w@20 s@0 s@3 s@4 s@8 s@9 s@15 s@16");
    assert(page.js.eval("s.collapse(node('w'), 20); chain('move', 'backward', 'word', 14)").to_string() ==
           "w@17 w@13 w@12 w@9 w@7 w@4 w@0 op@2 mn@0 b@6 b@0 a@6 a@0 a@0");
    // Inside a run jumps to its end; a run start steps to the previous
    // run's end.
    assert(page.js.eval("s.collapse(node('w'), 7); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=w@8 focus=w@8 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('w'), 5); s.modify('move', 'backward', 'word'); hits()").to_string() ==
           "anchor=w@4 focus=w@4 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('w'), 1); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=w@3 focus=w@3 dir=none type=Caret");
    // CJK script runs split per script.
    assert(page.js.eval("s.collapse(node('c'), 0); chain('move', 'forward', 'word', 4)").to_string() ==
           "c@3 c@4 c@8 c@10");
    // Word spaces: a double space and a space next to punctuation.
    assert(page.js.eval("s.collapse(node('ds'), 1); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=ds@4 focus=ds@4 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('ds'), 2); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=ds@4 focus=ds@4 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('ds'), 1); s.modify('move', 'backward', 'word'); hits()").to_string() ==
           "anchor=ds@0 focus=ds@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('wp'), 1); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=wp@3 focus=wp@3 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('wp'), 3); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=wp@5 focus=wp@5 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('wp'), 2); s.modify('move', 'backward', 'word'); hits()").to_string() ==
           "anchor=wp@0 focus=wp@0 dir=none type=Caret");
    // A space glued to a combining mark still splits for words: the mark
    // is its own segment (k@2 forward lands on k@4).
    assert(page.js.eval("s.collapse(node('k'), 2); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=k@4 focus=k@4 dir=none type=Caret");
    // Word across blocks: run end -> next block start, start -> prev end.
    assert(page.js.eval("s.collapse(el('p').lastChild, 6); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=b@0 focus=b@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('q').firstChild, 0); s.modify('move', 'backward', 'word'); hits()").to_string() ==
           "anchor=a@6 focus=a@6 dir=none type=Caret");

    // D — sentence: terminators + spaces, SB8 suppression, run edges.
    assert(page.js.eval("s.collapse(node('s'), 0); chain('move', 'forward', 'sentence', 8)").to_string() ==
           "s@5 s@10 s@17 s@21 c@0 c@10 e@0 e@19");
    assert(page.js.eval("s.collapse(node('s'), 18); chain('move', 'backward', 'sentence', 8)").to_string() ==
           "s@17 s@10 s@5 s@0 w@0 mn@0 b@0 a@0");
    assert(page.js.eval("s.collapse(node('s'), 9); s.modify('move', 'forward', 'sentence'); hits()").to_string() ==
           "anchor=s@10 focus=s@10 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('s'), 3); s.modify('move', 'forward', 'sentence'); hits()").to_string() ==
           "anchor=s@5 focus=s@5 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('s'), 3); s.modify('move', 'backward', 'sentence'); hits()").to_string() ==
           "anchor=s@0 focus=s@0 dir=none type=Caret");
    // sentenceboundary is its own granularity: from s@10 forward it goes
    // to the terminator's end (17), while sentence stops at its run
    // boundary (10).
    assert(page.js.eval("s.collapse(node('s'), 10); s.modify('move', 'forward', 'sentenceboundary'); hits()").to_string() ==
           "anchor=s@17 focus=s@17 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('s'), 10); s.modify('move', 'backward', 'sentenceboundary'); hits()").to_string() ==
           "anchor=s@5 focus=s@5 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('s'), 5); s.modify('move', 'forward', 'sentenceboundary'); hits()").to_string() ==
           "anchor=s@10 focus=s@10 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('s'), 17); s.modify('move', 'forward', 'sentenceboundary'); hits()").to_string() ==
           "anchor=s@21 focus=s@21 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('s'), 17); s.modify('move', 'backward', 'sentenceboundary'); hits()").to_string() ==
           "anchor=s@10 focus=s@10 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('s'), 21); s.modify('move', 'backward', 'sentenceboundary'); hits()").to_string() ==
           "anchor=s@17 focus=s@17 dir=none type=Caret");

    // E — line: the caret's column onto the target line (latin rows).
    // This fixture keeps four blocks after h2, so h2's line is not the
    // last: line-fwd from its start lands on u, and v's line starts at
    // its visible text (the leading space is not a caret position).
    assert(page.js.eval("s.collapse(node('r'), 0); chain('move', 'forward', 'line', 8)").to_string() ==
           "r@9 r@18 r@27 h1@0 hp@0 h2@0 u@0 v@1");
    assert(page.js.eval("s.collapse(el('l').childNodes[0], 0); chain('move', 'forward', 'line', 6)").to_string() ==
           "l#2@0 r@0 r@9 r@18 r@27 h1@0");
    assert(page.js.eval("s.collapse(el('l').childNodes[2], 11); s.modify('move', 'backward', 'line'); hits()").to_string() ==
           "anchor=l@5 focus=l@5 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('l').childNodes[0], 5); s.modify('move', 'backward', 'line'); hits()").to_string() ==
           "anchor=k@5 focus=k@5 dir=none type=Caret");
    // The column carries across blocks.
    assert(page.js.eval("s.collapse(node('s'), 15); s.modify('move', 'backward', 'line'); hits()").to_string() ==
           "anchor=w@15 focus=w@15 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('s'), 11); s.modify('move', 'backward', 'line'); hits()").to_string() ==
           "anchor=w@11 focus=w@11 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('r'), 5); s.modify('move', 'forward', 'line'); hits()").to_string() ==
           "anchor=r@14 focus=r@14 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('r'), 14); s.modify('move', 'backward', 'line'); hits()").to_string() ==
           "anchor=r@5 focus=r@5 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('r'), 15); s.modify('move', 'forward', 'line'); hits()").to_string() ==
           "anchor=r@24 focus=r@24 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('r'), 15); s.modify('move', 'backward', 'line'); hits()").to_string() ==
           "anchor=r@6 focus=r@6 dir=none type=Caret");
    // lineboundary stops at the line's visible end (trailing space
    // excluded) and never leaves the line.
    assert(page.js.eval("s.collapse(node('r'), 14); s.modify('move', 'forward', 'lineboundary'); hits()").to_string() ==
           "anchor=r@17 focus=r@17 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('r'), 14); s.modify('move', 'backward', 'lineboundary'); hits()").to_string() ==
           "anchor=r@9 focus=r@9 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('r'), 0); s.modify('move', 'forward', 'lineboundary'); hits()").to_string() ==
           "anchor=r@8 focus=r@8 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('r'), 8); s.modify('move', 'forward', 'lineboundary'); hits()").to_string() ==
           "anchor=r@8 focus=r@8 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('r'), 9); s.modify('move', 'backward', 'lineboundary'); hits()").to_string() ==
           "anchor=r@9 focus=r@9 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('l').childNodes[0], 5); s.modify('move', 'forward', 'lineboundary'); hits()").to_string() ==
           "anchor=l@5 focus=l@5 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('l').childNodes[0], 0); s.modify('move', 'backward', 'lineboundary'); hits()").to_string() ==
           "anchor=l@0 focus=l@0 dir=none type=Caret");
    // paragraph walks <br>-split segments at the same column.
    assert(page.js.eval("s.collapse(node('p'), 3); s.modify('move', 'forward', 'paragraph'); hits()").to_string() ==
           "anchor=b@3 focus=b@3 dir=none type=Caret");
    assert(page.js.eval("s.modify('move', 'forward', 'paragraph'); hits()").to_string() ==
           "anchor=op@1 focus=op@1 dir=none type=Caret");
    assert(page.js.eval("s.modify('move', 'backward', 'paragraph'); hits()").to_string() ==
           "anchor=b@3 focus=b@3 dir=none type=Caret");
    assert(page.js.eval("s.modify('move', 'backward', 'paragraph'); hits()").to_string() ==
           "anchor=a@3 focus=a@3 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('l').childNodes[0], 5); s.modify('move', 'forward', 'paragraph'); hits()").to_string() ==
           "anchor=l#2@5 focus=l#2@5 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('l').childNodes[2], 5); s.modify('move', 'backward', 'paragraph'); hits()").to_string() ==
           "anchor=l@5 focus=l@5 dir=none type=Caret");
    // The first segment clamps; the column carries across blocks.
    assert(page.js.eval("s.collapse(node('p'), 3); s.modify('move', 'backward', 'paragraph'); hits()").to_string() ==
           "anchor=a@3 focus=a@3 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('v'), 3); s.modify('move', 'forward', 'paragraph'); hits()").to_string() ==
           "anchor=g2@2 focus=g2@2 dir=none type=Caret");
    // documentboundary reads the visible ends and clamps there.
    assert(page.js.eval("s.collapse(node('p'), 3); s.modify('move', 'forward', 'documentboundary'); hits()").to_string() ==
           "anchor=ds@4 focus=ds@4 dir=none type=Caret");
    assert(page.js.eval("s.modify('move', 'forward', 'documentboundary'); hits()").to_string() ==
           "anchor=ds@4 focus=ds@4 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('w'), 3); s.modify('move', 'backward', 'documentboundary'); hits()").to_string() ==
           "anchor=a@0 focus=a@0 dir=none type=Caret");
    assert(page.js.eval("s.modify('move', 'backward', 'documentboundary'); hits()").to_string() ==
           "anchor=a@0 focus=a@0 dir=none type=Caret");

    // F — extend keeps the anchor and moves the focus raw.
    assert(page.js.eval("s.collapse(node('w'), 0); chain('extend', 'forward', 'character', 8)").to_string() ==
           "w@1 w@2 w@3 w@4 w@5 w@6 w@7 w@8");
    assert(page.js.eval("s.collapse(node('w'), 6); chain('extend', 'backward', 'character', 8)").to_string() ==
           "w@5 w@4 w@3 w@2 w@1 w@0 op@2 op@1");
    // Direction flips exactly when the focus crosses the anchor.
    assert(page.js.eval("s.collapse(node('w'), 5); s.modify('extend', 'backward', 'character'); hits()").to_string() ==
           "anchor=w@5 focus=w@4 dir=backward type=Range");
    assert(page.js.eval("s.modify('extend', 'backward', 'character'); hits()").to_string() ==
           "anchor=w@5 focus=w@3 dir=backward type=Range");
    assert(page.js.eval("s.modify('extend', 'forward', 'character'); hits()").to_string() ==
           "anchor=w@5 focus=w@4 dir=backward type=Range");
    // An element start descends into its first text after a successful
    // modify; a no-move canonicalizes nothing.
    assert(page.js.eval("s.collapse(el('p'), 0); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=a@1 focus=a@1 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('p'), 0); s.modify('move', 'backward', 'character'); hits()").to_string() ==
           "anchor=P@0 focus=P@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('p'), 1); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=b@0 focus=b@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('p'), 1); s.modify('move', 'backward', 'character'); hits()").to_string() ==
           "anchor=a@5 focus=a@5 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('d'), 2); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=w@0 focus=w@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('d'), 2); s.modify('move', 'backward', 'character'); hits()").to_string() ==
           "anchor=op@1 focus=op@1 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('l'), 1); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=l#2@0 focus=l#2@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('l'), 2); s.modify('move', 'backward', 'character'); hits()").to_string() ==
           "anchor=l@5 focus=l@5 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('l'), 2); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=l#2@1 focus=l#2@1 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('l'), 2); s.modify('move', 'forward', 'line'); hits()").to_string() ==
           "anchor=r@0 focus=r@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('q'), 0); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=b@1 focus=b@1 dir=none type=Caret");
    assert(page.js.eval("s.collapse(el('q'), 0); s.modify('move', 'backward', 'character'); hits()").to_string() ==
           "anchor=a@6 focus=a@6 dir=none type=Caret");
    // An element start as an extend's later end reads (parent, offset).
    assert(page.js.eval("s.collapse(el('q'), 0); s.modify('extend', 'backward', 'character'); hits()").to_string() ==
           "anchor=P@0 focus=a@6 dir=backward type=Range");
    assert(page.js.eval("s.setBaseAndExtent(el('p'), 0, el('q'), 1); s.modify('extend', 'forward', 'character'); hits()").to_string() ==
           "anchor=a@0 focus=DIV@0 dir=forward type=Range");
    assert(page.js.eval("s.collapse(el('p'), 0); s.modify('extend', 'forward', 'character'); hits()").to_string() ==
           "anchor=a@0 focus=a@1 dir=forward type=Range");
    // A line-extend landing on a line start at text offset 0 reads
    // (parent, index); the anchor at text@0 stays text.
    assert(page.js.eval("s.collapse(el('l'), 0); s.modify('extend', 'forward', 'line'); hits()").to_string() ==
           "anchor=l@0 focus=P@2 dir=forward type=Range");
    assert(page.js.eval("s.modify('extend', 'forward', 'line'); hits()").to_string() ==
           "anchor=l@0 focus=P@0 dir=forward type=Range");
    assert(page.js.eval("s.modify('extend', 'backward', 'line'); hits()").to_string() ==
           "anchor=l@0 focus=P@2 dir=forward type=Range");

    // Move on a two-ended selection: character collapses onto the
    // document-order end (forward) or start (backward); the other
    // granularities step from the focus first.
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=w@7 focus=w@7 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 7, node('w'), 0); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=w@7 focus=w@7 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 7, node('w'), 0); s.modify('move', 'backward', 'character'); hits()").to_string() ==
           "anchor=w@0 focus=w@0 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=w@8 focus=w@8 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('move', 'backward', 'word'); hits()").to_string() ==
           "anchor=w@4 focus=w@4 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('move', 'forward', 'line'); hits()").to_string() ==
           "anchor=s@7 focus=s@7 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('move', 'forward', 'paragraph'); hits()").to_string() ==
           "anchor=s@7 focus=s@7 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('r'), 0, node('r'), 15); s.modify('move', 'forward', 'line'); hits()").to_string() ==
           "anchor=r@24 focus=r@24 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('r'), 0, node('r'), 15); s.modify('move', 'backward', 'line'); hits()").to_string() ==
           "anchor=r@6 focus=r@6 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 7, node('w'), 0); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=w@3 focus=w@3 dir=none type=Caret");
    // lineboundary and sentenceboundary on a range step from the focus.
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('move', 'forward', 'lineboundary'); hits()").to_string() ==
           "anchor=w@20 focus=w@20 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('move', 'backward', 'lineboundary'); hits()").to_string() ==
           "anchor=w@0 focus=w@0 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('move', 'forward', 'sentenceboundary'); hits()").to_string() ==
           "anchor=w@20 focus=w@20 dir=none type=Caret");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('move', 'backward', 'sentenceboundary'); hits()").to_string() == "anchor=w@0 focus=w@0 dir=none type=Caret");
    // Extend on a two-ended selection moves only the focus, in both
    // orders.
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('extend', 'forward', 'character'); hits()").to_string() ==
           "anchor=w@0 focus=w@8 dir=forward type=Range");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 7, node('w'), 0); s.modify('extend', 'backward', 'character'); hits()").to_string() ==
           "anchor=w@7 focus=op@2 dir=backward type=Range");
    assert(page.js.eval("s.setBaseAndExtent(node('w'), 0, node('w'), 7); s.modify('extend', 'backward', 'character'); hits()").to_string() ==
           "anchor=w@0 focus=w@6 dir=forward type=Range");

    // A modify that reaches the document's end stops there; an empty
    // lineboundary call keeps an empty selection empty.
    assert(page.js.eval("s.collapse(node('v'), 3); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=g2@0 focus=g2@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('v'), 3); s.modify('move', 'forward', 'word'); hits()").to_string() ==
           "anchor=g2@0 focus=g2@0 dir=none type=Caret");
    // Crossing into a block whose text ends in spaces lands on its
    // visible end's next block start, not on the dropped spaces.
    assert(page.js.eval("s.collapse(node('h3'), 4); s.modify('move', 'forward', 'character'); hits()").to_string() ==
           "anchor=u3@0 focus=u3@0 dir=none type=Caret");

    // G — left and right are visual, paragraphboundary stops at the
    // paragraph's own end or start (smodf: Chromium 158, and after the
    // mend the landing session's page reads LOST 0).
    assert(page.js.eval("s.collapse(node('w'), 5); s.modify('move', 'right', 'character'); hits()").to_string() ==
           "anchor=w@6 focus=w@6 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('w'), 5); s.modify('move', 'left', 'character'); hits()").to_string() ==
           "anchor=w@4 focus=w@4 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('w'), 1); s.modify('move', 'RIGHT', 'character'); hits()").to_string() ==
           "anchor=w@2 focus=w@2 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('w'), 1); s.modify('move', 'right', 'word'); hits()").to_string() ==
           "anchor=w@3 focus=w@3 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('w'), 1); s.modify('move', 'left', 'word'); hits()").to_string() ==
           "anchor=w@0 focus=w@0 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('w'), 5); s.modify('extend', 'right', 'character'); hits()").to_string() ==
           "anchor=w@5 focus=w@6 dir=forward type=Range");
    assert(page.js.eval("s.collapse(node('w'), 5); s.modify('move', 'right', 'paragraphboundary'); hits()").to_string() ==
           "anchor=w@20 focus=w@20 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('w'), 20); s.modify('move', 'right', 'paragraphboundary'); hits()").to_string() ==
           "anchor=w@20 focus=w@20 dir=none type=Caret");
    assert(page.js.eval("s.collapse(node('w'), 5); s.modify('extend', 'forward', 'paragraphboundary'); hits()").to_string() ==
           "anchor=w@5 focus=w@20 dir=forward type=Range");
    assert(page.js.eval("s.collapse(node('w'), 5); s.modify('extend', 'backward', 'paragraphboundary'); hits()").to_string() ==
           "anchor=w@5 focus=w@0 dir=backward type=Range");
    // In a right-to-left paragraph the visual pair mirrors: right is
    // logical backward, left logical forward; at the paragraph's right
    // edge a rightward step walks back to the previous text's end.
    assert(page.js.eval(R"JS(
        (function () {
            var out = [];
            var p = document.createElement('p');
            p.id = 'rt';
            p.setAttribute('dir', 'rtl');
            p.appendChild(document.createTextNode('\u05d0\u05d1\u05d2 \u05d3\u05d4\u05d5 abc'));
            el('ds').parentNode.appendChild(p);
            N.push([p.firstChild, 'rt']);
            s.collapse(node('rt'), 2); s.modify('move', 'right', 'character'); out.push(hits());
            s.collapse(node('rt'), 2); s.modify('move', 'left', 'character'); out.push(hits());
            s.collapse(node('rt'), 0); s.modify('move', 'right', 'character'); out.push(hits());
            p.parentNode.removeChild(p);
            return out.join(' | ');
        })())JS").to_string() ==
           "anchor=rt@1 focus=rt@1 dir=none type=Caret | "
           "anchor=rt@3 focus=rt@3 dir=none type=Caret | "
           "anchor=ds@4 focus=ds@4 dir=none type=Caret");
}
