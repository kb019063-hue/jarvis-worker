// Phase 974, finding 974: a shadow is written back as a canonical shadow —
// the review of the row docs/tasks/962-a-shadows-value-keeps-its-written-text.md.
// Both jsdom 31.0.0 and Chromium 158..0 write a valid `box-shadow` back as a
// canonical shadow of their own: the colour first in the form a colour is
// written back as, every length in its own canonical text, `inset` last, one
// entry per comma layer. Every value below was measured in both references;
// the two agree on each field pinned here, and this engine now writes the
// same text at every write path — `setProperty`, `cssText`, the `style`
// attribute and the camel accessor. What the two disagree on is listed at
// the end and is not graded.
TEST(a_shadow_is_written_back_as_a_canonical_shadow) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval("var d = document.createElement('div'); document.body.appendChild(d);");

    auto clear = [&]() { js.eval("d.style.cssText = ''; d.removeAttribute('style');"); };
    auto set = [&](const std::string& value) {
        js.eval("d.style.setProperty('box-shadow', '" + value + "');");
    };
    auto value = [&]() { return js.eval("d.style.getPropertyValue('box-shadow')").to_string(); };
    auto css_text = [&]() { return js.eval("d.style.cssText").to_string(); };

    // The canonical form, measured: the colour first (a keyword stays its
    // lowercase keyword; anything else is written back the way a colour is
    // written back — `#f00`, `#ff0000`, `rgb(255,0,0)`, `RGB(255, 0, 0)`,
    // `hsl(0, 100%, 50%)` are all `rgb(255, 0, 0)`), lengths in x, y, blur,
    // spread order (`0` is `0px`, `-0px` is `0px`, `2PX` is `2px`, a `calc()`
    // folds and sorts its terms but keeps its text where it cannot fold), and
    // `inset` last. A layer with no colour keeps none.
    struct Shape {
        const char* written;
        const char* canonical;
    };
    for (const Shape& shape : {
             // The four shapes of the row's note, and the entry with four
             // lengths and `inset`.
             Shape{"0 0 2px red", "red 0px 0px 2px"},
             Shape{"red 0 0 2px", "red 0px 0px 2px"},
             Shape{"0 0 2px 3px red", "red 0px 0px 2px 3px"},
             Shape{"inset 0 0 2px red", "red 0px 0px 2px inset"},
             Shape{"0 0 2px red inset", "red 0px 0px 2px inset"},
             Shape{"1px 2px 3px 4px red inset", "red 1px 2px 3px 4px inset"},
             Shape{"INSET 0 0 2px red", "red 0px 0px 2px inset"},
             // No colour: none is invented.
             Shape{"0 0 2px", "0px 0px 2px"},
             Shape{"0 0 2px inset", "0px 0px 2px inset"},
             // A colour is written back the way a colour is written back.
             Shape{"#f00 0 0 2px", "rgb(255, 0, 0) 0px 0px 2px"},
             Shape{"0 0 2px #f00", "rgb(255, 0, 0) 0px 0px 2px"},
             Shape{"0 0 2px #F00", "rgb(255, 0, 0) 0px 0px 2px"},
             Shape{"0 0 2px #ff0000", "rgb(255, 0, 0) 0px 0px 2px"},
             Shape{"0 0 2px rgb(255, 0, 0)", "rgb(255, 0, 0) 0px 0px 2px"},
             Shape{"0 0 2px rgb(255,0,0)", "rgb(255, 0, 0) 0px 0px 2px"},
             Shape{"0 0 2px RGB(255, 0, 0)", "rgb(255, 0, 0) 0px 0px 2px"},
             Shape{"0 0 2px rgb( 255 , 0 , 0 )", "rgb(255, 0, 0) 0px 0px 2px"},
             Shape{"0 0 2px rgb(0 0 255)", "rgb(0, 0, 255) 0px 0px 2px"},
             Shape{"0 0 2px RED", "red 0px 0px 2px"},
             Shape{"0 0 2px blue", "blue 0px 0px 2px"},
             Shape{"0 0 2px #00f", "rgb(0, 0, 255) 0px 0px 2px"},
             Shape{"0 0 2px transparent", "transparent 0px 0px 2px"},
             Shape{"0 0 2px rgba(255, 0, 0, 0.5)", "rgba(255, 0, 0, 0.5) 0px 0px 2px"},
             Shape{"0 0 2px rgba(255, 0, 0, 0.50)", "rgba(255, 0, 0, 0.5) 0px 0px 2px"},
             Shape{"0 0 2px rgba(255, 0, 0, 50%)", "rgba(255, 0, 0, 0.5) 0px 0px 2px"},
             Shape{"0 0 2px rgba(0, 0, 255, 1)", "rgb(0, 0, 255) 0px 0px 2px"},
             Shape{"0 0 2px hsl(0, 100%, 50%)", "rgb(255, 0, 0) 0px 0px 2px"},
             Shape{"0 0 2px hsla(240, 100%, 50%, 0.5)", "rgba(0, 0, 255, 0.5) 0px 0px 2px"},
             Shape{"0 0 2px #00000000", "rgba(0, 0, 0, 0) 0px 0px 2px"},
             Shape{"0 0 2px #0000ffcc", "rgba(0, 0, 255, 0.8) 0px 0px 2px"},
             // Lengths: `0` is `0px`, `-0px` is `0px`, a unit is lowercase, a
             // decimal number keeps its value, and a negative offset stays.
             Shape{"0 0 2PX red", "red 0px 0px 2px"},
             Shape{"0 0 2em red", "red 0px 0px 2em"},
             Shape{"0 0 2rem red", "red 0px 0px 2rem"},
             Shape{"0.5px 0.5px 0.5px red", "red 0.5px 0.5px 0.5px"},
             Shape{"0 -0px 2px red", "red 0px 0px 2px"},
             Shape{"0 -1px 2px red", "red 0px -1px 2px"},
             // A `calc()` folds and sorts what it can, keeps its text where it
             // cannot, and a `var()` inside keeps the whole value as written.
             Shape{"0 0 calc( 2px ) red", "red 0px 0px calc(2px)"},
             Shape{"0 0 CALC(2px) red", "red 0px 0px calc(2px)"},
             Shape{"0 0 calc(2px + 1px) red", "red 0px 0px calc(3px)"},
             Shape{"0 0 calc(2px * 2) red", "red 0px 0px calc(4px)"},
             Shape{"0 0 calc(2px + 1em) red", "red 0px 0px calc(1em + 2px)"},
             Shape{"0 0 calc(var(--x)) red", "0 0 calc(var(--x)) red"},
             // One entry per comma layer, each canonical, the layers joined
             // with a comma and one space.
             Shape{"0 0 2px red, 1px 1px 3px blue", "red 0px 0px 2px, blue 1px 1px 3px"},
             Shape{"0 0 2px red , 1px 1px 3px blue", "red 0px 0px 2px, blue 1px 1px 3px"},
             Shape{"0 0 2px rgb(255, 0, 0), inset 0 0 2px",
                   "rgb(255, 0, 0) 0px 0px 2px, 0px 0px 2px inset"},
             // `none` is `none`.
             Shape{"none", "none"},
         }) {
        clear();
        set(shape.written);
        assert(value() == shape.canonical);
        assert(css_text() == std::string("box-shadow: ") + shape.canonical + ";");
        clear();
        js.eval("d.style.cssText = 'box-shadow:' + '" + std::string(shape.written) + "';");
        assert(value() == shape.canonical);
        clear();
        js.eval("d.setAttribute('style', 'box-shadow:' + '" + std::string(shape.written) + "');");
        assert(value() == shape.canonical);
        clear();
        js.eval("d.style.boxShadow = '" + std::string(shape.written) + "';");
        assert(value() == shape.canonical);
    }

    // The `style` attribute keeps the text a page wrote to the attribute
    // itself, in both references and here; it is the declarations written
    // through a style object that give the attribute its canonical text.
    clear();
    js.eval("d.setAttribute('style', 'box-shadow:0 0 2px red');");
    assert(js.eval("d.getAttribute('style')").to_string() == "box-shadow:0 0 2px red");
    assert(value() == "red 0px 0px 2px");
    clear();
    set("0 0 2px red");
    assert(js.eval("d.getAttribute('style')").to_string() == "box-shadow: red 0px 0px 2px;");

    // The grammar both references hold: one length, a percentage, five
    // lengths, a second colour, a second `inset` and a negative blur are
    // refused (Phase 962's row keeps the whole table); a refusal writes
    // nothing, so the text above stays as it was written by the last write.
    for (const char* refused : {"7px", "0 0 2px red 1px 2px", "0 0 2px red blue",
                               "0 0 2px red inset inset", "0 0 -2px red", "0 0 2px 50%"}) {
        clear();
        set(refused);
        assert(css_text().empty());
        assert(js.eval("d.style.length").to_string() == "0");
    }

    // Not graded, because the two references disagree (measured):
    // - the third length written `0`: jsdom drops it (`0 0 0 red` is
    //   `red 0px 0px`) and Chromium keeps it (`red 0px 0px 0px`);
    // - `currentcolor` in a shadow: jsdom drops the token (`0px 0px 2px`) and
    //   Chromium writes it first (`currentcolor 0px 0px 2px`);
    // - the computed value and `length` of a shadow (jsdom answers five
    //   longhands for one layer, Chromium one).
    //
    // Agreed, and left to its own row: the text of an accepted `transition`,
    // `animation` or `transform` value of the base spelling
    // (docs/tasks/962-a-transition-animation-or-transform-value-is-stored.md).
}
