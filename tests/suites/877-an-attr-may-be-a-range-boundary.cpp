// Phase 877, finding 877: an Attr may be a Range boundary container.
TEST(an_attr_may_be_a_range_boundary_container) {
    using namespace litebird;

    TestPage page;
    const std::string result = page.js.eval(R"JS(
        (function () {
            function errorName(operation) {
                try { operation(); return 'none'; }
                catch (error) { return error.name; }
            }

            var first = document.createElement('p');
            first.id = 'a';
            first.appendChild(document.createTextNode('one'));
            var second = document.createElement('p');
            second.id = 'b';
            second.appendChild(document.createTextNode('two'));
            document.body.appendChild(first);
            document.body.appendChild(second);

            var attr = first.attributes.getNamedItem('id');
            var range = document.createRange();
            range.setStart(attr, 0);
            var startOK = range.startContainer === attr && range.startOffset === 0 &&
                          range.endContainer === attr && range.endOffset === 0 &&
                          range.startContainer.nodeType === 2;
            range.setEnd(attr, 0);
            var endOK = range.endContainer === attr && range.endOffset === 0 &&
                        range.collapsed && range.commonAncestorContainer === attr &&
                        range.toString() === '';

            // A live Range may keep an Attr boundary while the element's
            // ordinary children are inserted and removed from the tree.
            first.appendChild(document.createElement('i'));
            first.removeChild(first.firstChild);
            var stableAfterMutation = range.startContainer === attr && range.endContainer === attr;

            var startPast = errorName(function () { range.setStart(attr, 1); });
            var endPast = errorName(function () { range.setEnd(attr, 1); });
            var doctypeStart = errorName(function () { range.setStart(document.doctype, 0); });
            var doctypeEnd = errorName(function () { range.setEnd(document.doctype, 0); });

            // Moving from the Attr's disconnected root to a text boundary
            // re-roots both endpoints at the detached tree's point.
            var attrToText = document.createRange();
            attrToText.setStart(attr, 0);
            attrToText.setEnd(second.firstChild, 1);
            var attrToTextOK = attrToText.toString() === '' &&
                               attrToText.collapsed &&
                               attrToText.startContainer === second.firstChild &&
                               attrToText.endContainer === second.firstChild &&
                               attrToText.startOffset === 1 && attrToText.endOffset === 1;

            var detached = document.createElement('div');
            detached.innerHTML = '<b>detached</b> tail';
            var detachedRange = document.createRange();
            detachedRange.setStart(detached.firstChild.firstChild, 2);
            detachedRange.setEnd(detached, 1);
            var detachedTreeOrder = detachedRange.toString() + ' ' +
                detachedRange.startContainer.nodeName + '@' + detachedRange.startOffset + '-' +
                detachedRange.endContainer.nodeName + '@' + detachedRange.endOffset + ' ' +
                detachedRange.commonAncestorContainer.nodeName;

            var other = detached.cloneNode(true);
            var separateRoots = document.createRange();
            separateRoots.setStart(detached.firstChild.firstChild, 2);
            separateRoots.setEnd(other.firstChild.firstChild, 3);
            var separateRootOrder = String(separateRoots.collapsed) + ' ' +
                separateRoots.startContainer.nodeName + '@' + separateRoots.startOffset + '-' +
                separateRoots.endContainer.nodeName + '@' + separateRoots.endOffset;

            var detachedAttr = document.createAttribute('data-detached');
            var detachedAttrRange = document.createRange();
            detachedAttrRange.setStart(detachedAttr, 0);
            var detachedAttrOK = detachedAttrRange.startContainer === detachedAttr &&
                                 errorName(function () { detachedAttrRange.setEnd(detachedAttr, 1); }) ===
                                     'IndexSizeError';

            return [startOK, endOK, stableAfterMutation, startPast, endPast,
                    doctypeStart, doctypeEnd, attrToTextOK, detachedTreeOrder,
                    separateRootOrder, detachedAttrOK].join('|');
        })()
    )JS").to_string();
    assert(result == "true|true|true|IndexSizeError|IndexSizeError|InvalidNodeTypeError|InvalidNodeTypeError|true|tached #text@2-DIV@1 DIV|true #text@3-#text@3|true");
}
