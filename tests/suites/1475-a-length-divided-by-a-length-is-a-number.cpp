// Phase 1475, finding 1475: the one quotient CSS Values 4 §10.9 asks for and
// this calculator had no type for -- a `<length-percentage>` divided by a
// `<length-percentage>`, which is a `<number>`.
//
// On `main` every slot that wanted a number refused the whole declaration:
// `z-index: calc(2px / 1px)` read `""` and computed `auto`, `zoom: calc(2px /
// 1em)` read `""`, and `opacity: calc(1px / 2px)` kept the text and computed
// the text. The browser keeps the declaration, keeps the *division* in the
// text -- it folds `calc(1 + 2)` to `calc(3)` and leaves `calc(2px / 1px)`
// alone -- and computes the ratio. Every string below is Chromium 158.0.0's
// answer, read whole from `/tmp/cq` (`p.html` with `q.js`, `r.js` and `s.js`,
// 34 writes read as the declared text and the computed value of each), except
// the five lines this suite marks as boundaries, where the engine's own answer
// is pinned and the finding says why.
//
// The type is one thing and the arithmetic another: `calc(4px / 2px)` is 2 in
// a number's slot and **no declaration** in a length's (`width` keeps `auto`,
// `max-width` keeps `none`), which is the half a value-only change would have
// got wrong -- the resolver's own evaluator wrote the ratio out as a length in
// px before this phase.
TEST(a_length_divided_by_a_length_is_a_number) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='host'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    // One write, as `"<declared>" / "<computed>"`, through the style attribute
    // -- the door `width: calc(...)` and `z-index: calc(...)` meet in.
    const std::string decl =
        "function at(prop, v) { var e = document.createElement('div');"
        " document.body.appendChild(e); e.setAttribute('style', prop + ': ' + v);"
        " var pair = JSON.stringify(e.style.getPropertyValue(prop)) + ' / ' +"
        " JSON.stringify(getComputedStyle(e).getPropertyValue(prop));"
        " e.parentNode.removeChild(e); return pair; }";

    // --- 1. the slots that wanted a number take the quotient ----------------
    {
        assert(ask(decl + "return [at('z-index', 'calc(2px / 1px)'),"
                          " at('zoom', 'calc(4px / 2px)'), at('opacity', 'calc(1px / 2px)'),"
                          " at('orphans', 'calc(4px / 2px)'), at('tab-size', 'calc(8px / 2px)'),"
                          " at('line-height', 'calc(10px / 2em)')].join('|');") ==
               "\"calc(2px / 1px)\" / \"2\"|\"calc(4px / 2px)\" / \"2\"|\"calc(1px / 2px)\" / \"0.5\"|\"calc(4px / 2px)\" / \"2\"|\"calc(8px / 2px)\" / \"4\"|\"calc(10px / 2em)\" / \"5px\"");
    }
    // A percentage is a length-percentage too, and the ratio of two of them is
    // the ratio of their magnitudes, whichever kind the two are: `50% / 1px`
    // is 50 in Chromium 158, not a refusal.
    {
        assert(ask(decl + "return [at('zoom', 'calc(50% / 25%)'), at('zoom', 'calc(50% / 1px)'),"
                          " at('zoom', 'calc(1em / 1em)'), at('zoom', 'calc(1em / 2px)')].join('|');") ==
               "\"calc(50% / 25%)\" / \"2\"|\"calc(50% / 1px)\" / \"50\"|\"calc(1em / 1em)\" / \"1\"|\"calc(1em / 2px)\" / \"8\"");
    }
    // The ratio is resolved against the element's own font size where a unit
    // asks for one -- `1em` is 16px here -- and an integer slot rounds it half
    // up and then clamps to the slot's range (`z-index` from 1em / 2em is 0.5,
    // which rounds to 1; `zoom` floors at one).
    {
        assert(ask(decl + "return [at('z-index', 'calc(1em / 1px)'), at('z-index', 'calc(3px / 2px)'),"
                          " at('z-index', 'calc(1em / 2em)'), at('zoom', 'calc(-2px / 1px)')].join('|');") ==
               "\"calc(1em / 1px)\" / \"16\"|\"calc(3px / 2px)\" / \"2\"|\"calc(1em / 2em)\" / \"1\"|\"calc(-2px / 1px)\" / \"1\"");
    }

    // --- 2. the slots that wanted a length refuse it ------------------------
    //
    // A number is no length: the declaration is dropped and the property keeps
    // its initial value (`auto` for an element's width and height, `none` for
    // `max-width`, the inherited 16px for `font-size`).
    {
        assert(ask(decl + "return [at('width', 'calc(4px / 2px)'), at('height', 'calc(1em / 1px)'),"
                          " at('max-width', 'calc(1em / 1px)'), at('font-size', 'calc(10px / 2em)')].join('|');") ==
               "\"\" / \"1008px\"|\"\" / \"0px\"|\"\" / \"none\"|\"\" / \"16px\"");
    }

    // A length multiplied by a length and divided by a third is a length
    // again: the count of dimensioned factors decides the type, not any one
    // factor, and Chromium 158 reads `calc(2px * 1px / 1em)` as `0.125px`.
    // The division is a node of the text here, so the declaration is kept as
    // written and the boxes lay out at the ratio.
    {
        assert(ask(decl + "return [at('width', 'calc(2px / 1em * 1px)'), at('width', 'calc(2px * 1px / 1em)'),"
                          " at('height', 'calc(1px / 1em * 1px)'), at('margin-top', 'calc(2px / 1em * 1px)'),"
                          " at('width', 'calc(4px * 2px / 1em)')].join('|');") ==
               "\"calc(2px / 1em * 1px)\" / \"0.125px\"|\"calc(2px * 1px / 1em)\" / \"0.125px\"|"
               "\"calc(1px / 1em * 1px)\" / \"0.0625px\"|\"calc(2px / 1em * 1px)\" / \"0.125px\"|"
               "\"calc(4px * 2px / 1em)\" / \"0.5px\"");
        // ... and a number's slot refuses it, which the text alone would not.
        assert(ask(decl + "return at('opacity', 'calc(2px / 1em * 1px)');") == "\"\" / \"1\"");
    }

    // --- 3. what the types still refuse -------------------------------------
    //
    // Two divisors (`4px / 2px / 1px`), a length multiplied by a length
    // (`1px * 1em`) and a number divided by a length (`2 / 1px`) are no value
    // of any of these properties; so is a ratio with a length multiplied back
    // on (`2px / 1em * 1px`, which is a length), and a sum whose two sides are
    // not the same type (`2px / 1px + 2px`).
    {
        assert(ask(decl + "return [at('z-index', 'calc(4px / 2px / 1px)'), at('z-index', 'calc(1px * 1em)'),"
                          " at('zoom', 'calc(2 / 1px)'), at('zoom', 'calc(2px / 1em * 1px)'),"
                          " at('tab-size', 'calc(2px / 1px + 2px)')].join('|');") ==
               "\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"1\"|\"\" / \"1\"|\"\" / \"8\"");
    }

    // --- 4. the division is the text; the ratio is the value ----------------
    //
    // A static calculation of numbers is folded (`calc(1 + 2)` reads
    // `calc(3)`), and a division of two dimensioned values is not: Chromium
    // 158 keeps every one of these as written. `min()` holds one and is kept
    // whole; `line-height` keeps the two units it was given.
    {
        assert(ask(decl + "return [at('z-index', 'calc(1 + 2)'), at('zoom', 'calc(2px / 2px)'),"
                          " at('z-index', 'min(2px / 1px, 3)'), at('line-height', 'calc(1em / 1px)'),"
                          " at('opacity', 'calc(1px / 2px)')].join('|');") ==
               "\"calc(3)\" / \"3\"|\"calc(2px / 2px)\" / \"1\"|\"min(2px / 1px, 3)\" / \"2\"|\"calc(1em / 1px)\" / \"256px\"|\"calc(1px / 2px)\" / \"0.5\"");
    }

    // --- 5. the decided boundaries ------------------------------------------
    //
    // Three shapes the browser answers differently, pinned here so that the
    // next reader knows they were measured and not missed (finding 1475):
    //
    // - a number factor beside the quotient is folded into the dimension by
    //   Chromium (`calc(2 * 4px / 2px)` reads `calc(8px / 2px)`); this engine
    //   keeps the multiplication it was given, and computes the same 4;
    // - a divisor of zero makes an infinity in the browser (`zoom` computes
    //   `infinity`, a `z-index` clamps it to 2147483647); this engine's
    //   evaluator refuses a value it cannot write as a number, so the zoom
    //   takes its floor of one and the integer property keeps the text;
    // - a product inside a sum carries parentheses in the browser's text
    //   (`calc((2px / 1px) + 1)`); kept as written, this engine has none.
    {
        assert(ask(decl + "return [at('zoom', 'calc(2 * 4px / 2px)'), at('zoom', 'calc(2px / 1px + 1)'),"
                          " at('zoom', 'calc(1px / 0px)'), at('z-index', 'calc(2px / 0px)')].join('|');") ==
               "\"calc(2 * 4px / 2px)\" / \"4\"|\"calc(2px / 1px + 1)\" / \"3\"|\"calc(1px / 0px)\" / \"1\"|\"calc(2px / 0px)\" / \"calc(2px / 0px)\"");
    }

    // --- 6. the type, asked of the calculator directly ----------------------
    //
    // The walk that decides whether a declaration is of one type at all is
    // `calc_classify` (0 a number, 1 a length-percentage, 2 invalid), and the
    // mask the CSSOM's folded text uses is `type_mask`; the two agree on every
    // shape above. Both are asked here, so that a caller that never writes a
    // declaration back -- the grid grammar, an SVG attribute -- gets the same
    // verdict as the CSSOM.
    {
        auto classify = [&](const std::string& text) {
            CalcNode node;
            if (!calc_parse(text, node)) return -1;
            return calc_classify(node);
        };
        auto mask_is_number = [&](const std::string& text) {
            CalcNode node;
            if (!calc_parse(text, node)) return false;
            return calc_detail::type_mask(node) == calc_detail::kNumber;
        };
        assert(classify("calc(2px / 1em)") == 0);
        assert(classify("calc(50% / 25%)") == 0);
        assert(classify("calc(1em / 1px)") == 0);
        assert(classify("calc(4px / 2px / 1px)") == 2);
        assert(classify("calc(1px * 1em)") == 2);
        assert(classify("calc(2 / 1px)") == 2);
        assert(classify("calc(2px / 1em * 1px)") == 1);
        assert(classify("calc(2px / 1px + 2px)") == 2);
        assert(mask_is_number("calc(2px / 1em)"));
        assert(mask_is_number("calc(50% / 25%)"));
        assert(!mask_is_number("calc(2px / 1em * 1px)"));
        // And the text that carries such a division is kept, which is what the
        // two helpers above are for: `has_dimension_quotient` of the tree.
        assert(calc_keeps_dimension_quotient("calc(2px / 1em)"));
        assert(!calc_keeps_dimension_quotient("calc(2px * 2)"));
        assert(!calc_keeps_dimension_quotient("calc(1 + 2)"));
    }

    std::cout << "a length divided by a length is a number: all checks passed\n";
}
