// Phase 962, finding 962: a vendor-prefixed property is routed to its base
// and its value is checked — the full review of the row
// docs/tasks/814-a-vendor-prefix-gets-past-the-guard.md. A prefixed name is
// admitted only where it names a property this engine has: it is routed to
// the base where one exists and the value is checked as that base property's
// grammar, or refused like an unknown property. Every value below was
// measured in jsdom 31.0.0 and Chromium 158.0.0; the two agree on each field
// pinned here. What they disagree on, and what they agree on but this fix
// leaves open, is listed at the end with the task that closes it.
TEST(a_vendor_prefixed_property_is_routed_and_checked) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval("var d = document.createElement('div'); document.body.appendChild(d);");

    auto clear = [&]() { js.eval("d.style.cssText = '';"); };
    auto set = [&](const std::string& property, const std::string& value) {
        js.eval("d.style.setProperty('" + property + "', '" + value + "');");
    };
    auto value = [&](const std::string& property) {
        return js.eval("d.style.getPropertyValue('" + property + "')").to_string();
    };
    auto computed = [&](const std::string& property) {
        return js.eval("getComputedStyle(d).getPropertyValue('" + property + "')").to_string();
    };
    auto length = [&]() { return js.eval("d.style.length").to_string(); };
    auto css_text = [&]() { return js.eval("d.style.cssText").to_string(); };
    auto empty = [&]() { return css_text().empty() && length() == "0"; };

    // The admission table. A name neither reference accepts for any value is
    // not a property here either, and the write is refused exactly like an
    // unknown one — `setProperty` of it changes nothing, whatever the value.
    // (`el.style.MozAppearance = 'none'` is an expando in both references,
    // and becomes one here: the camel accessor stands for no property.)
    struct Refused {
        const char* name;
        const char* value;
    };
    for (const Refused& entry : {
             Refused{"-moz-appearance", "button"}, Refused{"-moz-appearance", "7px"},
             Refused{"-moz-user-select", "text"}, Refused{"-moz-user-select", "7px"},
             Refused{"-moz-box-shadow", "0 0 2px red"}, Refused{"-moz-box-shadow", "7px"},
             Refused{"-moz-border-radius", "5px"}, Refused{"-moz-border-radius", "7px"},
             Refused{"-ms-flex", "1"}, Refused{"-ms-flex", "7px"},
             Refused{"-ms-transform", "none"}, Refused{"-ms-transform", "7px"},
             Refused{"-webkit-overflow-scrolling", "touch"}, Refused{"-webkit-overflow-scrolling", "7px"},
             Refused{"-webkit-margin-collapse", "collapse"}, Refused{"-webkit-margin-collapse", "7px"},
             Refused{"-webkit-border-top-radius", "5px"}, Refused{"-webkit-border-left-radius", "5px"},
             Refused{"-webkit-border-bottom-radius", "5px"}, Refused{"-webkit-border-right-radius", "5px"},
             // `-webkit-user-modify` takes `read-write` and `read-only` in
             // Chromium and nothing at all in jsdom, so only the refusal of a
             // value both refuse is graded.
             Refused{"-webkit-user-modify", "bogus"},
         }) {
        clear();
        set(entry.name, entry.value);
        assert(empty());
        assert(value(entry.name).empty());
    }

    // The row's regression check: `-webkit-box-shadow: 7px` fails exactly as
    // `box-shadow: 7px` does — the same unchanged block for either spelling.
    clear();
    set("box-shadow", "7px");
    assert(empty());
    clear();
    set("-webkit-box-shadow", "7px");
    assert(empty());
    assert(value("box-shadow").empty());

    // ...and so does every other routed alias, because the value is checked
    // as the base property's grammar for both spellings alike.
    for (const Refused& entry : {
             Refused{"user-select", "7px"}, Refused{"-webkit-user-select", "7px"},
             Refused{"text-size-adjust", "5px"}, Refused{"-webkit-text-size-adjust", "5px"},
             Refused{"appearance", "7px"}, Refused{"-webkit-appearance", "7px"},
             Refused{"-webkit-border-radius", "bogus"}, Refused{"-webkit-border-top-left-radius", "bogus"},
         }) {
        clear();
        set(entry.name, entry.value);
        assert(empty());
    }

    // A routed alias serialises under the base name and reads back through
    // both spellings. The four corner radii were missing from the routing
    // entirely (their writes were refused as unknown names).
    for (const char* corner : {"top-left", "top-right", "bottom-left", "bottom-right"}) {
        const std::string base = std::string("border-") + corner + "-radius";
        const std::string alias = std::string("-webkit-") + base;
        clear();
        set(alias, "5px");
        assert(css_text() == base + ": 5px;");
        assert(value(base) == "5px");
        assert(value(alias) == "5px");
        assert(computed(base) == "5px");
    }

    clear();
    set("-webkit-user-select", "text");
    assert(css_text() == "user-select: text;");
    assert(value("user-select") == "text");
    assert(value("-webkit-user-select") == "text");
    assert(computed("user-select") == "text");

    clear();
    set("-webkit-text-size-adjust", "auto");
    assert(css_text() == "text-size-adjust: auto;");
    assert(value("text-size-adjust") == "auto");
    clear();
    set("-webkit-text-size-adjust", "none");
    assert(css_text() == "text-size-adjust: none;");
    clear();
    set("-webkit-text-size-adjust", "100%");
    assert(css_text() == "text-size-adjust: 100%;");

    clear();
    set("-webkit-appearance", "button");
    assert(css_text() == "appearance: button;");
    assert(value("appearance") == "button");

    clear();
    set("-webkit-border-radius", "5px");
    assert(css_text() == "border-radius: 5px;");
    assert(length() == "4");
    assert(value("border-radius") == "5px");

    clear();
    set("-webkit-transform", "rotate(2deg)");
    assert(css_text() == "transform: rotate(2deg);");

    clear();
    set("-webkit-transition-delay", "1s");
    assert(css_text() == "transition-delay: 1s;");
    assert(value("transition-delay") == "1s");
    assert(computed("transition-delay") == "1s");

    // `box-shadow`'s own grammar is what the routed spelling is checked
    // against: `none` is taken and serialised as `none` in both references,
    // and `<shadow>#` takes two to four lengths, one colour and one `inset`
    // in any order, a comma list, a negative offset or spread — and refuses
    // one length, a percentage, five lengths, a second colour, a second
    // `inset` and a negative blur. What a *valid* shadow comes back as is
    // excluded (task docs/tasks/962-a-shadows-value-keeps-its-written-text.md).
    clear();
    set("-webkit-box-shadow", "none");
    assert(css_text() == "box-shadow: none;");
    assert(value("box-shadow") == "none");
    for (const char* shadow : {"7px", "0 0 2% red", "0 0 2px 3px 4px red", "red 0 0 2px blue",
                               "inset 0 0 2px red inset", "0 0 -2px red"}) {
        clear();
        set("box-shadow", shadow);
        assert(empty());
        clear();
        set("-webkit-box-shadow", shadow);
        assert(empty());
        assert(value("box-shadow").empty());
    }
    for (const char* shadow : {"0 0 red", "-2px 0 2px red", "0 -2px 2px red", "0 0 2px -3px red",
                               "0 0 calc(2px) red", "0 0 2px red, 0 0 3px blue"}) {
        clear();
        set("-webkit-box-shadow", shadow);
        // Both spellings read the one shadow; only the text is ungraded.
        assert(value("box-shadow") == value("-webkit-box-shadow"));
        assert(!value("box-shadow").empty());
    }

    // The four `-webkit-` names that are properties of their own keep their
    // prefix and take the grammar both references give them.
    clear();
    set("-webkit-text-fill-color", "currentcolor");
    assert(css_text() == "-webkit-text-fill-color: currentcolor;");
    assert(value("-webkit-text-fill-color") == "currentcolor");
    assert(computed("-webkit-text-fill-color") == "rgb(0, 0, 0)");
    clear();
    set("-webkit-text-fill-color", "bogus");
    assert(empty());

    for (const char* orient : {"vertical", "inline-axis", "block-axis", "inherit"}) {
        clear();
        set("-webkit-box-orient", orient);
        assert(css_text() == std::string("-webkit-box-orient: ") + orient + ";");
        assert(value("-webkit-box-orient") == orient);
    }
    for (const char* bad : {"5", "bogus"}) {
        clear();
        set("-webkit-box-orient", bad);
        assert(empty());
    }

    // `-webkit-line-clamp`: `none` and an integer from one up. (jsdom writes
    // the accepted name back as `line-clamp: N -webkit-legacy` and gives it
    // three longhands where Chromium gives one, so the serialised text and
    // `length` of an accepted clamp are ungraded; the read and the refusals
    // are what both agree on.)
    clear();
    set("-webkit-line-clamp", "3");
    assert(value("-webkit-line-clamp") == "3");
    assert(!value("-webkit-line-clamp").empty());
    clear();
    set("-webkit-line-clamp", "none");
    assert(css_text() == "-webkit-line-clamp: none;");
    assert(value("-webkit-line-clamp") == "none");
    for (const char* bad : {"0", "-1", "2.5", "bogus", "7px"}) {
        clear();
        set("-webkit-line-clamp", bad);
        assert(empty());
        assert(value("-webkit-line-clamp").empty());
    }

    // `-webkit-tap-highlight-color`: a colour. (jsdom refuses the property
    // entirely and Chromium takes it, so only the refusals both give are
    // graded.)
    for (const char* bad : {"bogus", "7px"}) {
        clear();
        set("-webkit-tap-highlight-color", bad);
        assert(empty());
        assert(value("-webkit-tap-highlight-color").empty());
    }

    // Excluded, and why. A field the two references disagree on cannot be
    // graded at all; what they agree on but this fix leaves open names the
    // task that closes it.
    //
    // References disagree (ungraded):
    // - the serialised text and `length` of an accepted `-webkit-line-clamp`
    //   (jsdom: `line-clamp: 3 -webkit-legacy`, three longhands; Chromium:
    //   `-webkit-line-clamp: 3`, one), and its computed value after
    //   `inherit`;
    // - every value of `-webkit-tap-highlight-color` but the refusals
    //   (jsdom refuses the name; Chromium keeps it) and of
    //   `-webkit-user-modify` but `bogus`;
    // - the text of an accepted `animation` (jsdom `1s spin`, Chromium
    //   `1s ease 0s 1 normal none running spin`), `transform`'s computed
    //   form (`rotate(2deg)` against a matrix), `text-size-adjust`'s computed
    //   `none` (`none` against `100%`), and `box-shadow`'s `length` and
    //   computed form (five layers' worth against one).
    //
    // Agreed, and left to their own rows:
    // - a valid shadow's text: `0 0 2px red` is written back `red 0px 0px
    //   2px` by both references and echoed as written here
    //   (docs/tasks/962-a-shadows-value-keeps-its-written-text.md);
    // - `transition`'s fifth longhand: `transition: all 1s` sets
    //   `transition-behavior: normal` alongside the four in both references,
    //   which `length` 5 and `transition: all 1s allow-discrete` show
    //   (docs/tasks/962-a-transition-sets-four-longhands-not-five.md);
    // - the computed value of a `-webkit-` property of its own: `initial`
    //   and `inherit` answer `horizontal` and `rgb(0, 0, 0)` in both
    //   references where this answers the empty string, and `inline-axis`
    //   and `block-axis` compute to `horizontal` and `vertical`
    //   (docs/tasks/962-a-computed-webkit-property-value-is-not-mapped.md);
    // - a transition, animation or transform value of the base spelling that
    //   both references refuse (`transition: 7px`, `animation: 7px`,
    //   `transform: 7px` and the transition and animation longhands) is
    //   stored here; the routed spelling fails the same way, which is all
    //   this row promises
    //   (docs/tasks/962-a-transition-animation-or-transform-value-is-stored.md).
}
