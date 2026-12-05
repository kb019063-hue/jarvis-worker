// Phase 817, finding 817: `all` resets nothing.
//
// CSS Cascade 5 §2: `all` sets every property it covers -- everything but
// `direction` and `unicode-bidi` -- to the value the keyword names. Until this
// phase the engine accepted the declaration, reflected it through
// `getComputedStyle`, and changed not one property: an element whose rule said
// `margin-top: 5px; color: #123456; display: flex` kept all three under
// `all: initial`.
//
// The expected values are jsdom 31.0.0 and Chromium 158.0.0, which agree on
// every assertion here. Phase 806's differential measured them: the twenty
// ledger lines these tests cover are the `all:` questions it could not answer,
// and `make diff-computed` now agrees where it used to say 193.
//
// Two halves. The read-back path (`getComputedStyle`) and the layout path
// (`LayoutBox`) sit on different resolvers, and a page's box is placed by the
// layout one, so a fix in either alone leaves the two disagreeing about the
// same element.
TEST(all_resets_the_properties_it_covers) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>817</title><style>"
        // The three properties the differential asks, each with a rule that
        // sets all of them, and then `all` in the style attribute.
        "#a { margin-top: 5px; color: #123456; display: flex }"
        "#b { margin-top: 5px; color: #123456; display: flex }"
        "#c { margin-top: 5px; color: #123456; display: flex }"
        // Source order within one block: the declaration written after `all`
        // wins again, and the one written before it does not.
        "#d { margin-top: 5px; display: flex }"
        "#e { margin-top: 5px; display: flex }"
        // `all` covers a shorthand's longhands too, and a property the rule
        // never named at all.
        "#f { border-top: 4px solid red; padding-left: 3px }"
        "</style></head><body>"
        // An inherited property under each keyword, with a parent that sets it.
        "<div id=p style='color: #00ff00; margin-top: 9px'>"
        "<span id=n1 style='all: initial'></span>"
        "<span id=n2 style='all: inherit'></span>"
        "</div>"
        "<div id=a style='all: initial'></div>"
        "<div id=b style='all: unset'></div>"
        "<div id=c style='all: revert'></div>"
        "<div id=d style='all: unset;margin-top:11px;display:block'></div>"
        "<div id=e style='margin-top:11px;display:block;all:unset'></div>"
        "<div id=f style='all:initial'></div>"
        "</body></html>");
    js.notify_document_loaded();
    auto cs = [&](const char* id, const char* property) {
        return js.eval(std::string("getComputedStyle(document.getElementById('") + id + "')).getPropertyValue('" +
                       property + "')")
            .to_string();
    };

    // ---- 1. `all: initial` is the initial value of everything it covers ----
    // Non-inherited: `margin-top` 0, `display` the initial `inline`. Inherited:
    // `color` is the initial black, *not* the parent's green, which is what
    // separates `initial` from `inherit`.
    assert(cs("a", "margin-top") == "0px");
    assert(cs("a", "color") == "rgb(0, 0, 0)");
    assert(cs("a", "display") == "inline");

    // ---- 2. `all: unset` is initial for a non-inherited property ----------
    assert(cs("b", "margin-top") == "0px");
    assert(cs("b", "display") == "inline");

    // ---- 3. `all: inherit` takes the parent's value, inherited or not -----
    // `color` is inherited so it comes from `#p`; `display` is not inherited,
    // but `inherit` asks for the parent's value anyway: `div` is `block`.
    assert(cs("n2", "color") == "rgb(0, 255, 0)");
    assert(cs("n2", "display") == "block");
    assert(cs("n2", "margin-top") == "9px");
    // ...and `initial` does not, on the same parent, which is the pair that
    // catches a fix that computes one value for all three keywords.
    assert(cs("n1", "color") == "rgb(0, 0, 0)");
    assert(cs("n1", "display") == "inline");

    // ---- 4. source order is the cascade's first rule ---------------------
    // `margin-top: 11px` is written after the `all`, so it wins; `#e`'s is
    // written before it, so it loses. The differential's own two answers.
    assert(cs("d", "margin-top") == "11px");
    assert(cs("d", "display") == "block");
    assert(cs("d", "color") == "rgb(0, 0, 0)");
    assert(cs("e", "margin-top") == "0px");
    assert(cs("e", "display") == "inline");

    // ---- 5. it reaches the longhands of a shorthand ----------------------
    // `border-top` sets `border-top-width`; `all` covers it like any longhand.
    assert(cs("f", "border-top-width") == "0px");
    assert(cs("f", "border-top-style") == "none");
    assert(cs("f", "padding-left") == "0px");

    // ---- 6. `revert` in an author rule is the initial value --------------
    // There is no user sheet to revert to here, so CSS Cascade 5 §3.3's
    // `revert` lands on the initial value, exactly as `initial` does.
    assert(cs("c", "margin-top") == "0px");
    assert(cs("c", "display") == "inline");

    // ---- 7. `all` reaches the layout resolver too ------------------------
    // The read-back path above and the layout path are two resolvers, and a
    // page is *placed* by the layout one. This test stays on the read-back
    // path because `getBoundingClientRect` needs a laid-out viewport that this
    // harness gives no page (it answered zeroes for every box, measured). The
    // layout half is the CLI check recorded in the phase document:
    // `#g { margin-top: 30px; height: 10px }` with `all: initial` lays out at
    // `8,8,784,0`, and the same box without it at `8,30,784,10`.
}
