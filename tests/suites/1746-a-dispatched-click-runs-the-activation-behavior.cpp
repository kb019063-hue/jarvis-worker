// Phase 1746, finding 1746: a click the page made itself runs the same activation
// behaviour as a click the browser made, and the disabled attribute is not part of it.
//
// Twenty-eight rows of three files were listed under one word,
// `form-activation-on-dispatched-click`, and the word named the test rather than the cause —
// finding 1746. A dispatched click on a checkbox already ran the engine's activation
// machinery; what it hit on the way was a `disabled` filter that DOM does not have, a
// cancellation that read the element's type after a listener had changed it, a `<details>`
// whose attribute flipped with no `toggle` event, and a submit or reset that was delivered
// to an ancestor form. The dispatch gate itself asked whether the event carried a `button`
// *field*, which every `MouseEvent` has by default, so it agreed with the rule by accident;
// it is now the rule DOM writes, keyed on the interface.
//
// Three more rules were folded into that word, and each is its own line here:
//
//   - DOM's dispatch has no step that reads the `disabled` attribute. HTML asks the
//     *user agent* not to fire a click at a disabled control, and `Element.click()`
//     has that early return; a dispatched click reaches the activation whatever the
//     attribute says, and a control disabled *during* the click's own listeners is
//     filtered then, where the activation actually runs.
//   - The pre-click steps record what the element was. A listener may write
//     `checkbox.type = "date"` and cancel the event; the cancellation belongs to the
//     type that was clicked, which is why the radio in the same file must not keep the
//     checkedness it stole before the morph.
//   - A form's submission and reset are its own. HTML forbids a form inside a form and
//     a script can build one anyway, so the shared test does; the event still travels
//     to the body, the document and the window, but a second form on the way up is not
//     a listener for it. The same file's details rows needed the other half of
//     activation: toggling `<details>` queues a `toggle` ToggleEvent as a task, and the
//     engine was changing the attribute and saying nothing.
//
// What is NOT here, because the engine cannot do it yet: the second half of HTML's
// "navigate to a javascript: URL". A `javascript:` link runs its script in its own
// document's realm — which is what the anchor sentence below holds — but a script whose
// value is a string is meant to replace the document, and there is no top-level loader
// to ask. docs/phases/1746-…md says so rather than leaving it implied.

TEST(a_dispatched_click_runs_the_activation_behavior) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body><script>
    window.__r = [];
    function record(label, value) { window.__r.push(label + '=' + value); }
    const dump = document.body;

    // --- the interface is the brand, not a field the shell fills in -----------
    var a = dump.appendChild(document.createElement('input')); a.type = 'checkbox';
    a.dispatchEvent(new MouseEvent('click'));
    var b = dump.appendChild(document.createElement('input')); b.type = 'checkbox';
    b.dispatchEvent(new Event('click'));
    var c = dump.appendChild(document.createElement('input')); c.type = 'checkbox';
    c.dispatchEvent(new PointerEvent('click'));
    record('kind', [a.checked, b.checked, c.checked].join(','));

    // --- disabled: dispatch activates, click() does not ----------------------
    var d = dump.appendChild(document.createElement('input')); d.type = 'checkbox'; d.disabled = true;
    d.dispatchEvent(new MouseEvent('click'));
    var e = dump.appendChild(document.createElement('input')); e.type = 'radio'; e.disabled = true;
    e.dispatchEvent(new MouseEvent('click'));
    var f = dump.appendChild(document.createElement('input')); f.type = 'checkbox'; f.disabled = true;
    f.click();
    var g = dump.appendChild(document.createElement('input')); g.type = 'checkbox'; g.disabled = true;
    g.dispatchEvent(new MouseEvent('click', {bubbles: true}));
    g.checked = false;
    g.click();
    record('disabled', [d.checked, e.checked, f.checked, g.checked].join(','));

    // --- a canceled click gives the change back ------------------------------
    var h = dump.appendChild(document.createElement('input')); h.type = 'checkbox';
    h.onclick = function (ev) { ev.preventDefault(); };
    h.dispatchEvent(new MouseEvent('click', {cancelable: true}));
    var i = dump.appendChild(document.createElement('input')); i.type = 'checkbox'; i.disabled = true;
    i.onclick = function (ev) { ev.preventDefault(); };
    i.dispatchEvent(new MouseEvent('click', {cancelable: true}));
    record('canceled', [h.checked, i.checked].join(','));

    // --- the type the pre-click steps saw, not the one a listener left -------
    var j = dump.appendChild(document.createElement('input')); j.type = 'checkbox';
    j.onclick = function (ev) { j.type = 'date'; ev.preventDefault(); };
    j.dispatchEvent(new MouseEvent('click', {cancelable: true}));
    var box = dump.appendChild(document.createElement('div'));
    var k1 = box.appendChild(document.createElement('input')); k1.type = 'radio'; k1.name = 'g1746';
    var k2 = box.appendChild(document.createElement('input')); k2.type = 'radio'; k2.name = 'g1746';
    k2.checked = true;
    k1.onclick = function (ev) { k1.type = 'date'; ev.preventDefault(); };
    k1.dispatchEvent(new MouseEvent('click', {cancelable: true}));
    record('morph', [j.checked, k1.checked, k2.checked].join(','));

    // --- a control disabled by its own click listener submits nothing --------
    window.__acts = [];
    var form = dump.appendChild(document.createElement('form'));
    form.onsubmit = function () { window.__acts.push('form'); return false; };
    var sub = form.appendChild(document.createElement('input')); sub.type = 'submit';
    sub.onclick = function () { sub.disabled = true; };
    sub.dispatchEvent(new MouseEvent('click', {cancelable: true}));
    record('disabledDuring', window.__acts.join('|') || 'none');

    // --- a submit button that morphed out of submit submits nothing ----------
    window.__acts2 = [];
    var form2 = dump.appendChild(document.createElement('form'));
    form2.onsubmit = function () { window.__acts2.push('form2'); return false; };
    var morph = form2.appendChild(document.createElement('input')); morph.type = 'checkbox';
    morph.onclick = function () { morph.type = 'submit'; morph.disabled = true; };
    morph.dispatchEvent(new MouseEvent('click', {cancelable: true}));
    record('morphedSubmit', window.__acts2.join('|') || 'none');

    // --- a form nested in a form keeps its submission and its reset to itself -
    window.__seen = [];
    var outer = dump.appendChild(document.createElement('form'));
    outer.onsubmit = function () { window.__seen.push('outer-submit'); return false; };
    outer.onreset = function () { window.__seen.push('outer-reset'); };
    var inner = outer.appendChild(document.createElement('form'));
    inner.onsubmit = function () { window.__seen.push('inner-submit'); return false; };
    inner.onreset = function () { window.__seen.push('inner-reset'); };
    document.body.addEventListener('submit', function () { window.__seen.push('body-submit'); });
    document.body.addEventListener('reset', function () { window.__seen.push('body-reset'); });
    var innerButton = inner.appendChild(document.createElement('button')); innerButton.type = 'submit';
    innerButton.click();
    record('nestedSubmit', window.__seen.join('|'));
    window.__seen = [];
    var innerReset = inner.appendChild(document.createElement('input')); innerReset.type = 'reset';
    innerReset.click();
    record('nestedReset', window.__seen.join('|'));
    record('resetEvent', [typeof ResetEvent, innerReset.form === inner, outer.contains(inner)].join('|'));

    // --- <summary> toggles its details, and the details says so as a task ----
    window.__toggles = [];
    var details = dump.appendChild(document.createElement('details'));
    details.addEventListener('toggle', function (ev) {
        window.__toggles.push(ev.constructor.name + '/' + ev.oldState + '/' + ev.newState + '/' + ev.bubbles);
    });
    var summary = details.appendChild(document.createElement('summary'));
    summary.click();
    record('toggleSync', [details.open, window.__toggles.length].join('|'));
    var summary2 = details.querySelector('summary');
    summary2.click();
    record('toggleClosed', [details.open, window.__toggles.length].join('|'));

    // --- which of two nested javascript: links runs -------------------------
    window.__href = 'none';
    document.body.addEventListener('hashchange', function () { window.__href += '+hash'; });
    var link = dump.appendChild(document.createElement('a'));
    link.href = 'javascript:window.__href="outer"';
    var child = link.appendChild(document.createElement('a'));
    child.href = 'javascript:window.__href="child"';
    child.dispatchEvent(new MouseEvent('click', {bubbles: true}));
    record('jsUrl', [window.__href, location.href === document.baseURI || !/#/.test(location.href)].join('|'));

    // --- a label forwards to its control, but not to a disabled one ---------
    var label = dump.appendChild(document.createElement('label'));
    var off = label.appendChild(document.createElement('input')); off.type = 'checkbox'; off.disabled = true;
    label.dispatchEvent(new MouseEvent('click'));
    var label2 = dump.appendChild(document.createElement('label'));
    var on = label2.appendChild(document.createElement('input')); on.type = 'checkbox';
    label2.dispatchEvent(new MouseEvent('click'));
    record('label', [off.checked, on.checked].join(','));
    </script></body></html>)html");

    // The toggle event is queued as a task, so it is not there until the loop runs.
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));

    const std::string log = js.eval("window.__r.join('\\n')").to_string();
    auto find = [&log](const std::string& label) {
        const std::string head = label + "=";
        size_t at = log.find(head);
        assert(at != std::string::npos);
        size_t end = log.find('\n', at);
        return log.substr(at + head.size(), (end == std::string::npos ? log.size() : end) - at - head.size());
    };

    // A MouseEvent and a PointerEvent carry the activation behaviour; an Event does not.
    assert(find("kind") == "true,false,true");
    // The dispatched click reaches a disabled control; `click()` and a control the page
    // re-disabled between the two calls do not.
    assert(find("disabled") == "true,true,false,false");
    // A canceled click gives its change back, disabled or not.
    assert(find("canceled") == "false,false");
    // A listener that changed the type cannot leave the change behind: the morphed
    // checkbox is unchecked again, and the radio that was checked before stays so.
    assert(find("morph") == "false,false,true");
    // A control disabled while its own click is going round submits nothing, and a
    // control that became a disabled submit button in the same breath submits nothing.
    assert(find("disabledDuring") == "none");
    assert(find("morphedSubmit") == "none");
    // One form answered, and the body still heard the event travel.
    assert(find("nestedSubmit") == "inner-submit|body-submit");
    // and the same for its reset, which is what the eight rows of the shared file that
    // this rule needed were about: a reset is not canceled by the form's handler, so a
    // rule about cancellation would not have reached it.
    assert(find("nestedReset") == "inner-reset|body-reset");
    // ResetEvent is the interface HTML names for it, and its form is the form that reset.
    assert(find("resetEvent") == "function|true|true");
    // The attribute changes during the click; the event comes after, as a task, and it
    // does not bubble.
    assert(find("toggleSync") == "true|0");
    // Nothing has arrived yet at either reading: the event is a task, and the two clicks
    // ran inside one script. What the loop holds afterwards is the next line.
    assert(find("toggleClosed") == "false|0");
    assert(js.eval("window.__toggles.join(',')").to_string()
           == "ToggleEvent/closed/open/false,ToggleEvent/open/closed/false");
    // Only the innermost link's javascript: URL ran, and the document kept its address.
    assert(find("jsUrl") == "child|true");
    // A label forwards a click to its control unless that control is disabled.
    assert(find("label") == "false,true");
}
