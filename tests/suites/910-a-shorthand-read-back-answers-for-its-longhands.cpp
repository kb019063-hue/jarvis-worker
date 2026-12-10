// Phase 910, finding 910: `transition`, `place-items` and `background` set
// longhands that `getComputedStyle` read back as "". The stylesheet and the
// `style` attribute kept the shorthand as one entry, and a longhand with no
// entry of its own was answered "unknown", which reads as nothing. A
// shorthand sets every longhand it covers, so each one has an answer: the one
// the shorthand gives it, or its initial value where the shorthand leaves it
// out. A later longhand still wins over the shorthand.
//
// The expected values are the CSS values of each longhand: `transition` sets
// the four transition longhands (CSS Transitions 1 §2.4), `place-items` sets
// align-items and justify-items (CSS Box Alignment 3 §6), and `background`
// sets its longhands with their initial values (CSS Backgrounds 3 §2.3).
TEST(a_shorthand_read_back_answers_for_its_longhands) {
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var sheet = document.createElement('style');
        sheet.textContent =
            '#r1 { transition: opacity 1s; }' +
            '#r2 { place-items: start end; }' +
            '#r3 { background: #123456; }' +
            '#r4 { background: no-repeat url(x.png); background-color: red; }' +
            '#r5 { background: url(x.png) red; background-color: blue; }' +
            '#r6 { transition-duration: 2s; transition: opacity 1s; }';
        document.body.appendChild(sheet);
        var ids = ['i1', 'i2', 'i3', 'r1', 'r2', 'r3', 'r4', 'r5', 'r6'];
        var inline = {
            i1: 'transition: opacity 1s',
            i2: 'place-items: center',
            i3: 'background: #123456'
        };
        for (var i = 0; i < ids.length; i++) {
            var el = document.createElement('div');
            el.id = ids[i];
            if (inline[ids[i]]) el.setAttribute('style', inline[ids[i]]);
            document.body.appendChild(el);
        }
        function read(id, property) {
            return getComputedStyle(document.getElementById(id)).getPropertyValue(property);
        }
    )JS");

    struct Case {
        const char* id;
        const char* property;
        const char* expected;
    };
    const Case cases[] = {
        // `transition: opacity 1s`, inline and from a rule.
        {"i1", "transition-property", "opacity"},
        {"i1", "transition-duration", "1s"},
        {"i1", "transition-timing-function", "ease"},
        {"i1", "transition-delay", "0s"},
        {"r1", "transition-property", "opacity"},
        {"r1", "transition-duration", "1s"},
        {"r1", "transition-timing-function", "ease"},
        {"r1", "transition-delay", "0s"},
        // `place-items`: one value sets both axes; two set them in order.
        {"i2", "align-items", "center"},
        {"i2", "justify-items", "center"},
        {"r2", "align-items", "start"},
        {"r2", "justify-items", "end"},
        // `background: #123456` leaves its other longhands at their initial values.
        {"i3", "background-repeat", "repeat"},
        {"i3", "background-image", "none"},
        {"i3", "background-color", "rgb(18, 52, 86)"},
        {"r3", "background-repeat", "repeat"},
        {"r3", "background-image", "none"},
        // A longhand written after the shorthand wins, and the rest still
        // answers for the longhands the shorthand sets. A url is read back as
        // the absolute address it resolves to (Phase 963; the page's base is
        // https://example.test/).
        {"r4", "background-image", "url(\"https://example.test/x.png\")"},
        {"r4", "background-repeat", "no-repeat"},
        {"r4", "background-color", "rgb(255, 0, 0)"},
        // A colour written after the shorthand is the one `background` reads,
        // and a shorthand written after a longhand overrides it.
        {"r5", "background", "rgb(0, 0, 255) url(\"https://example.test/x.png\") repeat scroll 0% 0% / auto padding-box border-box"},
        {"r5", "background-color", "rgb(0, 0, 255)"},
        {"r6", "transition-duration", "1s"},
        {"r6", "transition-property", "opacity"},
    };

    std::string failures;
    for (const Case& c : cases) {
        const std::string script = std::string("read('") + c.id + "', '" + c.property + "')";
        const std::string got = js.eval(script).to_string();
        if (got != c.expected) {
            failures += std::string(c.id) + " " + c.property + ": got [" + got + "], the standard says [" +
                        c.expected + "]\n";
        }
    }
    // The shorthand's longhands are in the `style` object, two for place-items.
    const std::string length = js.eval("String(document.getElementById('i2').style.length)").to_string();
    if (length != "2") failures += "i2 style.length: got " + length + ", the standard says 2\n";
    if (!failures.empty()) std::cerr << failures;
    assert(failures.empty());
}
