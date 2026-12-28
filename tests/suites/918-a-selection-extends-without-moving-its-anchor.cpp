// Phase 918, finding 918: Selection.extend moves the focus and keeps the
// anchor.
//
// DOM §5.6.6 puts `extend(node, offset)` beside `setBaseAndExtent`: it is the
// method shift-click and a keyboard extension use, moving the selection's
// focus and leaving its anchor alone. This engine had no `extend` at all —
// the one `undefined` in the interface's list of methods — so a page's
// documented fallback could not tell "no such method" (TypeError) from "your
// offset was wrong" (IndexSizeError). Both references throw InvalidStateError
// on an empty selection (Selection API §extend step 2; jsdom's
// Selection-impl.js and Chromium's DomSelection::extend both spell it), not
// the TypeError the row once guessed.
TEST(a_selection_extends_without_moving_its_anchor) {
    using namespace litebird;

    TestPage page;
    const std::string result = page.js.eval(R"JS(
        (function () {
            function errorName(operation) {
                try { operation(); return 'none'; }
                catch (error) { return error.name; }
            }

            // One block, two text nodes with an inline element between them,
            // so a toString() of the whole selection stays inside one block
            // (the two references disagree across blocks).
            var c = document.createElement('p');
            c.id = 'c';
            c.appendChild(document.createTextNode('one'));
            var strong = document.createElement('b');
            strong.appendChild(document.createTextNode('x'));
            c.appendChild(strong);
            c.appendChild(document.createTextNode('two'));
            document.body.appendChild(c);
            var first = c.firstChild;
            var last = c.lastChild;

            var out = [];
            var s = window.getSelection();

            // The interface has the method, and its offset is an optional
            // argument (Phase 948), so the length counts the node only.
            out.push(typeof s.extend, s.extend.length);

            // Nothing selected: InvalidStateError, as both references throw.
            out.push(errorName(function () { s.extend(first, 1); }));

            // A caret, then one extension: the anchor is the caret's point,
            // the focus moves to the name given.
            s.collapse(first, 1);
            s.extend(last, 2);
            out.push(String(s.anchorNode === first && s.anchorOffset === 1));
            out.push(String(s.focusNode === last && s.focusOffset === 2));
            out.push(String(s.rangeCount), String(s.type));
            out.push(String(s.toString() === 'ne' + 'x' + 'tw'));

            // An offset past the end is IndexSizeError — the answer a page
            // branches on — and the refusal leaves the selection alone.
            out.push(errorName(function () { s.extend(last, 99); }));
            out.push(String(s.anchorNode === first && s.focusNode === last));

            // The focus landing before the anchor stores the range start
            // before end, the same normalisation setBaseAndExtent makes, and
            // the direction model keeps reading the ends right: the anchor
            // is the caret's point, the focus is where extend put it.
            s.collapse(last, 2);
            s.extend(first, 1);
            var range = s.getRangeAt(0);
            out.push(String(range.startContainer === first && range.startOffset === 1 &&
                            range.endContainer === last && range.endOffset === 2));
            out.push(String(s.anchorNode === last && s.anchorOffset === 2 &&
                            s.focusNode === first && s.focusOffset === 1));

            // Extending onto the caret's own point keeps it a caret.
            s.collapse(first, 1);
            s.extend(first, 1);
            out.push(String(s.isCollapsed), String(s.type));

            // Argument validation: the Node argument is converted first, so
            // not a Node and null are TypeErrors even on an empty selection,
            // and a missing offset is the offset 0 (Phase 948), so an empty
            // selection still reports its own InvalidStateError there.
            s.removeAllRanges();
            out.push(errorName(function () { s.extend({}, 0); }));
            out.push(errorName(function () { s.extend(null, 0); }));
            out.push(errorName(function () { s.extend(first); }));
            out.push(errorName(function () { s.extend(first, 1); }));

            return out.join('|');
        })()
    )JS").to_string();
    assert(result ==
           "function|1"
           "|InvalidStateError"
           "|true"
           "|true"
           "|1|Range"
           "|true"
           "|IndexSizeError"
           "|true"
           "|true"
           "|true"
           "|true|Caret"
           "|TypeError"
           "|TypeError"
           "|InvalidStateError"
           "|InvalidStateError");
}
