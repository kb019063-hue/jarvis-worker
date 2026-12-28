// Phase 837, finding 837: a declaration whose value misses its grammar is refused.
//
// CSSOM §6.6.1 does not add a declaration whose value fails its property's
// grammar. `width: content` was borrowing a keyword from `flex-basis`, the flex
// shorthand stored any token it had not classified as a number or length as its
// basis, and `text-decoration-line` had no grammar rule at all. Both jsdom
// 31.0.0 and Chromium 158.0.0 refuse these values; each must leave the style
// map unchanged, while the legal `flex-basis: content`, CSS Text Decoration 4
// error-line keywords, and text-decoration shorthand still work.
TEST(a_value_the_property_grammar_does_not_take_is_not_stored) {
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
    auto length = [&]() { return js.eval("d.style.length").to_string(); };
    auto css_text = [&]() { return js.eval("d.style.cssText").to_string(); };

    // `content` belongs to flex-basis, not width. An invalid write to an empty
    // declaration block adds no entry and does not even create the style attr.
    set("width", "content");
    assert(value("width").empty());
    assert(length() == "0");
    assert(css_text().empty());
    assert(js.eval("d.hasAttribute('style')").to_string() == "false");

    // A refused replacement leaves the old declaration intact. The same
    // keyword remains legal when written to the property whose grammar takes it.
    set("width", "12px");
    set("width", "content");
    assert(value("width") == "12px");
    assert(length() == "1");

    // Width/height take intrinsic-size keywords; offsets and margins do not.
    // In particular, `content` is not accepted by the whole shared property
    // family merely because flex-basis takes it.
    for (const char* property : {"height", "margin-top", "top"}) {
        clear();
        set(property, "content");
        assert(value(property).empty());
        assert(length() == "0");
    }
    clear();
    set("height", "min-content");
    assert(value("height") == "min-content");
    assert(length() == "1");
    clear();
    set("margin-top", "min-content");
    assert(value("margin-top").empty());
    assert(length() == "0");
    clear();
    set("top", "fit-content");
    assert(value("top").empty());
    assert(length() == "0");

    clear();
    set("flex-basis", "content");
    assert(value("flex-basis") == "content");
    assert(length() == "1");

    // The shorthand's parsed basis must pass through flex-basis's grammar too;
    // an invalid shorthand does not replace any of its existing longhands.
    clear();
    set("flex", "display");
    assert(value("flex").empty());
    assert(value("flex-basis").empty());
    assert(length() == "0");
    assert(css_text().empty());
    set("flex", "1 1 content");
    assert(value("flex-basis") == "content");
    set("flex", "1 1 display");
    assert(value("flex-basis") == "content");

    // The longhand takes line keywords, not a shorthand's style and color
    // tokens. Its valid multi-keyword grammar is still accepted, as is the
    // shorthand that assigns those tokens to three different longhands.
    clear();
    set("text-decoration-line", "underline dotted red");
    assert(value("text-decoration-line").empty());
    assert(length() == "0");
    assert(css_text().empty());
    set("text-decoration-line", "OVERLINE underline");
    // Both references write the lines in their canonical order, whatever
    // order they were written in (Phase 933's review).
    assert(value("text-decoration-line") == "underline overline");
    clear();
    set("text-decoration-line", "spelling-error");
    assert(value("text-decoration-line") == "spelling-error");
    clear();
    set("text-decoration-line", "grammar-error");
    assert(value("text-decoration-line") == "grammar-error");
    clear();
    set("text-decoration", "underline dotted red");
    assert(value("text-decoration-line") == "underline");
    assert(value("text-decoration-style") == "dotted");
    assert(!css_text().empty());
}
