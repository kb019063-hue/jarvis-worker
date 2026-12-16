// Phase 1111, finding 1111: a connected element in a document with no
// browsing context has the same empty computed declaration as a detached
// element. Chromium 158 is the oracle (tests/dom/1111-windowless.*).
TEST(computed_style_tracks_a_documents_browsing_context) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function eq(label, got, expected) {
            if (String(got) !== String(expected)) failures.push(label + ': ' + got + ' != ' + expected);
        }
        function empty(label, s) {
            eq(label + ' margin', s.marginLeft, '');
            eq(label + ' display', s.display, '');
            eq(label + ' color', s.getPropertyValue('color'), '');
            eq(label + ' custom', s.getPropertyValue('--x'), '');
            eq(label + ' priority', s.getPropertyPriority('margin-left'), '');
            eq(label + ' length', s.length, 0);
            eq(label + ' item', s.item(0), '');
            eq(label + ' text', s.cssText, '');
        }
        function make(d) {
            var st = d.createElement('style');
            st.textContent = 'div { margin-left: 9px; --x: abc } div::before { content: "x"; margin-left: 7px }';
            d.head.appendChild(st);
            var e = d.createElement('div'); e.style.color = 'red'; d.body.appendChild(e);
            return e;
        }
        var detached = document.createElement('div'); detached.style.marginLeft = '2px';
        empty('disconnected', getComputedStyle(detached));
        var doc = document.implementation.createHTMLDocument('x'), el = make(doc);
        eq('created view', doc.defaultView, null);
        var live = getComputedStyle(el), pseudo = getComputedStyle(el, '::before');
        empty('created', live); empty('created pseudo', pseudo);
        var thrown = '';
        try { live.setProperty('color', 'red'); } catch(e) { thrown = e.name; }
        eq('empty declaration stays read-only', thrown, 'NoModificationAllowedError');
        el.style.marginLeft = '24px'; empty('mutated', live);
        document.body.appendChild(el);
        eq('adopted live margin', live.marginLeft, '24px');
        eq('adopted live display', live.display, 'block');
        eq('adopted fresh margin', getComputedStyle(el).marginLeft, '24px');
        doc.body.appendChild(el); empty('returned live', live); empty('returned pseudo', pseudo);
        var parsed = new DOMParser().parseFromString('<html><head></head><body></body></html>', 'text/html');
        eq('parsed view', parsed.defaultView, null); empty('parsed', getComputedStyle(make(parsed)));
        var frame = document.createElement('iframe'); document.body.appendChild(frame);
        var fd = frame.contentDocument, fw = frame.contentWindow, fe = make(fd);
        var fs = getComputedStyle(fe);
        eq('frame attached margin', fs.marginLeft, '9px');
        eq('frame attached custom', fs.getPropertyValue('--x'), 'abc');
        frame.remove();
        // The frame realm's dead document wrapper currently answers
        // undefined for defaultView, a separate pre-existing lifetime bug.
        empty('frame removed live', fs); empty('frame removed fresh', getComputedStyle(fe));
        document.body.appendChild(fe);
        eq('frame element adopted live', fs.marginLeft, '0px');
        eq('frame element adopted display', fs.display, 'block');
        eq('frame element adopted custom', fs.getPropertyValue('--x'), '');
    )JS");
    auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
