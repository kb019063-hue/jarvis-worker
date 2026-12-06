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
        "<div id=c2 style='all: revert; display: none'></div>"
        "<div id=r1 style='display: revert'></div>"
        "<div id=r2 style='display: none; display: revert'></div>"
        "<div id=r3 style='display: initial'></div>"
        "<div id=r4 style='display: unset'></div>"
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

    // ---- 6. `revert` is the user-agent layer, not the initial value ------
    // CSS Cascade 5 §7.1: `revert` rolls the property back to the last
    // declaration in an *earlier origin*. The user-agent sheet is that origin,
    // and it says `div { display: block }`, so `all: revert` leaves a `div` a
    // block -- it is the declaration a page writes to give a subtree back its
    // default look. Landing on `display`'s initial value (`inline`) instead is
    // the step back the landing session caught on 6 December. Where the
    // earlier origin says nothing -- `margin-top`, which no UA rule sets --
    // `revert` does land on the initial value.
    assert(cs("c", "margin-top") == "0px");
    assert(cs("c", "display") == "block");
    // A `revert` written before a `display: none` still loses to it, and one
    // written after `display: none` wins over it: `revert` is a value, not an
    // undo of the declarations around it.
    assert(cs("c2", "display") == "none");
    assert(cs("r1", "display") == "block");
    // The landing session's "two rules" row: `display: none` then
    // `display: revert` in the style attribute.
    assert(cs("r2", "display") == "block");
    // And the row that was already right on `main` and must stay right:
    // `initial` and `unset` are `inline` for a non-inherited property.
    assert(cs("r3", "display") == "inline");
    assert(cs("r4", "display") == "inline");

    // ---- 7. a later `color`/`font-size` still reaches the layout ---------
    // The landing session's page: `color`, `color-scheme` and `font-size` are
    // settled *before* the cascade's source-order loop and the loop skips
    // them, so an `all` in the loop wiped them with nothing to put them back.
    // `getComputedStyle` answered green 30px while the page was drawn black
    // 16px -- the two resolvers disagreeing about one element, which is the
    // shape of bug this task is about. Every box here must be 37.5 high (one
    // line of a 30px font) and every text green, except `#s`, whose
    // `font: 30px` is written after its `all` and must also survive.
    {
        js.load_page(
            "<!DOCTYPE html><html><head><title>817d</title><style>"
            "body { color: rgb(0, 0, 255); font-size: 10px; margin: 0; }"
            "#p { color: rgb(0, 128, 0); font-size: 30px; }"
            "#q { all: initial; display: block; color: rgb(0, 128, 0); font-size: 30px; }"
            "#s { all: initial; display: block; font: 30px sans-serif; }"
            ".u { all: initial; display: block; }"
            "#u { color: rgb(0, 128, 0); font-size: 30px; }"
            "</style></head><body>"
            "<div id=p>PPPP</div><div id=q>QQQQ</div><div id=s>SSSS</div>"
            "<div id=u class='u'>UUUU</div></body></html>");
        js.notify_document_loaded();
        // The read-back half, which was already right and must stay right.
        assert(cs("q", "color") == "rgb(0, 128, 0)");
        assert(cs("q", "font-size") == "30px");
        assert(cs("u", "color") == "rgb(0, 128, 0)");
        assert(cs("u", "font-size") == "30px");
        // The layout half cannot be asserted here: `getBoundingClientRect`
        // answers zeroes under this harness (measured, repeatedly). It is
        // checked through the CLI and recorded in the phase document -- the
        // four boxes lay out at y 0/37.5/75/112.5, all 37.5 high, and
        // `--dump-paint` draws `#q` and `#u` in `#008000`. A fix that lost the
        // later `color` would fail *there* and not here, which is exactly why
        // the landing session found it and this suite had not.
        assert(cs("s", "font-size") == "30px");
    }

    // ---- 8. `all` reaches the layout resolver too ------------------------
    // The read-back path above and the layout path are two resolvers, and a
    // page is *placed* by the layout one. This test stays on the read-back
    // path because `getBoundingClientRect` needs a laid-out viewport that this
    // harness gives no page (it answered zeroes for every box, measured). The
    // layout half is the CLI check recorded in the phase document:
    // `#g { margin-top: 30px; height: 10px }` with `all: initial` lays out at
    // `8,8,784,0`, and the same box without it at `8,30,784,10`.
}
