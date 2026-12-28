// Phase 948, finding 948: Selection.extend takes an optional offset,
// refuses a doctype, and ignores a node whose root is not the document.
//
// Selection API puts `extend(node, offset)`'s offset in an optional
// argument: it defaults to 0, so the method's length is one — both
// references report `extend.length === 1` and `extend(b)` landing the
// focus at (b, 0), where this engine threw a TypeError on arity alone.
// The checks run in the order the references run them (measured against
// jsdom 31 and Chromium 158, 8 December 2026): a node whose root is not
// the document is ignored before anything else, even on an empty
// selection; only then does an empty selection throw InvalidStateError;
// a doctype cannot be a boundary point, so it throws
// InvalidNodeTypeError before the offset is read.
TEST(an_optional_offset_a_doctype_and_a_node_of_no_document) {
    using namespace litebird;

    TestPage page;
    const std::string result = page.js.eval(R"JS(
        (function () {
            function errorName(operation) {
                try { operation(); return 'none'; }
                catch (error) { return error.name; }
            }

            var a = document.createElement('p');
            a.id = 'a';
            a.appendChild(document.createTextNode('alpha'));
            document.body.appendChild(a);
            var b = document.createElement('p');
            b.id = 'b';
            b.appendChild(document.createTextNode('beta'));
            document.body.appendChild(b);
            a = document.getElementById('a').firstChild;
            b = document.getElementById('b').firstChild;

            var s = window.getSelection();
            var out = [];

            // The offset is an optional argument: the length the interface
            // reports counts the node only, as both references report.
            out.push(typeof s.extend, s.extend.length);

            // No offset: the focus lands at (b, 0) and the anchor stays
            // where the caret was; undefined is the same 0.
            s.collapse(a, 3);
            s.extend(b);
            out.push(String(s.anchorNode === a && s.anchorOffset === 3));
            out.push(String(s.focusNode === b && s.focusOffset === 0));
            s.collapse(a, 3);
            s.extend(b, undefined);
            out.push(String(s.focusNode === b && s.focusOffset === 0));

            // A doctype cannot be a boundary point: InvalidNodeTypeError,
            // before the offset is read — a bad offset on a doctype is
            // still the doctype's error — and the refusal leaves the
            // selection alone.
            s.collapse(a, 3);
            out.push(errorName(function () { s.extend(document.doctype, 0); }));
            out.push(String(s.anchorNode === a && s.focusNode === a &&
                            s.focusOffset === 3));
            out.push(errorName(function () { s.extend(document.doctype, 99); }));

            // A node whose root is not the document is ignored: the
            // selection is as it was, with or without an offset past the
            // end, and it happens first — on an empty selection the
            // call still does not throw.
            var loose = document.createTextNode('loose');
            var holder = document.createElement('div');
            holder.appendChild(loose);
            s.collapse(a, 3);
            out.push(errorName(function () { s.extend(loose, 1); }));
            out.push(String(s.focusNode === a && s.focusOffset === 3));
            out.push(errorName(function () { s.extend(loose, 99); }));
            s.removeAllRanges();
            out.push(errorName(function () { s.extend(loose, 1); }));

            // The order after that: a doctype's root is the document, so an
            // empty selection gets its own InvalidStateError, and so does a
            // valid node.
            out.push(errorName(function () { s.extend(document.doctype, 0); }));
            out.push(errorName(function () { s.extend(a, 1); }));

            // A text node in a document fragment is of no document either.
            var frag = document.createDocumentFragment();
            var ft = document.createTextNode('frag');
            frag.appendChild(ft);
            s.collapse(a, 3);
            out.push(errorName(function () { s.extend(ft, 0); }));
            out.push(String(s.focusNode === a && s.focusOffset === 3));

            return out.join('|');
        })()
    )JS").to_string();
    assert(result ==
           "function|1"
           "|true"
           "|true"
           "|true"
           "|InvalidNodeTypeError"
           "|true"
           "|InvalidNodeTypeError"
           "|none"
           "|true"
           "|none"
           "|none"
           "|InvalidStateError"
           "|InvalidStateError"
           "|none"
           "|true");
}
