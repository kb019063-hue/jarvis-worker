// Phase 1611, finding 1611: a computed `<position>` is two lengths, not the
// calc() the declaration held.
//
// Phase 1582 mended `object-position`'s negative offsets and its far-edge fold
// and measured three shapes it left open, all of them rules of the *computed*
// value rather than of the fold: a `calc()` whose terms are all percentages
// stays a `calc()` here where Chromium writes the percentage, a term of zero
// length is kept where Chromium drops it, and a font-relative or absolute unit
// keeps its unit where Chromium writes the px it is. Before this phase the
// computed value of a `<position>` resolved nothing at all: `calc(5%) 0` read
// `calc(5%) 0px`, `2em 3em` read `2em 3em` and `right 1em bottom 0` folded the
// `em` into `calc(100% - 1em)`.
//
// A component is a `<length-percentage>` (CSS Values 3 §8.1) and a computed one
// is a length in `px` and a percentage in `%` (CSS Values 3 §5.1.1): a
// calculation collapses to the one value it holds, a zero term does not change
// a sum, and what an absolute unit is in px is a fact of the unit.
//
// Measured against Chromium 158.0.0 on 29 December 2026 through
// `tools/watch/chrome.sh`: a `div` in a page, `object-position` set to each
// value below, then read back twice. The table is the answer:
//
//   written                       the declaration                the computed value
//   calc(5%) 0                    `calc(5%) 0px`                 `5% 0px`
//   calc(5% + 0px) 0              `calc(5% + 0px) 0px`           `5% 0px`
//   calc(5% + 5%) 0               `calc(10%) 0px`                `10% 0px`
//   calc(5% * 2) 0                `calc(10%) 0px`                `10% 0px`
//   calc(50% + 50%) 0             `calc(100%) 0px`               `100% 0px`
//   calc(0% + 0px) 0              `calc(0% + 0px) 0px`           `0% 0px`
//   right calc(5%) bottom 0       `right calc(5%) bottom 0px`    `95% 100%`
//   right calc(50% + 50%) bottom 0 `right calc(100%) bottom 0px` `0% 100%`
//   right calc(5% + 5%) bottom 0  `right calc(10%) bottom 0px`    `90% 100%`
//   calc(10px + 5px) 0            `calc(15px) 0px`               `15px 0px`
//   calc(10px) 0                  `calc(10px) 0px`               `10px 0px`
//   calc(0 * 1px) 0               `calc(0px) 0px`                `0px 0px`
//   calc(10% + 5px) 0             as written                     `calc(10% + 5px) 0px`
//   calc(10px + 5%) 0             `calc(5% + 10px) 0px`          `calc(5% + 10px) 0px`
//   calc(-5% + 10px) 0            as written                     `calc(-5% + 10px) 0px`
//   right calc(10% + 5px) bottom 0 as written                    `calc(90% - 5px) 100%`
//   right calc(-5% + 10px) top 0  as written                     `calc(105% - 10px) 0px`
//   2em 3em                       `2em 3em`                      `32px 48px`
//   -2em -3em                     `-2em -3em`                    `-32px -48px`
//   1em 10%                       `1em 10%`                      `16px 10%`
//   1rem 2rem                     `1rem 2rem`                    `16px 32px`
//   0.5em 0                       `0.5em 0px`                    `8px 0px`
//   1cm 0                         `1cm 0px`                      `37.7953px 0px`
//   10pt 0                        `10pt 0px`                     `13.3333px 0px`
//   1in 0                         `1in 0px`                      `96px 0px`
//   left 2em top 3em              `left 2em top 3em`             `32px 48px`
//   right 1em bottom 0            `right 1em bottom 0px`         `calc(100% - 16px) 100%`
//   right 0 bottom 1em            `right 0px bottom 1em`         `100% calc(100% - 16px)`
//   right -2em bottom -2em        `right -2em bottom -2em`       `calc(100% + 32px) calc(100% + 32px)`
//   right calc(1em + 5px) bottom 0 as written                    `calc(100% - 21px) 100%`
//   left calc(1em + 5px) top 0    as written                     `21px 0px`
//   min(10px, 2em) 0              as written                     `10px 0px`
//   max(1em, 30px) 0              as written                     `30px 0px`
//   clamp(1px, 1em, 3px) 0        as written                     `3px 0px`
//
// On an element whose `font-size` is 20px the same `em` is five quarters of
// itself: `2em 0` computes `40px 0px`, `calc(1em + 5px) 0` computes
// `25px 0px` and `1em 1em` computes `20px 20px`.
//
// A unit the engine has no number for keeps its text here, as it does for every
// other computed length in the engine: `1vw 0` computes `1vw 0px` where
// Chromium computes `8px 0px`, and `1ch`, `1ex` and `1lh` the same. They are
// named in `docs/tasks/1552-object-position-is-read-back-as-a-position.md`.
TEST(a_computed_position_is_two_lengths) {
    TestPage page;
    page.js.load_page(
        "<!doctype html><html><head><style>"
        "#big { font-size: 20px; }"
        "</style></head><body>"
        "<div id=\"big\">b</div>"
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
        "function probeOn(el, value) {"
        "  el.style.cssText = '';"
        "  el.style.objectPosition = value;"
        "  return JSON.stringify(el.style.getPropertyValue('object-position')) + ' ' +"
        "         JSON.stringify(getComputedStyle(el).objectPosition);"
        "}");

    // ---- 1. A calculation of percentages is the percentage it holds --------
    // The declaration keeps the calc() it was given; the computed value is one
    // percentage -- the form Chromium writes and the one a position already
    // had for `25%`.
    assert(page.js.eval("probe('calc(5%) 0')").to_string() == "\"calc(5%) 0px\" \"5% 0px\"");
    assert(page.js.eval("probe('calc(5% + 0px) 0')").to_string() ==
           "\"calc(5% + 0px) 0px\" \"5% 0px\"");
    assert(page.js.eval("probe('calc(5% + 5%) 0')").to_string() == "\"calc(10%) 0px\" \"10% 0px\"");
    assert(page.js.eval("probe('calc(5% * 2) 0')").to_string() == "\"calc(10%) 0px\" \"10% 0px\"");
    assert(page.js.eval("probe('calc(50% + 50%) 0')").to_string() == "\"calc(100%) 0px\" \"100% 0px\"");
    // A zero of a calc() that holds a percentage is a zero percentage, not a
    // zero length: the calc() is typed by its terms.
    assert(page.js.eval("probe('calc(0% + 0px) 0')").to_string() ==
           "\"calc(0% + 0px) 0px\" \"0% 0px\"");
    // The same collapse before the far edge folds, which is why the fold now
    // has a percentage to take `100%` from rather than a calc() to nest.
    assert(page.js.eval("probe('right calc(5%) bottom 0')").to_string() ==
           "\"right calc(5%) bottom 0px\" \"95% 100%\"");
    assert(page.js.eval("probe('right calc(50% + 50%) bottom 0')").to_string() ==
           "\"right calc(100%) bottom 0px\" \"0% 100%\"");
    assert(page.js.eval("probe('right calc(5% + 5%) bottom 0')").to_string() ==
           "\"right calc(10%) bottom 0px\" \"90% 100%\"");

    // ---- 2. A calculation of lengths is its length, and a mixed one keeps
    //         both terms, the percentage first ----------------------------
    assert(page.js.eval("probe('calc(10px + 5px) 0')").to_string() ==
           "\"calc(15px) 0px\" \"15px 0px\"");
    assert(page.js.eval("probe('calc(10px) 0')").to_string() == "\"calc(10px) 0px\" \"10px 0px\"");
    assert(page.js.eval("probe('calc(0 * 1px) 0')").to_string() == "\"calc(0px) 0px\" \"0px 0px\"");
    // A percentage resolves against a basis that is not here, so the calc()
    // stays -- with its terms in the order both references write them.
    assert(page.js.eval("probe('calc(10% + 5px) 0')").to_string() ==
           "\"calc(10% + 5px) 0px\" \"calc(10% + 5px) 0px\"");
    assert(page.js.eval("probe('calc(10px + 5%) 0')").to_string() ==
           "\"calc(5% + 10px) 0px\" \"calc(5% + 10px) 0px\"");
    assert(page.js.eval("probe('calc(-5% + 10px) 0')").to_string() ==
           "\"calc(-5% + 10px) 0px\" \"calc(-5% + 10px) 0px\"");
    assert(page.js.eval("probe('right calc(10% + 5px) bottom 0')").to_string() ==
           "\"right calc(10% + 5px) bottom 0px\" \"calc(90% - 5px) 100%\"");
    assert(page.js.eval("probe('right calc(-5% + 10px) top 0')").to_string() ==
           "\"right calc(-5% + 10px) top 0px\" \"calc(105% - 10px) 0px\"");

    // ---- 3. A length is the px it is --------------------------------------
    // A font-relative unit is resolved against the element's own font size and
    // an absolute one is a fact of the unit; the declaration keeps the `em`
    // and the `cm` it was given.
    assert(page.js.eval("probe('2em 3em')").to_string() == "\"2em 3em\" \"32px 48px\"");
    assert(page.js.eval("probe('-2em -3em')").to_string() == "\"-2em -3em\" \"-32px -48px\"");
    assert(page.js.eval("probe('1em 10%')").to_string() == "\"1em 10%\" \"16px 10%\"");
    assert(page.js.eval("probe('1rem 2rem')").to_string() == "\"1rem 2rem\" \"16px 32px\"");
    assert(page.js.eval("probe('0.5em 0')").to_string() == "\"0.5em 0px\" \"8px 0px\"");
    assert(page.js.eval("probe('1cm 0')").to_string() == "\"1cm 0px\" \"37.7953px 0px\"");
    assert(page.js.eval("probe('10pt 0')").to_string() == "\"10pt 0px\" \"13.3333px 0px\"");
    assert(page.js.eval("probe('1in 0')").to_string() == "\"1in 0px\" \"96px 0px\"");
    assert(page.js.eval("probe('left 2em top 3em')").to_string() ==
           "\"left 2em top 3em\" \"32px 48px\"");
    // The far edge folds the resolved length, not the unit: `right 1em` is
    // `calc(100% - 16px)` and `right -2em` is `calc(100% + 32px)`.
    assert(page.js.eval("probe('right 1em bottom 0')").to_string() ==
           "\"right 1em bottom 0px\" \"calc(100% - 16px) 100%\"");
    assert(page.js.eval("probe('right 0 bottom 1em')").to_string() ==
           "\"right 0px bottom 1em\" \"100% calc(100% - 16px)\"");
    assert(page.js.eval("probe('right -2em bottom -2em')").to_string() ==
           "\"right -2em bottom -2em\" \"calc(100% + 32px) calc(100% + 32px)\"");
    assert(page.js.eval("probe('right calc(1em + 5px) bottom 0')").to_string() ==
           "\"right calc(1em + 5px) bottom 0px\" \"calc(100% - 21px) 100%\"");
    assert(page.js.eval("probe('left calc(1em + 5px) top 0')").to_string() ==
           "\"left calc(1em + 5px) top 0px\" \"21px 0px\"");

    // ---- 4. A math function is a length too -------------------------------
    assert(page.js.eval("probe('min(10px, 2em) 0')").to_string() ==
           "\"min(10px, 2em) 0px\" \"10px 0px\"");
    assert(page.js.eval("probe('max(1em, 30px) 0')").to_string() ==
           "\"max(1em, 30px) 0px\" \"30px 0px\"");
    assert(page.js.eval("probe('clamp(1px, 1em, 3px) 0')").to_string() ==
           "\"clamp(1px, 1em, 3px) 0px\" \"3px 0px\"");

    // ---- 5. The em is the element's own font size -------------------------
    // The same value on a `div` whose font-size is 20px: an `em` is inherited
    // as a length, so the element that has it is the one it is measured
    // against.
    assert(page.js.eval("probeOn(document.getElementById('big'), '2em 0')").to_string() ==
           "\"2em 0px\" \"40px 0px\"");
    assert(page.js.eval("probeOn(document.getElementById('big'), 'calc(1em + 5px) 0')").to_string() ==
           "\"calc(1em + 5px) 0px\" \"25px 0px\"");
    assert(page.js.eval("probeOn(document.getElementById('big'), '1em 1em')").to_string() ==
           "\"1em 1em\" \"20px 20px\"");

    // ---- 6. What Phase 1582 mended stays mended ---------------------------
    // A negative offset and a far edge's fold are still what they were.
    assert(page.js.eval("probe('-10px -20%')").to_string() == "\"-10px -20%\" \"-10px -20%\"");
    assert(page.js.eval("probe('right calc(10px + 5%) bottom 4px')").to_string() ==
           "\"right calc(5% + 10px) bottom 4px\" \"calc(95% - 10px) calc(100% - 4px)\"");
}
