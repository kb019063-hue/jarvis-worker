// Phase 1270, finding 1270: a `min()`, `max()` or `clamp()` comparing a
// percentage against a length is answered against the containing block.
//
// Phase 755 gave every box length's `calc()` percentage the containing block,
// but left the comparisons on the viewport: `split_calc_percentage` could not
// split `min(50%, 400px)` into a length and a share, because which of the two
// wins is a question of magnitudes and a percentage is not one until it has a
// block to be a share of. So the cascade evaluated the whole expression against
// the viewport and `width: min(50%, 400px)` in a 600px block came back as the
// viewport's 400, not the block's 300.
//
// The expression is now kept whole (`CalcParts::Deferred`) and
// `LayoutBox::resolve_percentages` evaluates it with the basis the property
// asks for. Every case below is measured against a block of a width the case
// names, so the number it expects is arithmetic a reader can do. The viewport
// appears only in the two cases that are *not* a basis question and so are
// still the cascade's to answer.
TEST(a_min_max_clamp_percentage_compares_against_the_containing_block) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    // One block per case, of a width the case names, and one child in it.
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

    auto width_of = [&js](const std::string& declaration, const std::string& block_style) {
        std::string script;
        script += "(function () { var wrap = block('";
        script += block_style;
        script += "'); var d = document.createElement('div'); d.setAttribute('style', '";
        script += declaration;
        script += "'); wrap.appendChild(d); return w(d); }())";
        return js.eval(script).to_number();
    };

    // --- The width, against a 600px block. -------------------------------
    //
    // Half the block is 300, so `min` takes the share and `max` takes the
    // 400px. On the engine before this both were answered against the
    // viewport's 800: `min(50%, 400px)` was 400 and `max(50%, 400px)` was 400.
    assert(width_of("width:min(50%, 400px);height:10px", "") == 300);
    assert(width_of("width:max(50%, 400px);height:10px", "") == 400);
    // The order of the operands does not matter.
    assert(width_of("width:min(500px, 50%);height:10px", "") == 300);
    assert(width_of("width:max(100px, 75%);height:10px", "") == 450);
    // A quarter of the block is 150, three quarters is 450.
    assert(width_of("width:min(25%, 500px);height:10px", "") == 150);
    assert(width_of("width:max(75%, 100px);height:10px", "") == 450);
    // `clamp(100px, 50%, 400px)`: the preferred value is half the block, 300,
    // which is between the two limits.
    assert(width_of("width:clamp(100px, 50%, 400px);height:10px", "") == 300);
    // A `min()` of two lengths is a length, and the cascade answers it as it
    // always did -- no basis is needed.
    assert(width_of("width:min(1px, 2px);height:10px", "") == 1);
    // A `calc()` sum with a comparison inside it takes the same basis:
    // 10px + min(50%, 400px) is 10 + 300.
    assert(width_of("width:calc(10px + min(50%, 400px));height:10px", "") == 310);
    // The basis decides which operand wins: half of 300 is 150, and half of
    // 1000 is 500.
    assert(width_of("width:min(50%, 400px);height:10px", "width:300px") == 150);
    assert(width_of("width:max(50%, 400px);height:10px", "width:1000px") == 500);
    // `clamp`'s limits are answered too: half of 1000 is 500, so the upper
    // limit 400 wins; half of 100 is 50, so the lower limit 100 wins.
    assert(width_of("width:clamp(100px, 50%, 400px);height:10px", "width:1000px") == 400);
    assert(width_of("width:clamp(100px, 50%, 400px);height:10px", "width:100px") == 100);
    // A negative share is a magnitude like any other, and a width is clamped
    // at zero where it is used: `min(-50%, 400px)` is -300, which is 0.
    assert(width_of("width:min(-50%, 400px);height:10px", "") == 0);

    // --- The font-relative units. ---------------------------------------
    //
    // `em` is the element's own font size and `rem` the root's. Both are
    // settled by the cascade before it keeps the expression, so the
    // comparison is against those pixels and not against the 16px a
    // layout-time evaluator defaults to: a 25px font makes `min(50%, 10em)`
    // in a 600px block the smaller of 300 and 250.
    assert(width_of("width:min(50%, 10em);height:10px;font-size:25px", "") == 250);
    assert(width_of("width:max(50%, 10em);height:10px;font-size:25px", "") == 300);
    // A `rem` is the root's font size, so the same expression with the root
    // at 20px is the smaller of 300 and 200.
    {
        TestPage root_page(TestPage::WithUrl{});
        JsInterpreter& rjs = root_page.js;
        rjs.load_page(
            "<!DOCTYPE html><html style=\"font-size:20px\"><head><title>1270</title></head><body>"
            "<div id=w style=\"width:600px\">"
            "<div id=a style=\"width:min(50%, 10rem)\"></div>"
            "<div id=b style=\"width:max(50%, 10rem)\"></div>"
            "</div></body></html>");
        rjs.notify_document_loaded();
        auto rw = [&rjs](const char* id) {
            std::string script = "document.getElementById('";
            script += id;
            script += "').getBoundingClientRect().width";
            return rjs.eval(script).to_number();
        };
        assert(rw("a") == 200);
        assert(rw("b") == 300);
    }
    // `text-indent` takes the same two units: with a 25px font,
    // `min(50%, 2em)` in a 400px block is the smaller of 200 and 50.
    {
        double indent = js.eval(R"JS((function () {
            var wrap = block('width:400px');
            var d = document.createElement('div');
            d.setAttribute('style', 'font-size:25px;text-indent:min(50%, 2em)');
            var s = document.createElement('span');
            s.textContent = 'x';
            d.appendChild(s);
            wrap.appendChild(d);
            return Math.round(s.getBoundingClientRect().left * 1000) / 1000 - x(d);
        })())JS").to_number();
        assert(indent == 50);
    }

    // --- The height, against a block of a height the case names. ---------
    //
    // Half of 200 is 100, so `min` takes the share.
    {
        double got = js.eval(R"JS((function () {
            var wrap = block('height:200px');
            return h(child(wrap, 'height:min(50%, 100px);width:20px'));
        })())JS").to_number();
        assert(got == 100);
    }
    // A percentage height with no definite containing height is `auto`, and
    // the comparison does not rescue it: `min(50%, 100px)` is indefinite as a
    // whole, exactly as a bare `height: 50%` is (CSS 2.1 §10.5).
    {
        double with_min = js.eval(R"JS((function () {
            var wrap = block('');
            var d = child(wrap, 'height:min(50%, 100px);width:20px');
            d.textContent = 'x';
            return h(d);
        })())JS").to_number();
        double bare = js.eval(R"JS((function () {
            var wrap = block('');
            var d = child(wrap, 'height:50%;width:20px');
            d.textContent = 'x';
            return h(d);
        })())JS").to_number();
        assert(with_min == bare);
    }
    // A `min-height` is the exception: its percentage against no height is
    // `auto`, which is worth 0, so the comparison is still made and
    // `max(50%, 100px)` is 100 (Chromium 158; CSS 2.1 §10.7).
    {
        double got = js.eval(R"JS((function () {
            var wrap = block('');
            return h(child(wrap, 'min-height:max(50%, 100px);width:20px'));
        })())JS").to_number();
        assert(got == 100);
    }
    // And with a definite height the same expression is half of it: 200.
    {
        double got = js.eval(R"JS((function () {
            var wrap = block('height:400px');
            return h(child(wrap, 'min-height:max(50%, 100px);width:20px'));
        })())JS").to_number();
        assert(got == 200);
    }

    // --- The edges. ------------------------------------------------------
    //
    // A margin percentage is of the containing block's *width* (CSS 2.1
    // §10.3.1), so `min(50%, 400px)` shifts the box 300 from the block's edge.
    {
        double left = js.eval(R"JS((function () {
            var wrap = block('');
            var d = child(wrap, 'width:100px;height:10px;margin-left:min(50%, 400px)');
            return x(d) - x(wrap);
        })())JS").to_number();
        assert(left == 300);
    }
    // A padding percentage is of the width too: 300 of padding above nothing,
    // in a box whose height is otherwise zero.
    {
        double tall = js.eval(R"JS((function () {
            var wrap = block('');
            return h(child(wrap, 'height:0;padding-top:min(50%, 400px);width:20px'));
        })())JS").to_number();
        assert(tall == 300);
    }
    // A relative inset is of the containing block on the axis it moves along:
    // half the block's width, 300, and half its height, 100.
    {
        double left = js.eval(R"JS((function () {
            var wrap = block('height:200px;position:relative');
            var d = child(wrap, 'position:relative;left:min(50%, 400px)');
            return x(d) - x(wrap);
        })())JS").to_number();
        assert(left == 300);
    }
    {
        double top = js.eval(R"JS((function () {
            var wrap = block('height:200px;position:relative');
            var d = child(wrap, 'position:relative;top:min(50%, 200px)');
            return y(d) - y(wrap);
        })())JS").to_number();
        assert(top == 100);
    }
    // `text-indent` is of the block's own content width: half of 600 is 300,
    // and the first line starts there. The first word is spanned so its left
    // edge is the indent (`Range.getBoundingClientRect` is not implemented).
    {
        double indent = js.eval(R"JS((function () {
            var wrap = block('');
            var d = document.createElement('div');
            d.setAttribute('style', 'text-indent:min(50%, 400px)');
            var s = document.createElement('span');
            s.textContent = 'x';
            d.appendChild(s);
            wrap.appendChild(d);
            return Math.round(s.getBoundingClientRect().left * 1000) / 1000 - x(d);
        })())JS").to_number();
        assert(indent == 300);
    }

    // --- What the cascade still answers on its own. ----------------------
    //
    // A bare percentage and a `calc()` of one take the block as they always
    // have; the comparison lands on the same number.
    assert(width_of("width:50%;height:10px", "") == 300);
    assert(width_of("width:calc(50%);height:10px", "") == 300);
    // A unit nothing here resolves is not a basis question, and the cascade's
    // own resolver still answers it against the viewport: `min(10vw, 400px)`
    // is the smaller of a tenth of the viewport and 400px.
    {
        double got = js.eval(R"JS((function () {
            var wrap = block('');
            return w(child(wrap, 'width:min(10vw, 400px);height:10px'));
        })())JS").to_number();
        double viewport = js.eval("window.innerWidth").to_number();
        assert(std::abs(got - std::min(viewport / 10.0, 400.0)) < 0.5);
    }
}
