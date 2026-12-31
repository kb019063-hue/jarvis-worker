// Phase 1582, finding 1582: `object-position` keeps a negative offset, and the
// far-edge fold reaches a percentage inside a `calc()`.
//
// Phase 1552 taught `object-position` to read back a position instead of the
// author's words. Two shapes were left wrong, both of them of the same kind: a
// value Chromium keeps was refused, and a value it folds was folded halfway.
//
//   1. Every component was canonicalised through `normalize_value("width", …)`
//      and a width cannot be less than nothing, so `-10px -20%` -- which is a
//      position to Chromium and was one to `main` -- was no declaration here.
//   2. A far edge was folded by writing `100% - <the offset>` as text, which
//      leaves a `%` inside a `calc()` unfolded: `right calc(10px + 5%) bottom
//      4px` computed `calc(100% - calc(5% + 10px))` where Chromium 158 computes
//      `calc(95% - 10px)`. The same fold turned `right -10px` into
//      `calc(100% - -10px)` instead of `calc(100% + 10px)`.
//
// Measured against Chromium 158.0.0 on 29 December 2026 through
// `tools/watch/chrome.sh`: a `div` in a page, `object-position` set to each
// value below, then read back twice. The table is the answer:
//
//   written                              the declaration                    the computed value
//   -10px -20%                           `-10px -20%`                       `-10px -20%`
//   -10px                                `-10px center`                     `-10px 50%`
//   -10px center                         `-10px center`                     `-10px 50%`
//   -25%                                 `-25% center`                      `-25% 50%`
//   10px -20%                            `10px -20%`                        `10px -20%`
//   -10px 20px                           `-10px 20px`                       `-10px 20px`
//   0 -20%                               `0px -20%`                         `0px -20%`
//   -0px -20%                            `0px -20%`                         `0px -20%`
//   left -20% top -10px                  `left -20% top -10px`              `-20% -10px`
//   right -10px                          `right -10px`                      `100% -10px`
//   right -10px bottom -20px             `right -10px bottom -20px`         `calc(100% + 10px) calc(100% + 20px)`
//   right -20% bottom -20px              `right -20% bottom -20px`          `120% calc(100% + 20px)`
//   right 0 bottom -20%                  `right 0px bottom -20%`            `100% 120%`
//   right calc(10px + 5%)                `right calc(5% + 10px)`            `100% calc(5% + 10px)`
//   calc(10px + 5%)                      `calc(5% + 10px) center`           `calc(5% + 10px) 50%`
//   right calc(10px + 5%) bottom 4px     `right calc(5% + 10px) bottom 4px` `calc(95% - 10px) calc(100% - 4px)`
//   bottom calc(10px + 5%) right 4px     `right 4px bottom calc(5% + 10px)` `calc(100% - 4px) calc(95% - 10px)`
//   right calc(10% + 5px) bottom 0       `right calc(10% + 5px) bottom 0px` `calc(90% - 5px) 100%`
//   right calc(50% - 10px) top 0         `right calc(50% - 10px) top 0px`   `calc(50% + 10px) 0px`
//   right calc(-10px) bottom 0           `right calc(-10px) bottom 0px`     `calc(100% + 10px) 100%`
//   right calc(-10px + 5%) bottom 0      `right calc(5% - 10px) bottom 0px` `calc(95% + 10px) 100%`
//   left calc(10px + 5%) top 0           `left calc(5% + 10px) top 0px`     `calc(5% + 10px) 0px`
//   top -10px        (refused) nothing   `50% 50%`   (a vertical keyword with no horizontal one)
//   bottom -20%      (refused) nothing   `50% 50%`
//   left -10px top   (refused) nothing   `50% 50%`   (three words)
//   -10px -20px 30px (refused) nothing   `50% 50%`
//
// The same answers come from a stylesheet declaration, `setProperty` and a
// `style` attribute.
TEST(object_position_keeps_a_negative_offset) {
    TestPage page;
    page.js.load_page(
        "<!doctype html><html><head><style>"
        "#s1 { object-position: -10px -20%; }"
        "#s2 { object-position: right calc(10px + 5%) bottom 4px; }"
        "</style></head><body>"
        "<div id=\"s1\">a</div><div id=\"s2\">b</div>"
        "</body></html>");
    page.js.notify_document_loaded();
    page.js.eval(
        // A value written on a `div` of its own, read back the two ways a page
        // can read it: `declared` is `el.style`, `computed` is
        // `getComputedStyle`.
        "var probeTarget = document.createElement('div');"
        "document.body.appendChild(probeTarget);"
        "function probe(value) {"
        "  probeTarget.style.cssText = '';"
        "  probeTarget.style.objectPosition = value;"
        "  return JSON.stringify(probeTarget.style.getPropertyValue('object-position')) + ' ' +"
        "         JSON.stringify(getComputedStyle(probeTarget).objectPosition);"
        "}"
        // The two doors that do not go through the `el.style` setter.
        "function setProperty(value) {"
        "  probeTarget.style.cssText = '';"
        "  probeTarget.style.setProperty('object-position', value);"
        "  return JSON.stringify(probeTarget.style.getPropertyValue('object-position')) + ' ' +"
        "         JSON.stringify(getComputedStyle(probeTarget).objectPosition);"
        "}"
        "function attribute(value) {"
        "  probeTarget.style.cssText = '';"
        "  probeTarget.setAttribute('style', 'object-position: ' + value);"
        "  return JSON.stringify(probeTarget.style.getPropertyValue('object-position')) + ' ' +"
        "         JSON.stringify(getComputedStyle(probeTarget).objectPosition);"
        "}"
        // An element of the page's own stylesheet: the declaration is the
        // sheet's, so only the computed value is this element's to read.
        "function styled(id) {"
        "  return JSON.stringify(document.getElementById(id).style.getPropertyValue('object-position')) + ' ' +"
        "         JSON.stringify(getComputedStyle(document.getElementById(id)).objectPosition);"
        "}");

    // ---- 1. A negative offset is a length like any other ------------------
    // An offset is a `<length-percentage>` (CSS Values 3 §8.1): it may be less
    // than nothing, and Chromium keeps the value it was given. The engine
    // refused every one of these, because a width may not be negative.
    assert(page.js.eval("probe('-10px -20%')").to_string() == "\"-10px -20%\" \"-10px -20%\"");
    assert(page.js.eval("probe('-10px 20px')").to_string() == "\"-10px 20px\" \"-10px 20px\"");
    assert(page.js.eval("probe('10px -20%')").to_string() == "\"10px -20%\" \"10px -20%\"");
    // A lone one takes the horizontal axis, written `center`-filled and
    // computed `50%` vertically -- exactly as a positive one does.
    assert(page.js.eval("probe('-10px')").to_string() == "\"-10px center\" \"-10px 50%\"");
    assert(page.js.eval("probe('-25%')").to_string() == "\"-25% center\" \"-25% 50%\"");
    assert(page.js.eval("probe('-10px center')").to_string() == "\"-10px center\" \"-10px 50%\"");
    // A zero is written the way a zero is written anywhere: `-0px` is `0px`
    // and a bare `0` is `0px`.
    assert(page.js.eval("probe('0 -20%')").to_string() == "\"0px -20%\" \"0px -20%\"");
    assert(page.js.eval("probe('-0px -20%')").to_string() == "\"0px -20%\" \"0px -20%\"");
    // A near edge keeps its own signed offset in the two-edge form.
    assert(page.js.eval("probe('left -20% top -10px')").to_string() ==
           "\"left -20% top -10px\" \"-20% -10px\"");

    // ---- 2. A far edge of a negative offset -------------------------------
    // The fold is `100%` minus the offset, and minus a negative is plus: the
    // engine used to write `calc(100% - -10px)`.
    assert(page.js.eval("probe('right -10px bottom -20px')").to_string() ==
           "\"right -10px bottom -20px\" \"calc(100% + 10px) calc(100% + 20px)\"");
    assert(page.js.eval("probe('right -20% bottom -20px')").to_string() ==
           "\"right -20% bottom -20px\" \"120% calc(100% + 20px)\"");
    assert(page.js.eval("probe('right 0 bottom -20%')").to_string() ==
           "\"right 0px bottom -20%\" \"100% 120%\"");
    // The two-value form is not the fold: `right -10px` is the horizontal
    // keyword and a vertical offset, so the offset stays where it was written.
    assert(page.js.eval("probe('right -10px')").to_string() == "\"right -10px\" \"100% -10px\"");

    // ---- 3. A far edge's fold reaches a percentage inside a `calc()` ------
    // 100% minus `calc(10px + 5%)` is `calc(95% - 10px)`: the subtraction goes
    // through the calc() and folds its terms, which is what Chromium answers.
    assert(page.js.eval("probe('right calc(10px + 5%) bottom 4px')").to_string() ==
           "\"right calc(5% + 10px) bottom 4px\" \"calc(95% - 10px) calc(100% - 4px)\"");
    assert(page.js.eval("probe('bottom calc(10px + 5%) right 4px')").to_string() ==
           "\"right 4px bottom calc(5% + 10px)\" \"calc(100% - 4px) calc(95% - 10px)\"");
    // A subtracted term is negated, sign and all: `calc(50% - 10px)` under a
    // far edge is `calc(50% + 10px)`, and `calc(-10px + 5%)` -- written
    // `calc(5% - 10px)` -- is `calc(95% + 10px)`.
    assert(page.js.eval("probe('right calc(50% - 10px) top 0')").to_string() ==
           "\"right calc(50% - 10px) top 0px\" \"calc(50% + 10px) 0px\"");
    assert(page.js.eval("probe('right calc(-10px + 5%) bottom 0')").to_string() ==
           "\"right calc(5% - 10px) bottom 0px\" \"calc(95% + 10px) 100%\"");
    assert(page.js.eval("probe('right calc(10% + 5px) bottom 0')").to_string() ==
           "\"right calc(10% + 5px) bottom 0px\" \"calc(90% - 5px) 100%\"");
    assert(page.js.eval("probe('right calc(-10px) bottom 0')").to_string() ==
           "\"right calc(-10px) bottom 0px\" \"calc(100% + 10px) 100%\"");
    // A near edge is not folded at all: its calc() is kept as written.
    assert(page.js.eval("probe('left calc(10px + 5%) top 0')").to_string() ==
           "\"left calc(5% + 10px) top 0px\" \"calc(5% + 10px) 0px\"");
    // And a calc() the fold never sees keeps the form it was stored in.
    assert(page.js.eval("probe('right calc(10px + 5%)')").to_string() ==
           "\"right calc(5% + 10px)\" \"100% calc(5% + 10px)\"");
    assert(page.js.eval("probe('calc(10px + 5%)')").to_string() ==
           "\"calc(5% + 10px) center\" \"calc(5% + 10px) 50%\"");

    // ---- 4. What is still no position is still refused --------------------
    // Letting a negative through must not let a bad shape through: a vertical
    // keyword with no horizontal one before it, three words, and a two-edge
    // pair missing an axis are no declaration, as they were not before.
    assert(page.js.eval("probe('top -10px')").to_string() == "\"\" \"50% 50%\"");
    assert(page.js.eval("probe('bottom -20%')").to_string() == "\"\" \"50% 50%\"");
    assert(page.js.eval("probe('left -10px top')").to_string() == "\"\" \"50% 50%\"");
    assert(page.js.eval("probe('-10px -20px 30px')").to_string() == "\"\" \"50% 50%\"");

    // ---- 5. The other doors say the same thing ----------------------------
    assert(page.js.eval("setProperty('right calc(50% - 10px) top 0')").to_string() ==
           "\"right calc(50% - 10px) top 0px\" \"calc(50% + 10px) 0px\"");
    assert(page.js.eval("attribute('-10px -20%')").to_string() == "\"-10px -20%\" \"-10px -20%\"");
    assert(page.js.eval("styled('s1')").to_string() == "\"\" \"-10px -20%\"");
    assert(page.js.eval("styled('s2')").to_string() == "\"\" \"calc(95% - 10px) calc(100% - 4px)\"");
}
