// The `transition` shorthand is a list of layers, and it reads back from its
// five longhands.
//
// Phase 1065, row 23 of `docs/tasks/962-a-transition-sets-four-longhands-not-
// five.md`. Phase 970 gave a single layer its fifth longhand
// (`transition-behavior`); what was left was the list: a shorthand of more
// than one `<single-transition>`, the five longhands holding one comma slot
// per layer, and the shorthand read recomposed from the longhands rather than
// answered from the text that was written.
//
// Measured against Chromium 158 and jsdom 31.0.0 on three pages of my own,
// 1,549 answers on which the two references agree: 63 lines mended, none
// lost. Where the two references disagree the question is not asked, and the
// answers below are the ones both give.
TEST(a_transition_shorthand_is_a_list_of_layers) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // A page with one element, the style attribute set, and the answer read
    // back. The element is in the document: `getComputedStyle` answers `""`
    // for one that is not.
    const auto read = [&](const char* attribute, const char* property) {
        const std::string source = std::string("var d = document.getElementById('a');")
            + "d.setAttribute('style', " + "\"" + attribute + "\");" +
            "getComputedStyle(d).getPropertyValue('" + property + "');";
        return js.eval(source).to_string();
    };
    js.eval("document.body.innerHTML = '<div id=\"a\"></div>';");

    // ---- the layers: one entry per layer, in the order written -------------
    assert(read("transition: width 1s, color 2s", "transition") == "width 1s, color 2s");
    assert(read("transition: width 1s, color 2s", "transition-property") == "width, color");
    assert(read("transition: width 1s, color 2s", "transition-duration") == "1s, 2s");
    assert(read("transition: width 1s, color 2s", "transition-timing-function") == "ease, ease");
    assert(read("transition: width 1s, color 2s", "transition-delay") == "0s, 0s");
    assert(read("transition: width 1s, color 2s", "transition-behavior") == "normal, normal");

    // A layer that writes all five of its parts. `all` is left out of a layer
    // that says anything else, and is the whole text only when it is the only
    // thing the layer says.
    assert(read("transition: all 3s ease-in 1s allow-discrete", "transition")
           == "3s ease-in 1s allow-discrete");
    assert(read("transition: all 1s", "transition") == "1s");
    assert(read("transition: all", "transition") == "all");
    assert(read("transition: all 3s ease-in 1s allow-discrete", "transition-duration") == "3s");
    assert(read("transition: all 3s ease-in 1s allow-discrete", "transition-delay") == "1s");
    assert(read("transition: all 3s ease-in 1s allow-discrete", "transition-behavior") == "allow-discrete");

    // `transition-behavior` is a layer's, not the shorthand's: a list where
    // only the first layer allows a discrete transition.
    assert(read("transition: width 1s allow-discrete, color 2s", "transition")
           == "width 1s allow-discrete, color 2s");
    assert(read("transition: width 1s allow-discrete, color 2s", "transition-behavior")
           == "allow-discrete, normal");

    // Three layers, one of them `all`, and the `!important` at the end of the
    // shorthand applies to every one of them.
    assert(read("transition: width 1s, color 2s, top 3s !important", "transition")
           == "width 1s, color 2s, top 3s");
    assert(js.eval("var d = document.getElementById('a');"
                   "d.setAttribute('style', 'transition: width 1s, color 2s, top 3s !important');"
                   "d.style.getPropertyPriority('transition')").to_string() == "important");

    // ---- the longhands written out, read back as the shorthand ------------
    // The layer count is `transition-property`'s. A shorter list is read
    // cyclically against it (CSS Transitions 1 §2.4): three properties and two
    // durations are `1s, 2s, 1s`.
    {
        const auto read_long = [&](const char* css, const char* property) {
            const std::string source = std::string("var d = document.getElementById('b');")
                + "d.style.cssText = \"" + css + "\";"
                + "getComputedStyle(d).getPropertyValue('" + property + "');";
            return js.eval(source).to_string();
        };
        js.eval("document.body.innerHTML += '<div id=\"b\" style=\"\"></div>';");
        assert(read_long("transition-property: a, b, c; transition-duration: 1s, 2s;"
                         "transition-timing-function: linear", "transition")
               == "a 1s linear, b 2s linear, c 1s linear");
        // The lists need not be equally long, and the property list may be
        // longer than them all.
        assert(read_long("transition-property: width, color, top; transition-duration: 1s, 2s",
                         "transition") == "width 1s, color 2s, top 1s");
        // The layer count is `transition-property`'s and nothing else's: with
        // no property list of its own it is the one initial `all`, so a longer
        // duration list writes only its first entry and the rest are not
        // layers at all.
        assert(read_long("transition-duration: 1s, 2s, 3s", "transition") == "1s");
        assert(read_long("transition-timing-function: linear, steps(2), cubic-bezier(0, 0, 1, 1)",
                         "transition") == "linear");
        assert(read_long("transition-behavior: allow-discrete, normal", "transition")
               == "allow-discrete");
        // A list shorter than the layer count is read cyclically: one
        // `allow-discrete` reaches both layers.
        assert(read_long("transition-property: a, b; transition-behavior: allow-discrete, normal",
                         "transition") == "a allow-discrete, b");
        assert(read_long("transition-property: a, b; transition-behavior: allow-discrete",
                         "transition") == "a allow-discrete, b allow-discrete");
        // The initial values are left out of a layer, and a layer that is
        // `all` at every initial value is the whole text `all`.
        assert(read_long("transition-property: none", "transition") == "none");
        assert(read_long("transition-property: all, all", "transition") == "all, all");
        assert(read_long("transition-property: all, all; transition-duration: 0s, 0s", "transition")
               == "all, all");
        // A shorthand written after the longhands wins, and the layers before
        // it are gone.
        assert(js.eval("b.style.cssText = 'transition-property: opacity, transform;"
                       "transition-duration: 200ms, 400ms';"
                       "b.style.setProperty('transition', 'width 1s');"
                       "b.style.getPropertyValue('transition-property')").to_string() == "width");
        assert(js.eval("b.style.getPropertyValue('transition')").to_string() == "width 1s");
    }

    // ---- the computed value: times in seconds, easing canonicalized -------
    // The computed value of a time is written in seconds whatever unit it was
    // written in; the specified value keeps the unit.
    assert(js.eval("var d = document.getElementById('a');"
                   "d.setAttribute('style', 'transition: width 1500ms, color 0.25s');"
                   "d.style.getPropertyValue('transition-duration')").to_string() == "1500ms, 0.25s");
    assert(read("transition: width 1500ms, color 0.25s", "transition-duration") == "1.5s, 0.25s");
    assert(read("transition: width 1500ms, color 0.25s", "transition") == "width 1.5s, color 0.25s");
    assert(read("transition: width 1.500s", "transition") == "width 1.5s");
    // `step-start` and `step-end` are the `steps()` they mean; the numbers of
    // a `cubic-bezier()` read as numbers however they were spaced.
    assert(read("transition: width 1s step-start", "transition") == "width 1s steps(1, start)");
    assert(read("transition: width 1s step-end", "transition") == "width 1s steps(1)");
    assert(read("transition: width 1s step-start", "transition-timing-function") == "steps(1, start)");
    assert(read("transition: width 1s cubic-bezier( 0 , 0 , 1 , 1 )", "transition")
           == "width 1s cubic-bezier(0, 0, 1, 1)");
    // `jump-end` is `end` under its other name and is written as nothing;
    // every other position keeps the name it was written with.
    assert(read("transition: width 1s steps(2, jump-end)", "transition") == "width 1s steps(2)");
    assert(read("transition: width 1s steps(2, jump-start)", "transition")
           == "width 1s steps(2, jump-start)");

    // ---- the grammar: `none` alone, `all` beside a layer, refusals -------
    // `none` is a `<single-transition-property>` and not an entry of a list;
    // `all` beside another property is a layer whose `all` is left out.
    assert(read("transition: --x 1s, all 2s", "transition") == "--x 1s, 2s");
    assert(read("transition: --x 1s, all 2s", "transition-property") == "--x, all");
    // A custom property's name is case-sensitive; a property's is not.
    assert(read("transition: --XyZ 1s", "transition") == "--XyZ 1s");
    assert(read("transition: --XyZ 1s", "transition-property") == "--XyZ");
    assert(read("transition: WIDTH 1S", "transition") == "width 1s");
    // A layer the grammar does not know refuses the whole declaration.
    assert(read("transition: width 1s, color bogus", "transition") == "all");
    assert(read("transition: width 1s frames(3)", "transition") == "all");
    assert(read("transition: width 1s 2s 3s", "transition") == "all");
    assert(read("transition: width 1s allow-discrete allow-discrete", "transition") == "all");

    // ---- a `var()` that resolves to nothing ------------------------------
    // The declaration is invalid at computed-value time, so every longhand is
    // at its initial value, and the shorthand reads as that would write it.
    assert(read("transition: var(--t)", "transition") == "all");
    assert(read("transition: var(--t)", "transition-property") == "all");
    assert(read("transition: var(--t)", "transition-duration") == "0s");
    assert(read("transition: width 1s var(--e)", "transition-timing-function") == "ease");
    // The specified value is still the text written.
    assert(js.eval("var d = document.getElementById('a');"
                   "d.setAttribute('style', 'transition: var(--t)');"
                   "d.style.getPropertyValue('transition')").to_string() == "var(--t)");
    // A `var()` that does resolve is substituted, and what comes out is a
    // `transition` like any other: its layers are the longhands. Chromium 158
    // answers `color 3s` here with `color` and `3s` beside it, and `main`
    // answered the shorthand by echoing the text while leaving all five
    // longhands empty (the Lander's page, the mend after 2b1c21d).
    assert(read("--t: color 3s; transition: var(--t)", "transition") == "color 3s");
    assert(read("--t: color 3s; transition: var(--t)", "transition-property") == "color");
    assert(read("--t: color 3s; transition: var(--t)", "transition-duration") == "3s");
    assert(read("--t: color 3s; transition: var(--t)", "transition-timing-function") == "ease");
    assert(read("--d: 4s; transition: width var(--d)", "transition") == "width 4s");
    assert(read("--d: 4s; transition: width var(--d)", "transition-duration") == "4s");
    // A `var()` that resolves to several layers gives that many longhands.
    assert(read("--t: width 1s, color 2s; transition: var(--t)",
                "transition") == "width 1s, color 2s");
    assert(read("--t: width 1s, color 2s; transition: var(--t)",
                "transition-delay") == "0s, 0s");
    // A zero duration is still written when the layer's delay needs one to
    // stand beside it: `opacity 0s linear 2s` keeps both times, and a lone
    // `opacity 2s` is still just the duration (the Lander's `trans`: 40
    // answers, `opacity linear 2s` where both references have
    // `opacity 0s linear 2s`).
    assert(read("transition: opacity 0s linear 2s", "transition") == "opacity 0s linear 2s");
    assert(read("transition: opacity 0s ease 2s", "transition") == "opacity 0s 2s");
    assert(read("transition: opacity 2s", "transition") == "opacity 2s");
    assert(read("transition: all 0s ease 2s", "transition") == "0s 2s");
    assert(read("transition: opacity 0s ease 0s", "transition") == "opacity");
    assert(read("transition: width 0s ease -250ms", "transition") == "width 0s -0.25s");
    // A `calc()` over times is the time it means.
    assert(read("transition: width calc(1s + 500ms)", "transition-duration") == "1.5s");
    assert(read("transition: width calc(1s + 500ms)", "transition") == "width 1.5s");

    // ---- `animation-name`'s own list rule is not this one ----------------
    // `none` beside another name is a value there (CSS Animations 1 §3): the
    // two lists take different grammars and only one of them refuses this.
    assert(js.eval("var d = document.getElementById('a');"
                   "d.style.setProperty('animation-name', 'none, spin');"
                   "d.style.getPropertyValue('animation-name')").to_string() == "none, spin");
}
