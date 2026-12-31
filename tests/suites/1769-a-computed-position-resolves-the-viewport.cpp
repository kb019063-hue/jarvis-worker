// Phase 1769, finding 1769: a computed `<position>` resolves the viewport.
//
// Phases 1552, 1582 and 1611 made `object-position` a pair of
// `<length-percentage>` components: a keyword is its percentage, a far edge is
// folded into `100%`, and a length is its px. One family of lengths still kept
// its text: the viewport units. `1vw 0` computed `1vw 0px` here while Chromium
// 158.0.0 computes `8px 0px` at an 800 by 600 viewport, and `1vmin 0`
// computed `1vmin 0px` against `6px 0px` (`docs/tasks/1552-object-position-is-
// read-back-as-a-position.md`). The reason is in `position_resolved`: it asks
// `length_px`, which knows `em`, `rem` and the absolute units, and
// `CalcContext`, whose evaluator knows `em`, `rem`, `cqw`/`cqi` and the same
// absolute units -- neither knows the viewport.
//
// The oracle is the reference browser's own output, read before any code was
// written on 31 December 2026 with `tools/watch/chrome.sh` (Chromium 158.0.0,
// the page set at 800 by 600; `/tmp/vp.html`, `/tmp/vp.js` in the probe):
//
//   written                              declaration                     computed
//   1vw 0                                1vw 0px                         8px 0px
//   1vh 0                                1vh 0px                         6px 0px
//   1vmin 0                              1vmin 0px                       6px 0px
//   1vmax 0                              1vmax 0px                       8px 0px
//   2vw 3vh                              2vw 3vh                         16px 18px
//   calc(1vw + 5px) 0                     calc(5px + 1vw) 0px             13px 0px
//   calc(2vmin - 1px) 0                   calc(-1px + 2vmin) 0px          11px 0px
//   min(2vw, 10px) 0                      min(2vw, 10px) 0px              10px 0px
//   right 1vw bottom 0                    right 1vw bottom 0px             calc(100% - 8px) 100%
//   left 1vh top 0                        left 1vh top 0px                 6px 0px
//   1dvw 0                                1dvw 0px                        8px 0px
//   1svh 0                                1svh 0px                        6px 0px
//   1lvw 0                                1lvw 0px                        8px 0px
//   calc(1vw + 5%) 0                      calc(5% + 1vw) 0px              calc(5% + 8px) 0px
//   -1vw 0                                -1vw 0px                        -8px 0px
//   1svw 1lvh                             1svw 1lvh                       8px 6px
//   calc(10vw / 2) 0                      calc(5vw) 0px                   40px 0px
//   calc(1vw + 1vh) 0                     calc(1vh + 1vw) 0px             14px 0px
//   right calc(1vw + 5px) bottom 0        right calc(5px + 1vw) bottom 0px calc(100% - 13px) 100%
//   calc(1vw + 1px) calc(1vh + 1px)      calc(1px + 1vw) calc(1px + 1vh)  9px 7px
//   right 1vmin bottom 1vmax             right 1vmin bottom 1vmax          calc(100% - 6px) calc(100% - 8px)
//
// A unit of a face's own metrics (`1ch` is 10.1797px there, `1ex` 8.75px) is
// not a share of the viewport and stays as written; `1lh` is still no length
// unit of `normalize_length`. Both are left open in the task file.
TEST(a_computed_position_resolves_the_viewport) {
    TestPage page;
    // The browser's own viewport, set where `tools/watch/chrome.sh` sets it.
    page.document().set_viewport_size(800.0f, 600.0f);
    page.js.load_page(
        "<!doctype html><html><head><style>body{margin:0;font:16px/20px serif}</style></head><body></body></html>");
    page.js.notify_document_loaded();
    page.js.eval(
        "var probeTarget = document.createElement('div');"
        "document.body.appendChild(probeTarget);"
        "function probe(value) {"
        "  probeTarget.style.cssText = '';"
        "  probeTarget.style.objectPosition = value;"
        "  return JSON.stringify(probeTarget.style.getPropertyValue('object-position')) + ' ' +"
        "         JSON.stringify(getComputedStyle(probeTarget).objectPosition);"
        "}");
    const auto ask = [&](const std::string& value) {
        return page.js.eval("probe(" + value + ")").to_string();
    };
    // The declaration is unchanged: it is the authored value in the canonical
    // pair form (Phase 1552), with the viewport unit kept as a unit. What the
    // phase changes is the computed half of every line below.
    assert(ask("'1vw 0'") == "\"1vw 0px\" \"8px 0px\"");
    assert(ask("'1vh 0'") == "\"1vh 0px\" \"6px 0px\"");
    assert(ask("'1vmin 0'") == "\"1vmin 0px\" \"6px 0px\"");
    assert(ask("'1vmax 0'") == "\"1vmax 0px\" \"8px 0px\"");
    assert(ask("'2vw 3vh'") == "\"2vw 3vh\" \"16px 18px\"");
    assert(ask("'calc(1vw + 5px) 0'") == "\"calc(5px + 1vw) 0px\" \"13px 0px\"");
    assert(ask("'calc(2vmin - 1px) 0'") == "\"calc(-1px + 2vmin) 0px\" \"11px 0px\"");
    assert(ask("'min(2vw, 10px) 0'") == "\"min(2vw, 10px) 0px\" \"10px 0px\"");
    assert(ask("'right 1vw bottom 0'") == "\"right 1vw bottom 0px\" \"calc(100% - 8px) 100%\"");
    assert(ask("'left 1vh top 0'") == "\"left 1vh top 0px\" \"6px 0px\"");
    assert(ask("'1dvw 0'") == "\"1dvw 0px\" \"8px 0px\"");
    assert(ask("'1svh 0'") == "\"1svh 0px\" \"6px 0px\"");
    assert(ask("'1lvw 0'") == "\"1lvw 0px\" \"8px 0px\"");
    assert(ask("'calc(1vw + 5%) 0'") == "\"calc(5% + 1vw) 0px\" \"calc(5% + 8px) 0px\"");
    assert(ask("'-1vw 0'") == "\"-1vw 0px\" \"-8px 0px\"");
    assert(ask("'1svw 1lvh'") == "\"1svw 1lvh\" \"8px 6px\"");
    assert(ask("'calc(10vw / 2) 0'") == "\"calc(5vw) 0px\" \"40px 0px\"");
    assert(ask("'calc(1vw + 1vh) 0'") == "\"calc(1vh + 1vw) 0px\" \"14px 0px\"");
    assert(ask("'right calc(1vw + 5px) bottom 0'") ==
           "\"right calc(5px + 1vw) bottom 0px\" \"calc(100% - 13px) 100%\"");
    assert(ask("'calc(1vw + 1px) calc(1vh + 1px)'") ==
           "\"calc(1px + 1vw) calc(1px + 1vh)\" \"9px 7px\"");
    assert(ask("'right 1vmin bottom 1vmax'") ==
           "\"right 1vmin bottom 1vmax\" \"calc(100% - 6px) calc(100% - 8px)\"");
}
