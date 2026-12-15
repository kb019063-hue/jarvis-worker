// Phase 1128, finding 1128: CSSOM's computed declaration serializes as an
// empty cssText, without emptying its live values or changing writable styles.
// Chromium 158 and jsdom 31: tests/dom/1128-computed-csstext.{html,js}.
TEST(computed_declarations_have_empty_css_text) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head><style id=sheet>"
                 ".target { color: rgb(1, 2, 3); margin-left: 9px }"
                 ".target::before { content: 'before'; color: rgb(4, 5, 6) }"
                 "</style></head><body><div id=target class=target style='padding-left:7px'></div></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function eq(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        var el = document.getElementById('target'), live = getComputedStyle(el);
        var before = getComputedStyle(el, '::before');
        eq('computed cssText', live.cssText, '');
        eq('computed pseudo cssText', before.cssText, '');
        eq('color kept', live.color, 'rgb(1, 2, 3)');
        eq('margin kept', live.getPropertyValue('margin-left'), '9px');
        eq('listed entries kept', live.length > 0, true);
        var thrown = '';
        try { live.cssText = 'color: red'; } catch(e) { thrown = e.name; }
        eq('computed cssText setter refuses', thrown, 'NoModificationAllowedError');
        eq('failed setter did not change color', live.color, 'rgb(1, 2, 3)');
        el.style.color = 'rgb(7, 8, 9)'; el.style.marginLeft = '12px';
        eq('live cssText after change', live.cssText, '');
        eq('live pseudo cssText after change', before.cssText, '');
        eq('live color after change', live.color, 'rgb(7, 8, 9)');
        eq('live margin after change', live.marginLeft, '12px');
        el.remove(); eq('disconnected cssText', live.cssText, '');
        eq('disconnected property', live.color, '');
        document.body.appendChild(el); eq('reconnected cssText', live.cssText, '');
        eq('reconnected property', live.color, 'rgb(7, 8, 9)');
        var detached = document.createElement('div'); detached.style.color = 'red';
        eq('detached cssText', getComputedStyle(detached).cssText, '');
        var d = document.implementation.createHTMLDocument('x'), e = d.createElement('div');
        e.style.color = 'red'; d.body.appendChild(e); var adopted = getComputedStyle(e);
        eq('windowless cssText', adopted.cssText, ''); document.body.appendChild(e);
        eq('adopted cssText', adopted.cssText, ''); eq('adopted color', adopted.color, 'rgb(255, 0, 0)');
        d.body.appendChild(e); eq('returned cssText', adopted.cssText, '');
        var svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
        svg.setAttribute('style', 'color: red'); document.body.appendChild(svg);
        eq('svg cssText', getComputedStyle(svg).cssText, '');
        var host = document.createElement('div'); document.body.appendChild(host);
        var inner = document.createElement('span'); inner.style.color = 'red';
        host.attachShadow({mode:'open'}).appendChild(inner);
        eq('shadow cssText', getComputedStyle(inner).cssText, '');
        var frame = document.createElement('iframe'); document.body.appendChild(frame);
        var child = frame.contentDocument.createElement('div'); child.style.color = 'red';
        frame.contentDocument.body.appendChild(child);
        eq('frame own cssText', frame.contentWindow.getComputedStyle(child).cssText, '');
        var parentStyle = getComputedStyle(child); eq('frame parent cssText', parentStyle.cssText, '');
        var ownStyle = frame.contentWindow.getComputedStyle(child);
        var cssTextGetter = Object.getOwnPropertyDescriptor(CSSStyleDeclaration.prototype, 'cssText').get;
        eq('borrowed getter computed', cssTextGetter.call(ownStyle), '');
        frame.remove(); eq('removed frame parent cssText', parentStyle.cssText, '');
        eq('borrowed getter of dead frame declaration', cssTextGetter.call(ownStyle), '');
        var invalid = ''; try { cssTextGetter.call({}); } catch(e) { invalid = e.name; }
        eq('illegal receiver still refused', invalid, 'TypeError');
        var inline = document.createElement('div').style; eq('inline empty', inline.cssText, '');
        inline.cssText = 'color: red; margin-left: 3px;';
        eq('inline assigned', inline.cssText, 'color: red; margin-left: 3px;');
        eq('borrowed getter inline', cssTextGetter.call(inline), 'color: red; margin-left: 3px;');
        inline.setProperty('color', 'blue', 'important');
        eq('inline mutated', inline.cssText, 'color: blue !important; margin-left: 3px;');
        var rule = document.getElementById('sheet').sheet.cssRules[0].style;
        eq('rule initial', rule.cssText, 'color: rgb(1, 2, 3); margin-left: 9px;');
        rule.cssText = 'color: red; margin-left: 3px;';
        eq('rule assigned', rule.cssText, 'color: red; margin-left: 3px;');
        rule.setProperty('color', 'blue', 'important');
        eq('rule mutated', rule.cssText, 'color: blue !important; margin-left: 3px;');
        thrown = ''; try { live.setProperty('color', 'red'); } catch(e) { thrown = e.name; }
        eq('computed method refuses', thrown, 'NoModificationAllowedError');
    )JS");
    auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
