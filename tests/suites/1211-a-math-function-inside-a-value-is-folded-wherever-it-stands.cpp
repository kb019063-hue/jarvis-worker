// Phase 1211, finding 1211: a `calc()`/`min()`/`max()`/`clamp()` inside a
// value is written back in the folded, sorted form both references give it,
// whichever property holds it. The normalisers that take a value apart and put
// it together again — a grid track list, a transform function, `translate`,
// `rotate`, `border-spacing`, `border-image-width`, the logical sizes — handed
// their text's math functions back as they were written, where Chromium 158
// folds each one. The strings below are Chromium 158's answers (`/tmp/ca`, the
// pages `cd`, `ce` and `ch`), read whole; the store door now folds every function a
// value holds and leaves the ones the form does not cover as they were.
TEST(a_math_function_inside_a_value_is_folded_wherever_it_stands) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    const std::string decl =
        "function at(prop, v) { var d = document.createElement('div');"
        " document.body.appendChild(d); d.setAttribute('style', prop + ': ' + v);"
        " return d.style.getPropertyValue(prop); }";

    {
        // A list of tracks, where the calc() is one component of a value the
        // grid normaliser puts together again.
        assert(ask(decl +
                   "return at('grid-template-columns', 'calc(10px + 2em) 1fr') + '|' +"
                   " at('grid-template-rows', 'calc(10px + 2em)') + '|' +"
                   " at('grid-auto-columns', 'calc(10px + 2em)');") ==
               "calc(2em + 10px) 1fr|calc(2em + 10px)|calc(2em + 10px)");
    }
    {
        // A transform: the function's own argument is a math function.
        assert(ask(decl +
                   "return at('transform', 'translateX(calc(10px + 2em))') + '|' +"
                   " at('translate', 'calc(10px + 2em)') + '|' +"
                   " at('rotate', 'calc(10deg + 1turn)');") ==
               "translateX(calc(2em + 10px))|calc(2em + 10px)|calc(370deg)");
    }
    {
        // The rest of the doors that hand their text back: a spacing, a border
        // image's two lengths, and the logical sizes.
        assert(ask(decl +
                   "return at('border-spacing', 'calc(10px + 2em)') + '|' +"
                   " at('border-image-width', 'calc(10px + 2em)') + '|' +"
                   " at('border-image-outset', 'calc(10px + 2em)') + '|' +"
                   " at('block-size', 'calc(10px + 2em)') + '|' +"
                   " at('inline-size', 'calc(10px + 2em)');") ==
               "calc(2em + 10px)|calc(2em + 10px)|calc(2em + 10px)|calc(2em + 10px)|calc(2em + 10px)");
    }
    {
        // What already folded keeps folding, and the text that holds a function
        // the form does not cover keeps the text it had: a `var()` is not yet
        // substituted, a custom property is its text, a string is not a
        // function at all, and a sum both references refuse stays refused.
        assert(ask(decl +
                   "var out = [at('width', 'calc(10px + 2em)'), at('margin-top', 'calc(2em + 10px)'),"
                   " at('line-height', 'calc(10px + 2em)'), at('opacity', 'calc(0.5 + 0.25)'),"
                   " at('transition-duration', 'calc(1s + 100ms)'),"
                   " at('width', 'calc(var(--x) + 1px)'), at('width', 'var(--x)'),"
                   " at('content', '\"calc(10px + 2em)\"'), at('width', 'calc(1px * 2em)')];"
                   " var c = document.createElement('div'); document.body.appendChild(c);"
                   " c.style.setProperty('--x', 'calc(10px + 2em)');"
                   " out.push(c.style.getPropertyValue('--x'));"
                   " return out.join('|');") ==
               "calc(2em + 10px)|calc(2em + 10px)|calc(2em + 10px)|calc(0.75)|calc(1.1s)|"
               "calc(var(--x) + 1px)|var(--x)|\"calc(10px + 2em)\"||calc(10px + 2em)");
    }
    {
        // A declaration that holds an unsubstituted `var()` or `env()` is kept
        // as it was written, whole (CSS Variables 1 §3.1), so a `calc()` beside
        // the token is not folded either — Virel's page `p1211` lost six lines
        // to that on 19 December, and both references keep all four.
        assert(ask(decl +
                   "return at('margin', 'calc(10px + 2em) var(--MyVar)') + '|' +"
                   " at('transform', 'translateX(calc(10px + 2em)) var(--t)') + '|' +"
                   " at('border', 'calc(1px + 2px) solid var(--c)') + '|' +"
                   " at('width', 'calc(10px + 2em) env(safe-area-inset-left)') + '|' +"
                   " at('grid-template-columns', 'calc(10px + 2em) 1fr');") ==
               "calc(10px + 2em) var(--MyVar)|translateX(calc(10px + 2em)) var(--t)|"
               "calc(1px + 2px) solid var(--c)|calc(10px + 2em) env(safe-area-inset-left)|"
               "calc(2em + 10px) 1fr");
    }
    {
        // A `min()` in a grid track list, and a nested `calc()` inside a
        // `calc()`: the inner one is folded before the one that holds it.
        assert(ask(decl +
                   "return at('grid-template-columns', 'min(10px + 2em, 30px) 1fr') + '|' +"
                   " at('translate', 'calc((10px + 2em) / 2)');") ==
               "min(2em + 10px, 30px) 1fr|calc(1em + 5px)");
    }
}
