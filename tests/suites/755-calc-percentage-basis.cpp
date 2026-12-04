// Phase 755, finding 755: a box length's `calc()` percentage takes the basis
// the standard gives it.
//
// Finding 199 fixed the two properties whose basis the cascade *has* --
// `font-size` of the inherited size, `line-height` of the element's own -- and
// left the rest on the viewport, because for those the basis is the containing
// block and the cascade is not told what that is. So `width: calc(50% + 2px)`
// in a 600px block laid out at half the *page* plus 2px, and the same
// declaration in a `margin-left`, a `padding-top` or a `top` did the same.
//
// What lands here is the other half of that sentence: the cascade keeps the
// percentage, stores the length part apart from it, and
// `LayoutBox::resolve_percentages` -- which already resolved a bare
// percentage against the containing block -- adds the two. Every case below is
// measured against a block of a width the case names, so the number it expects
// is arithmetic a reader can do, and the viewport appears only where the point
// is that the answer is *not* the viewport's.
TEST(a_box_length_calc_percentage_takes_the_containing_block) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    // One block per case, of a width the case names, and one child in it. The
    // helpers are defined once here so that every case below is a sentence.
    js.eval(R"JS(
        function block(style) {
            var wrap = document.createElement('div');
            wrap.setAttribute('style', 'width:600px;' + (style || ''));
            document.body.appendChild(wrap);
            return wrap;
        }
        function child(wrap, style) {
            var d = document.createElement('div');
            d.setAttribute('style', style);
            wrap.appendChild(d);
            return d;
        }
        function w(el) { return Math.round(el.getBoundingClientRect().width * 1000) / 1000; }
        function h(el) { return Math.round(el.getBoundingClientRect().height * 1000) / 1000; }
        function x(el) { return Math.round(el.getBoundingClientRect().left * 1000) / 1000; }
        function y(el) { return Math.round(el.getBoundingClientRect().top * 1000) / 1000; }
    )JS");

    // The width of one child in a block of `block_style`. Built by appending
    // rather than by concatenating a list, so that a declaration with a quote
    // or a paren in it cannot end the script early.
    auto width_of = [&js](const std::string& declaration, const std::string& block_style) {
        std::string script;
        script += "(function () { var wrap = block('";
        script += block_style;
        script += "'); var d = document.createElement('div'); d.setAttribute('style', '";
        script += declaration;
        script += "'); wrap.appendChild(d); return w(d); }())";
        return js.eval(script).to_number();
    };

    // --- The six box dimensions, against a 600px block. -------------------
    //
    // Half the block plus 2px is 302. On the engine before this it was half
    // the *viewport* plus 2px, and the two differ by as much as the viewport
    // is wider than the block.
    assert(width_of("width:calc(50% + 2px);height:10px", "") == 302);
    assert(width_of("width:calc(100% - 40px);height:10px", "") == 560);
    // A `calc()` of one percentage is that percentage, and lands on the number
    // the bare percentage has always given: the same basis, no length part.
    assert(width_of("width:calc(25%);height:10px", "") == 150);
    assert(width_of("width:25%;height:10px", "") == 150);
    // A negative length part is subtracted, not clamped: 300 - 50.
    assert(width_of("width:calc(50% - 50px);height:10px", "") == 250);
    // `min-width` and `max-width` take the same basis and clamp as before.
    assert(width_of("width:100px;min-width:calc(50% + 100px);height:10px", "") == 400);
    assert(width_of("width:600px;max-width:calc(50% - 10px);height:10px", "") == 290);

    // --- Height, against a block of a height the case names. --------------
    //
    // A percentage height needs a definite containing height, and here the
    // block states one: half of 200 plus 10.
    {
        double got = js.eval(R"JS((function () {
            var wrap = block('height:200px');
            return h(child(wrap, 'height:calc(50% + 10px);width:20px'));
        })())JS").to_number();
        assert(got == 110);
    }
    // And without one it is `auto`, as a bare percentage height is: the share
    // has nothing to take a share of, and the content decides. The length part
    // does not rescue it -- a `calc()` is indefinite as a whole when its
    // percentage is (CSS 2.1 §10.5).
    {
        double with_calc = js.eval(R"JS((function () {
            var wrap = block('');
            var d = child(wrap, 'height:calc(50% + 10px);width:20px');
            d.textContent = 'x';
            return h(d);
        })())JS").to_number();
        double bare = js.eval(R"JS((function () {
            var wrap = block('');
            var d = child(wrap, 'height:50%;width:20px');
            d.textContent = 'x';
            return h(d);
        })())JS").to_number();
        assert(with_calc == bare);
    }

    // --- The edges. ------------------------------------------------------
    //
    // A margin percentage is of the containing block's *width* (CSS 2.1
    // §10.3.1 is explicit that it is not of the height), so `calc(10% + 5px)`
    // in a 600px block is 65 and shifts the box 65px from the block's edge.
    {
        double left = js.eval(R"JS((function () {
            var wrap = block('');
            var d = child(wrap, 'width:100px;height:10px;margin-left:calc(10% + 5px)');
            return x(d) - x(wrap);
        })())JS").to_number();
        assert(left == 65);
    }
    // A padding percentage is of the width too: 60 + 2 = 62 of padding above
    // nothing, in a box whose height is otherwise zero.
    {
        double tall = js.eval(R"JS((function () {
            var wrap = block('');
            return h(child(wrap, 'height:0;padding-top:calc(10% + 2px);width:20px'));
        })())JS").to_number();
        assert(tall == 62);
    }
    // An inset of an absolutely positioned box is of the containing block on
    // the axis it moves along: a tenth of the block's *height* plus 4.
    {
        double top = js.eval(R"JS((function () {
            var wrap = block('position:relative;height:200px');
            var d = child(wrap, 'position:absolute;top:calc(10% + 4px);left:0;width:20px;height:10px');
            return y(d) - y(wrap);
        })())JS").to_number();
        assert(top == 24);
    }
    // A negative inset moves the box the other way, and the signed component
    // is kept as it always was: -10% of 200 is -20, plus 4 is -16.
    {
        double top = js.eval(R"JS((function () {
            var wrap = block('position:relative;height:200px');
            var d = child(wrap, 'position:absolute;top:calc(-10% + 4px);left:0;width:20px;height:10px');
            return y(d) - y(wrap);
        })())JS").to_number();
        assert(top == -16);
    }

    // --- What the cascade still answers on its own. ----------------------
    //
    // A `calc()` with no percentage in it is a length, and a length is the
    // cascade's to resolve: 100 + 2, with no containing block anywhere in it.
    assert(width_of("width:calc(100px + 2px);height:10px", "") == 102);
    // A viewport unit is a length the cascade knows too, and it is the
    // viewport's share by definition -- so this one *is* the viewport, and the
    // assertion says so rather than naming a number.
    {
        double got = js.eval(R"JS((function () {
            var wrap = block('');
            return w(child(wrap, 'width:calc(10vw + 2px);height:10px')) - (window.innerWidth / 10 + 2);
        })())JS").to_number();
        assert(std::abs(got) < 0.5);
    }

    // --- The comparisons, which stay on the viewport. --------------------
    //
    // `min()`, `max()` and `clamp()` compare their operands, and comparing a
    // percentage with a length needs the basis before the comparison can be
    // made at all. The cascade has no basis for these properties, so the
    // comparison is still made against the viewport. Pinned here so that the
    // day it changes it is a change in a suite and not a mystery -- the same
    // reason the width assertion in Phase 195's suite used to be pinned the
    // other way round.
    {
        double got = js.eval(R"JS((function () {
            var wrap = block('');
            return w(child(wrap, 'width:max(50%, 100px);height:10px'));
        })())JS").to_number();
        double viewport = js.eval("window.innerWidth").to_number();
        // Half the viewport, not half the block: 100px loses to it either
        // way, so the answer is the viewport's share and nothing else.
        assert(std::abs(got - viewport / 2.0) < 0.5);
    }

    // --- The invariant, and that it survives being asked twice. ----------
    //
    // Whatever the box is, it is the arithmetic above; and layout runs more
    // than once over a page (a relayout, a table pass, a style read that
    // forces one), so the share is recomputed from the style each time and
    // never added to the last answer. Reading the same box again has to give
    // the same number.
    assert(js.eval(R"JS((function () {
        var wrap = block('');
        var d = child(wrap, 'width:calc(50% + 2px);height:10px');
        var first = w(d);
        void getComputedStyle(d).width;
        var second = w(d);
        return first === second && first === 302 ? 'same' : first + '/' + second;
    })())JS").to_string() == "same");
}