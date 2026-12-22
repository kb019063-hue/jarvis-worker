// Phase 1313, finding 1313: a computed length holds its property's range. A
// `calc()` that makes a negative is a declaration in both references — the
// grammar refuses a negative *number*, not a calculation that makes one — and
// the negative is then the zero the property clamps it to: Chromium 158.0.8127.0
// answers `0px` for `min-width: calc(1px - 3px)` and `-2px` for
// `margin-left: calc(1px - 3px)`, and so does this engine since the phase. 34
// properties were read with five values each: 100 of the 170 readings differed
// on `main` `0434ed3`, none differ here. The strings below are the browser's,
// read whole from `/tmp/bf/c7.js`.
TEST(a_negative_length_reads_its_zero) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    const std::string decl =
        "function at(prop, v) { var e = document.createElement('div');"
        " document.body.appendChild(e); e.style.setProperty(prop, v);"
        " var out = JSON.stringify(e.style.getPropertyValue(prop)) + ' / ' +"
        " JSON.stringify(getComputedStyle(e).getPropertyValue(prop)); e.remove(); return out; }";

    {
        // A property whose grammar has no negative computes the zero it clamps
        // to: the sizes, the paddings on every side, the widths of the lines a
        // box draws, the two type sizes, the gaps, a radius, a column's width,
        // a stroke's and a perspective's, and `tab-size`.
        assert(ask(decl + "var v = 'calc(1px - 3px)';"
                          " return [at('min-width', v), at('min-height', v), at('max-width', v),"
                          " at('max-height', v), at('padding-left', v), at('padding-top', v),"
                          " at('padding-inline-start', v), at('padding-block-end', v),"
                          " at('border-left-width', v), at('outline-width', v),"
                          " at('column-rule-width', v), at('font-size', v), at('line-height', v),"
                          " at('flex-basis', v), at('gap', v), at('row-gap', v), at('column-gap', v),"
                          " at('border-spacing', v), at('border-top-left-radius', v),"
                          " at('column-width', v), at('tab-size', v), at('stroke-width', v),"
                          " at('perspective', v)].join('|');") ==
               "\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|"
               "\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|"
               "\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|"
               "\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|"
               "\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|"
               "\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|"
               "\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|"
               "\"calc(-2px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"");
    }
    {
        // A property whose grammar allows one keeps it: a margin, an inset, the
        // two spacings, an indent, an outline's offset, a scroll margin and a
        // decoration's thickness.
        assert(ask(decl + "var v = 'calc(1px - 3px)';"
                          " return [at('margin-left', v), at('top', v),"
                          " at('inset-block-start', v), at('letter-spacing', v),"
                          " at('word-spacing', v), at('text-indent', v),"
                          " at('outline-offset', v), at('scroll-margin-top', v),"
                          " at('text-decoration-thickness', v)].join('|');") ==
               "\"calc(-2px)\" / \"-2px\"|\"calc(-2px)\" / \"-2px\"|\"calc(-2px)\" / \"-2px\"|"
               "\"calc(-2px)\" / \"-2px\"|\"calc(-2px)\" / \"-2px\"|\"calc(-2px)\" / \"-2px\"|"
               "\"calc(-2px)\" / \"-2px\"|\"calc(-2px)\" / \"-2px\"|\"calc(-2px)\" / \"-2px\"");
    }
    {
        // Every shape of calculation the negative comes in: a subtraction of
        // two absolute lengths, of a relative one from zero, a `min()`, a
        // `clamp()` and a product — the declared text stays the folded form,
        // the computed value is the zero.
        assert(ask(decl + "return [at('min-width', 'calc(0px - 2em)'),"
                          " at('min-width', 'min(1px - 3px, 2px)'),"
                          " at('min-width', 'clamp(-9px, 1px - 3px, 0px)'),"
                          " at('min-width', 'calc(-1 * 5px)'),"
                          " at('padding-left', 'calc(0px - 2em)'),"
                          " at('font-size', 'clamp(-9px, 1px - 3px, 0px)')].join('|');") ==
               "\"calc(-2em + 0px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"|"
               "\"calc(-2px)\" / \"0px\"|\"calc(-5px)\" / \"0px\"|"
               "\"calc(-2em + 0px)\" / \"0px\"|\"calc(-2px)\" / \"0px\"");
    }
    {
        // The used value is the zero too, not only the text: a padded box is as
        // tall as its content where its edge was -2px, its child at 0,0 where
        // the child stood at -2,-2, and a `width` of a negative calculation is
        // no `auto`.
        assert(ask("var o = document.createElement('div');"
                   " o.setAttribute('style', 'padding-left: calc(1px - 3px);"
                   " padding-top: calc(1px - 3px)');"
                   " var i = document.createElement('div');"
                   " i.setAttribute('style', 'width: 10px; height: 10px');"
                   " o.appendChild(i); document.body.appendChild(o);"
                   " var ro = o.getBoundingClientRect(), ri = i.getBoundingClientRect();"
                   " var w = document.createElement('div');"
                   " w.setAttribute('style', 'width: calc(1px - 3px)');"
                   " document.body.appendChild(w);"
                   " var rw = w.getBoundingClientRect();"
                   " return [ro.height, ri.left - ro.left, ri.top - ro.top,"
                   " rw.width, rw.height, JSON.stringify(getComputedStyle(w).width)].join('|');") ==
               "10|0|0|0|0|\"0px\"");
    }
    {
        // A gap is a length with no negative too, and the layout uses the zero:
        // two rows of 10px with `gap: calc(1px - 3px)` are 20 tall, where a
        // -2px gap made them 18.
        assert(ask("var g = document.createElement('div');"
                   " g.setAttribute('style', 'display: grid; gap: calc(1px - 3px); width: 100px');"
                   " for (var i = 0; i < 2; i++) {"
                   "   var c = document.createElement('div');"
                   "   c.setAttribute('style', 'height: 10px'); g.appendChild(c); }"
                   " document.body.appendChild(g);"
                   " return [g.getBoundingClientRect().height,"
                   " JSON.stringify(getComputedStyle(g).rowGap),"
                   " JSON.stringify(getComputedStyle(g).columnGap)].join('|');") ==
               "20|\"0px\"|\"0px\"");
    }
    {
        // A percentage is untouched by the clamp: it waits for the containing
        // block, as it always did, and a `calc()` that keeps one keeps its text.
        assert(ask(decl + "return [at('min-width', '50%'), at('padding-left', '50%'),"
                          " at('min-width', 'calc(50% - 2px)'),"
                          " at('margin-left', 'calc(1px - 3px)')].join('|');") ==
               "\"50%\" / \"50%\"|\"50%\" / \"50%\"|"
               "\"calc(50% - 2px)\" / \"calc(50% - 2px)\"|\"calc(-2px)\" / \"-2px\"");
    }
}
