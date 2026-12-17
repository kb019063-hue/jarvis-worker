// Phase 1170, finding 1170: inserting or replacing with a DocumentFragment
// adopts its children rather than the fragment itself, and every DOM
// insertion and replacement path runs adopt_node on cross-document nodes.
TEST(inserting_a_document_fragment_adopts_its_children) {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.load(R"HTML(<!doctype html>
<body>
  <template id="parsed_tpl"><span id="parsed_span">one</span></template>
  <div id="host"></div>
</body>)HTML");

    // 1. Setup custom elements, helper documents, and all 17 DOM insertion/replacement doors.
    js.eval(R"JS(
        var PNG = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGP4z8DwH4QZYAwAR8oH+WdZbrcAAAAASUVORK5CYII=';
        var host = document.getElementById('host');
        var TDoc = document.createElement('template').content.ownerDocument;
        var D2 = document.implementation.createHTMLDocument('d2');
        var TD2 = D2.createElement('template').content.ownerDocument;
        var XMLD = document.implementation.createDocument('urn:x', 'root', null);

        var events = [];
        var reentrantProbe = '';
        class XAdopt1170 extends HTMLElement {
            connectedCallback() {
                events.push('conn:' + this.id + ':' + docTag(this.ownerDocument));
            }
            disconnectedCallback() {
                events.push('disc:' + this.id + ':' + docTag(this.ownerDocument));
            }
            adoptedCallback(oldDoc, newDoc) {
                events.push('adopt:' + this.id + ':' + docTag(oldDoc) + '->' + docTag(newDoc) + '(now=' + docTag(this.ownerDocument) + ',conn=' + this.isConnected + ')');
                if (this._watchFrag) {
                    var u = document.createElement('u');
                    this._watchFrag.appendChild(u);
                    reentrantProbe = docTag(this._watchFrag.ownerDocument) + ':' + docTag(u.ownerDocument);
                }
            }
        }
        customElements.define('x-adopt-1170', XAdopt1170);

        class XUpgrade1170 extends HTMLElement {}
        customElements.define('x-upgrade-1170', XUpgrade1170);

        function docTag(d) {
            if (d === document) return 'page';
            if (d === TDoc) return 'TD';
            if (d === D2) return 'D2';
            if (d === TD2) return 'TD2';
            if (d === XMLD) return 'XMLD';
            return d ? 'other' : 'null';
        }

        function runDoor(door, frag) {
            host.innerHTML = '';
            var u = document.createElement('u');
            u.id = 'u';
            host.appendChild(u);
            events.length = 0;
            if (door === 'appendChild') host.appendChild(frag);
            else if (door === 'insertBefore-ref') host.insertBefore(frag, u);
            else if (door === 'insertBefore-null') host.insertBefore(frag, null);
            else if (door === 'replaceChild') host.replaceChild(frag, u);
            else if (door === 'prepend-1') host.prepend(frag);
            else if (door === 'prepend-2') host.prepend(frag, '!');
            else if (door === 'append-1') host.append(frag);
            else if (door === 'append-2') host.append(frag, '!');
            else if (door === 'replaceChildren-1') host.replaceChildren(frag);
            else if (door === 'replaceChildren-2') host.replaceChildren(frag, '!');
            else if (door === 'before-1') u.before(frag);
            else if (door === 'before-2') u.before(frag, '!');
            else if (door === 'after-1') u.after(frag);
            else if (door === 'after-2') u.after(frag, '!');
            else if (door === 'replaceWith-1') u.replaceWith(frag);
            else if (door === 'replaceWith-2') u.replaceWith(frag, '!');
            else if (door === 'range-insertNode') {
                var r = document.createRange();
                r.setStart(host, 0);
                r.collapse(true);
                r.insertNode(frag);
            }
        }

        var DOORS = [
            'appendChild', 'insertBefore-ref', 'insertBefore-null', 'replaceChild',
            'prepend-1', 'prepend-2', 'append-1', 'append-2',
            'replaceChildren-1', 'replaceChildren-2',
            'before-1', 'before-2', 'after-1', 'after-2',
            'replaceWith-1', 'replaceWith-2', 'range-insertNode'
        ];
    )JS");

    // 2. Parsed <template> appended to the page keeps TDoc and remains inert on reuse.
    assert(js.eval(R"JS(
        var pt = document.getElementById('parsed_tpl');
        var ps = pt.content.getElementById('parsed_span');
        var beforeOk = pt.content.ownerDocument === TDoc && ps.ownerDocument === TDoc;
        host.appendChild(pt.content);
        var movedOk = pt.content.ownerDocument === TDoc && pt.content.childNodes.length === 0 && ps.ownerDocument === document && ps.parentNode === host;
        var d = document.createElement('div');
        pt.content.appendChild(d);
        d.innerHTML = '<x-upgrade-1170 id="xu"></x-upgrade-1170><img src="' + PNG + '"><template class="sub"><em>e</em></template>';
        var xu = d.querySelector('#xu');
        var im = d.querySelector('img');
        var sub = d.querySelector('.sub');
        var pat = document.createElement('canvas').getContext('2d').createPattern(im, 'repeat');
        var stillInert = pt.content.ownerDocument === TDoc && d.ownerDocument === TDoc && !(xu instanceof XUpgrade1170) && pat === null && sub.content.ownerDocument === TDoc;
        host.append(pt.content, '!');
        var secondInsertOk = pt.content.ownerDocument === TDoc && d.ownerDocument === document && (xu instanceof XUpgrade1170) && sub.content.ownerDocument === TDoc;
        beforeOk && movedOk && stillInert && secondInsertOk
    )JS").is_truthy());

    // 3. All 17 doors preserve non-empty and empty DocumentFragment ownerDocument while adopting children and firing adoptedCallback + connectedCallback.
    assert(js.eval(R"JS(
        DOORS.every(function (door) {
            var t = document.createElement('template');
            t.innerHTML = '<span class="c"><template class="in"><b>b</b></template></span>';
            var x1 = document.createElement('x-adopt-1170');
            x1.id = 'x1';
            t.content.insertBefore(x1, t.content.firstChild);
            var c = t.content.querySelector('.c');
            var tin = t.content.querySelector('.in');
            events.length = 0;
            runDoor(door, t.content);
            var okTpl = t.content.ownerDocument === TDoc &&
                        t.content.childNodes.length === 0 &&
                        x1.ownerDocument === document &&
                        c.ownerDocument === document &&
                        tin.ownerDocument === document &&
                        tin.content.ownerDocument === TDoc &&
                        events.join('|') === 'adopt:x1:TD->page(now=page,conn=true)|conn:x1:page';

            var tEmpty = document.createElement('template');
            runDoor(door, tEmpty.content);
            var f2Empty = D2.createDocumentFragment();
            runDoor(door, f2Empty);
            var okEmpty = tEmpty.content.ownerDocument === TDoc && f2Empty.ownerDocument === D2;

            var x2 = document.createElement('x-adopt-1170');
            x2.id = 'x2';
            D2.adoptNode(x2);
            events.length = 0;
            runDoor(door, x2);
            var okDirect = x2.ownerDocument === document &&
                           events.join('|') === 'adopt:x2:D2->page(now=page,conn=true)|conn:x2:page';

            return okTpl && okEmpty && okDirect;
        })
    )JS").is_truthy());

    // 4. Multi-child reaction ordering and replacement disconnect/adopt/connect ordering.
    assert(js.eval(R"JS(
        host.innerHTML = '';
        var f = D2.createDocumentFragment();
        var a = document.createElement('x-adopt-1170'); a.id = 'a';
        var b = document.createElement('x-adopt-1170'); b.id = 'b';
        f.appendChild(a);
        f.appendChild(b);
        events.length = 0;
        host.appendChild(f);
        f.ownerDocument === D2 &&
        events.join(',') === 'adopt:a:D2->page(now=page,conn=true),conn:a:page,adopt:b:D2->page(now=page,conn=true),conn:b:page'
    )JS").is_truthy());

    assert(js.eval(R"JS(
        ['replaceChild', 'replaceWith', 'replaceChildren'].every(function (op) {
            host.innerHTML = '';
            var u = document.createElement('x-adopt-1170'); u.id = 'u';
            host.appendChild(u);
            var t = document.createElement('template');
            var x = document.createElement('x-adopt-1170'); x.id = 'x';
            t.content.appendChild(x);
            events.length = 0;
            if (op === 'replaceChild') host.replaceChild(t.content, u);
            else if (op === 'replaceWith') u.replaceWith(t.content);
            else host.replaceChildren(t.content);
            return t.content.ownerDocument === TDoc &&
                   events.join(',') === 'disc:u:page,adopt:x:TD->page(now=page,conn=true),conn:x:page';
        })
    )JS").is_truthy());

    // 5. ShadowRoot + nested template inside fragment, inserting INTO template.content, and Document/XMLDocument replacement.
    assert(js.eval(R"JS(
        ['appendChild', 'replaceChild', 'replaceWith', 'replaceChildren', 'append2'].every(function (op) {
            host.innerHTML = '<i></i>';
            var u = host.firstChild;
            var f = D2.createDocumentFragment();
            var shHost = D2.createElement('div');
            var sr = shHost.attachShadow({ mode: 'open' });
            var xe = document.createElement('x-adopt-1170'); xe.id = 'srx';
            D2.adoptNode(xe);
            var nt = D2.createElement('template');
            nt.innerHTML = '<b>in</b>';
            sr.appendChild(xe);
            sr.appendChild(nt);
            f.appendChild(shHost);
            events.length = 0;
            if (op === 'appendChild') host.appendChild(f);
            else if (op === 'replaceChild') host.replaceChild(f, u);
            else if (op === 'replaceWith') u.replaceWith(f);
            else if (op === 'replaceChildren') host.replaceChildren(f);
            else host.append(f, '!');
            return f.ownerDocument === D2 &&
                   sr.ownerDocument === document &&
                   xe.ownerDocument === document &&
                   nt.content.ownerDocument === TDoc &&
                   events[0] === 'adopt:srx:D2->page(now=page,conn=true)';
        })
    )JS").is_truthy());

    assert(js.eval(R"JS(
        ['appendChild', 'replaceChild', 'replaceWith', 'replaceChildren', 'prepend2'].every(function (op) {
            var t = document.createElement('template');
            var old = TDoc.createElement('s');
            t.content.appendChild(old);
            var f = D2.createDocumentFragment();
            var xe = document.createElement('x-adopt-1170'); xe.id = 'in';
            D2.adoptNode(xe);
            f.appendChild(xe);
            events.length = 0;
            if (op === 'appendChild') t.content.appendChild(f);
            else if (op === 'replaceChild') t.content.replaceChild(f, old);
            else if (op === 'replaceWith') old.replaceWith(f);
            else if (op === 'replaceChildren') t.content.replaceChildren(f);
            else t.content.prepend(f, 'hi');
            var txtOk = op !== 'prepend2' || t.content.childNodes[1].ownerDocument === TDoc;
            return t.content.ownerDocument === TDoc &&
                   f.ownerDocument === D2 &&
                   xe.ownerDocument === TDoc &&
                   txtOk &&
                   events.join(',') === 'adopt:in:D2->TD(now=TD,conn=false)';
        })
    )JS").is_truthy());

    assert(js.eval(R"JS(
        var d = document.implementation.createHTMLDocument('t');
        var fHtml = TDoc.createDocumentFragment();
        var h = TDoc.createElement('html');
        fHtml.appendChild(h);
        d.replaceChild(fHtml, d.documentElement);

        var xd = document.implementation.createDocument('urn:x', 'old', null);
        xd.removeChild(xd.documentElement);
        var fXml = XMLD.createDocumentFragment();
        var nr = XMLD.createElementNS('urn:x', 'newroot');
        fXml.appendChild(nr);
        xd.replaceChildren(fXml);

        fHtml.ownerDocument === TDoc && h.ownerDocument === d && d.documentElement === h &&
        fXml.ownerDocument === XMLD && nr.ownerDocument === xd && xd.documentElement === nr
    )JS").is_truthy());

    // 6. MutationObserver batching, live Range clamping, script execution, re-entrant adoptedCallback, and validation errors.
    assert(js.eval(R"JS(
        ['appendChild', 'replaceChild', 'replaceChildren', 'replaceWith', 'append2'].every(function (op) {
            host.innerHTML = '<u></u>';
            var u = host.firstChild;
            var t = document.createElement('template');
            t.innerHTML = '<i>1</i><b>2</b>';
            var r = TDoc.createRange();
            r.selectNodeContents(t.content);
            var mo = new MutationObserver(function () {});
            mo.observe(t.content, { childList: true });
            mo.observe(host, { childList: true });
            if (op === 'appendChild') host.appendChild(t.content);
            else if (op === 'replaceChild') host.replaceChild(t.content, u);
            else if (op === 'replaceChildren') host.replaceChildren(t.content);
            else if (op === 'replaceWith') u.replaceWith(t.content);
            else host.append(t.content, '!');
            var recs = mo.takeRecords();
            var expAdded = op === 'append2' ? 3 : 2;
            var expRemoved = (op === 'appendChild' || op === 'append2') ? 0 : 1;
            var okNonEmpty = recs.length === 2 &&
                             recs[0].target === t.content && recs[0].addedNodes.length === 0 && recs[0].removedNodes.length === 2 &&
                             recs[1].target === host && recs[1].addedNodes.length === expAdded && recs[1].removedNodes.length === expRemoved &&
                             r.startContainer === t.content && r.startOffset === 0 && r.endContainer === t.content && r.endOffset === 0;

            var tEmpty = document.createElement('template');
            var moEmpty = new MutationObserver(function () {});
            moEmpty.observe(tEmpty.content, { childList: true });
            host.appendChild(tEmpty.content);
            return okNonEmpty && moEmpty.takeRecords().length === 0 && tEmpty.content.ownerDocument === TDoc;
        })
    )JS").is_truthy());

    assert(js.eval(R"JS(
        ['appendChild', 'replaceChild', 'replaceWith', 'replaceChildren', 'append2'].every(function (op) {
            window._saw1170 = '';
            reentrantProbe = '';
            host.innerHTML = '<i></i>';
            var u = host.firstChild;
            var t = document.createElement('template');
            window._frag1170 = t.content;
            var xe = document.createElement('x-adopt-1170'); xe.id = 'rx';
            xe._watchFrag = t.content;
            t.content.appendChild(xe);
            var s = TDoc.createElement('script');
            s.textContent = 'window._saw1170 = (window._frag1170.ownerDocument !== document) + ":" + window._frag1170.childNodes.length;';
            t.content.appendChild(s);
            if (op === 'appendChild') host.appendChild(t.content);
            else if (op === 'replaceChild') host.replaceChild(t.content, u);
            else if (op === 'replaceWith') u.replaceWith(t.content);
            else if (op === 'replaceChildren') host.replaceChildren(t.content);
            else host.append(t.content, '!');
            return window._saw1170 === 'true:0' && reentrantProbe === 'TD:TD' && t.content.ownerDocument === TDoc && t.content.childNodes.length === 1;
        })
    )JS").is_truthy());

    assert(js.eval(R"JS(
        var t = document.createElement('template');
        t.innerHTML = '<b>1</b><i>2</i>';
        var b = t.content.firstChild;
        var names = [];
        try { document.createTextNode('x').appendChild(t.content); } catch (e) { names.push(e.name); }
        try { host.insertBefore(t.content, document.createElement('span')); } catch (e) { names.push(e.name); }
        try { host.replaceChild(t.content, document.createElement('span')); } catch (e) { names.push(e.name); }
        try { D2.replaceChild(t.content, D2.documentElement); } catch (e) { names.push(e.name); }
        names.join(',') === 'HierarchyRequestError,NotFoundError,NotFoundError,HierarchyRequestError' &&
        t.content.childNodes.length === 2 &&
        t.content.ownerDocument === TDoc &&
        b.ownerDocument === TDoc
    )JS").is_truthy());
}
