// Phase 1552, finding 1552: `object-position` reads back a position, not the
// text that was written.
//
// `object-position` is one `<position>` (CSS Images 3 §4.3) and the engine kept
// the author's words: `center` stayed `center`, `25%` stayed `25%`, and
// `left 10px top` -- which is no position at all -- stayed a declaration of its
// own. Both doors Chromium answers were wrong, the declared one (`el.style`) and
// the computed one (`getComputedStyle`).
//
// Measured against Chromium 158.0.0 on 28 December 2026 through
// `tools/watch/chrome.sh`: a `div` in a page, `object-position` set to each
// value below, then read back twice. The table is the answer:
//
//   written                   the declaration          the computed value
//   center                    `center center`          `50% 50%`
//   left                      `left center`            `0% 50%`
//   right                     `right center`           `100% 50%`
//   top                       `center top`             `50% 0%`
//   bottom                    `center bottom`          `50% 100%`
//   center center             `center center`          `50% 50%`
//   left top / top left       `left top`               `0% 0%`
//   center right              `right center`           `100% 50%`
//   right center              `right center`           `100% 50%`
//   25%                       `25% center`             `25% 50%`
//   0%                        `0% center`              `0% 50%`
//   10px 20px                 `10px 20px`              `10px 20px`
//   left 10px                 `left 10px`              `0% 10px`
//   left 50%                  `left 50%`               `0% 50%`
//   center 10px               `center 10px`            `50% 10px`
//   10px center               `10px center`            `10px 50%`
//   right 10px bottom 20px    `right 10px bottom 20px` `calc(100% - 10px) calc(100% - 20px)`
//   bottom 20px right 10px    `right 10px bottom 20px` `calc(100% - 10px) calc(100% - 20px)`
//   left 10px top 20px        `left 10px top 20px`     `10px 20px`
//   right 50% top 25%         `right 50% top 25%`      `50% 25%`
//   right 0 bottom 0          `right 0px bottom 0px`   `100% 100%`
//   calc(10% + 5px) 0         `calc(10% + 5px) 0px`    `calc(10% + 5px) 0px`
//   0 0                       `0px 0px`                `0px 0px`
//   left left       (refused) nothing                  `50% 50%`   (two on one axis)
//   top bottom      (refused) nothing                  `50% 50%`
//   center left               `left center`            `0% 50%`
//   top center                `center top`             `50% 0%`
//   left 10px top   (refused) nothing                  `50% 50%`   (the initial value)
//   top 10px        (refused) nothing                  `50% 50%`
//   10px 20px 30px  (refused) nothing                  `50% 50%`
//
// The same answers come from a stylesheet declaration, from `setProperty` and
// from a `style` attribute, and `initial` reads back `initial` with the initial
// computed value, `var(--q)` its text with the initial computed value, and
// `inherit` takes the parent's computed pair.
TEST(object_position_is_read_back_as_a_position) {
    TestPage page;
    page.js.load_page(
        "<!doctype html><html><head><style>"
        "#p { object-position: right 10px bottom 20px; }"
        "#c { object-position: inherit; }"
        "#s1 { object-position: top left; }"
        "#s2 { object-position: left 10px top; }"
        "#s3 { object-position: 25%; }"
        "</style></head><body>"
        "<div id=\"p\"><span id=\"c\">x</span></div>"
        "<div id=\"s1\">a</div><div id=\"s2\">b</div><div id=\"s3\">c</div>"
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
        // An element of the page's own stylesheet, or the initial value of one
        // nothing styles.
        "function styled(id) {"
        "  var el = document.getElementById(id);"
        "  return JSON.stringify(el.style.getPropertyValue('object-position')) + ' ' +"
        "         JSON.stringify(getComputedStyle(el).objectPosition);"
        "}");

    // ---- 1. One keyword names its own axis, and the other one is centred ---
    // The declaration fills the pair (`center` is `center center`) and the
    // computed value is two percentages.
    assert(page.js.eval("probe('center')").to_string() == "\"center center\" \"50% 50%\"");
    assert(page.js.eval("probe('left')").to_string() == "\"left center\" \"0% 50%\"");
    assert(page.js.eval("probe('right')").to_string() == "\"right center\" \"100% 50%\"");
    assert(page.js.eval("probe('top')").to_string() == "\"center top\" \"50% 0%\"");
    assert(page.js.eval("probe('bottom')").to_string() == "\"center bottom\" \"50% 100%\"");
    // A lone length or percentage takes the horizontal axis.
    assert(page.js.eval("probe('25%')").to_string() == "\"25% center\" \"25% 50%\"");
    assert(page.js.eval("probe('0%')").to_string() == "\"0% center\" \"0% 50%\"");
    assert(page.js.eval("probe('center center')").to_string() == "\"center center\" \"50% 50%\"");

    // ---- 2. Two keywords read horizontally first --------------------------
    // `top left` is stored `left top`, and both are `0% 0%` computed.
    assert(page.js.eval("probe('left top')").to_string() == "\"left top\" \"0% 0%\"");
    assert(page.js.eval("probe('top left')").to_string() == "\"left top\" \"0% 0%\"");
    assert(page.js.eval("probe('center right')").to_string() == "\"right center\" \"100% 50%\"");
    assert(page.js.eval("probe('right center')").to_string() == "\"right center\" \"100% 50%\"");
    assert(page.js.eval("probe('center left')").to_string() == "\"left center\" \"0% 50%\"");
    assert(page.js.eval("probe('top center')").to_string() == "\"center top\" \"50% 0%\"");
    // Two keywords on one axis are no position at all.
    assert(page.js.eval("probe('left left')").to_string() == "\"\" \"50% 50%\"");
    assert(page.js.eval("probe('left right')").to_string() == "\"\" \"50% 50%\"");
    assert(page.js.eval("probe('top bottom')").to_string() == "\"\" \"50% 50%\"");
    assert(page.js.eval("probe('top top')").to_string() == "\"\" \"50% 50%\"");

    // ---- 3. A keyword and a number keep the order they were written -------
    // The keyword names its axis and the number is the other one, so `left 50%`
    // computes `0% 50%` -- the 50% is the *vertical* value there.
    assert(page.js.eval("probe('10px 20px')").to_string() == "\"10px 20px\" \"10px 20px\"");
    assert(page.js.eval("probe('left 10px')").to_string() == "\"left 10px\" \"0% 10px\"");
    assert(page.js.eval("probe('left 50%')").to_string() == "\"left 50%\" \"0% 50%\"");
    assert(page.js.eval("probe('center 10px')").to_string() == "\"center 10px\" \"50% 10px\"");
    assert(page.js.eval("probe('10px center')").to_string() == "\"10px center\" \"10px 50%\"");
    // A number is written the way a length is written anywhere: `0` is `0px`.
    assert(page.js.eval("probe('0 0')").to_string() == "\"0px 0px\" \"0px 0px\"");
    assert(page.js.eval("probe('calc(10% + 5px) 0')").to_string() ==
           "\"calc(10% + 5px) 0px\" \"calc(10% + 5px) 0px\"");

    // ---- 4. The two-edge form, and what a far edge computes to ------------
    // `right 10px` is not a length: it is 10px from the right edge, which is
    // `calc(100% - 10px)` computed. A percentage folds into 100% minus itself,
    // and a zero is the whole width (`right 0` is `100%`).
    assert(page.js.eval("probe('right 10px bottom 20px')").to_string() ==
           "\"right 10px bottom 20px\" \"calc(100% - 10px) calc(100% - 20px)\"");
    assert(page.js.eval("probe('bottom 20px right 10px')").to_string() ==
           "\"right 10px bottom 20px\" \"calc(100% - 10px) calc(100% - 20px)\"");
    assert(page.js.eval("probe('left 10px top 20px')").to_string() ==
           "\"left 10px top 20px\" \"10px 20px\"");
    assert(page.js.eval("probe('right 50% top 25%')").to_string() ==
           "\"right 50% top 25%\" \"50% 25%\"");
    assert(page.js.eval("probe('right 0 bottom 0')").to_string() ==
           "\"right 0px bottom 0px\" \"100% 100%\"");

    // ---- 5. What is no position is no declaration -------------------------
    // Three words, a vertical keyword with a number and no horizontal one, and
    // a two-edge pair with no vertical one are all refused: the property keeps
    // whatever it had -- nothing here -- and the computed value is the initial
    // pair. The engine used to store every one of them.
    assert(page.js.eval("probe('left 10px top')").to_string() == "\"\" \"50% 50%\"");
    assert(page.js.eval("probe('top 10px')").to_string() == "\"\" \"50% 50%\"");
    assert(page.js.eval("probe('10px 20px 30px')").to_string() == "\"\" \"50% 50%\"");
    assert(page.js.eval("probe('left left')").to_string() == "\"\" \"50% 50%\"");
    // And a declaration the grammar does take does not stay behind when the
    // next one is refused.
    page.js.eval("probe('center')");
    assert(page.js.eval("probe('left 10px top')").to_string() == "\"\" \"50% 50%\"");

    // ---- 6. The other doors say the same thing ----------------------------
    // A stylesheet declaration, `setProperty` and a `style` attribute: only the
    // setter was tested above.
    assert(page.js.eval("styled('s1')").to_string() == "\"\" \"0% 0%\"");
    assert(page.js.eval("styled('s2')").to_string() == "\"\" \"50% 50%\"");
    assert(page.js.eval("styled('s3')").to_string() == "\"\" \"25% 50%\"");
    assert(page.js.eval("setProperty('bottom 20px right 10px')").to_string() ==
           "\"right 10px bottom 20px\" \"calc(100% - 10px) calc(100% - 20px)\"");
    assert(page.js.eval("attribute('center')").to_string() == "\"center center\" \"50% 50%\"");

    // ---- 7. The global keywords, which are the cascade's ------------------
    // `initial` reads back the keyword and computes to the initial pair;
    // `inherit` takes the parent's computed pair, which is the whole reason a
    // computed value has to be a pair; a bare `var()` cannot be looked through
    // here and computes to the initial pair, as it did before this phase.
    assert(page.js.eval("probe('initial')").to_string() == "\"initial\" \"50% 50%\"");
    assert(page.js.eval("styled('c')").to_string() ==
           "\"\" \"calc(100% - 10px) calc(100% - 20px)\"");
    assert(page.js.eval("styled('p')").to_string() ==
           "\"\" \"calc(100% - 10px) calc(100% - 20px)\"");
    assert(page.js.eval("probe('var(--q)')").to_string() == "\"var(--q)\" \"50% 50%\"");
}
