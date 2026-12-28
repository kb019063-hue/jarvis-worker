// Phase 892, finding 892: a negative percentage is a share of the containing
// block like any other, where it used to be dropped. The cascade stored -5% as
// -5, and layout read a percentage below zero as "no percentage", so
// `margin-left: -5%` was 0 and `width: calc(300px - 25%)` was `auto`.
//
// Every case is measured in a 400px by 200px block with `overflow: hidden`, so
// a margin cannot collapse through it, and each expected value is the standard's
// arithmetic on that block, written here by hand. The controls are the cases
// that already worked (a positive share, and a `calc()` whose share is
// positive), so that a fix which simply made every percentage positive would
// fail one of them. The refusals are the declarations the standard does not let
// a negative value into: a width and a padding are not negative.
TEST(a_negative_percentage_is_a_share_of_the_containing_block) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        function block() {
            var wrap = document.createElement('div');
            wrap.setAttribute('style', 'width:400px;height:200px;overflow:hidden;position:relative');
            document.body.appendChild(wrap);
            return wrap;
        }
        // One child of a block, styled by `declaration`, with a one-pixel child
        // of its own so that its padding can be read as an offset. The child
        // is 20px high unless the declaration says otherwise, since a later
        // declaration wins.
        function measure(declaration, metric) {
            var wrap = block();
            var d = document.createElement('div');
            d.setAttribute('style', 'height:20px;' + declaration);
            wrap.appendChild(d);
            var inner = document.createElement('div');
            inner.setAttribute('style', 'height:1px');
            d.appendChild(inner);
            var b = wrap.getBoundingClientRect();
            var r = d.getBoundingClientRect();
            var i = inner.getBoundingClientRect();
            if (metric === 'x') return r.left - b.left;
            if (metric === 'y') return r.top - b.top;
            if (metric === 'w') return r.width;
            if (metric === 'h') return r.height;
            return i.left - r.left;   // 'pad': the padding-left the child has
        }
    )JS");

    struct Case {
        const char* metric;
        const char* declaration;
        double expected;
    };
    const Case cases[] = {
        // A negative share of a margin is a margin: -5% of 400px is -20.
        {"x", "margin-left:-5%", -20},
        {"x", "margin-left:calc(0px - 5%)", -20},
        {"x", "margin-left:calc(100px - 10%)", 60},
        {"y", "margin-top:calc(30px - 5%)", 10},
        {"x", "margin-left:calc(5% - 30px)", -10},   // control: a positive share
        {"x", "margin-left:5%", 20},                 // control: a positive share

        // A negative share in a width, a height or a padding is an answer to be
        // clamped or refused, not a share: the result is never below 0.
        {"w", "width:calc(300px - 25%)", 200},       // 300 - 100
        {"h", "height:calc(100px - 25%)", 50},       // 100 - 50 (25% of 200)
        {"w", "width:calc(100% - 25%)", 300},        // control: a positive share
        {"pad", "padding-left:calc(60px - 5%)", 40}, // 60 - 20
        {"pad", "padding-left:calc(10px - 25%)", 0}, // clamped: -90 is 0
        {"w", "width:calc(10px - 25%)", 0},          // clamped: -90 is 0
        {"w", "width:-5%", 400},                     // refused: auto fills the block
        {"pad", "padding-left:-5%", 0},              // refused: not a padding
        {"pad", "padding:0 0 0 calc(60px - 5%)", 40},  // the shorthand: 60 - 20
        {"pad", "padding:0 0 0 calc(10px - 25%)", 0},  // the shorthand: clamped

        // An absolutely positioned box: insets are shares of the block's sides.
        {"x", "position:absolute;left:calc(100px - 10%);top:calc(50px - 10%);width:20px;height:20px", 60},
        {"y", "position:absolute;left:calc(100px - 10%);top:calc(50px - 10%);width:20px;height:20px", 30},
    };

    std::string failures;
    for (const Case& c : cases) {
        std::string script = "measure('";
        script += c.declaration;
        script += "', '";
        script += c.metric;
        script += "')";
        const double got = js.eval(script).to_number();
        if (got < c.expected - 0.01 || got > c.expected + 0.01) {
            failures += std::string(c.declaration) + " (" + c.metric + "): got " +
                        std::to_string(got) + ", the standard says " + std::to_string(c.expected) + "\n";
        }
    }
    if (!failures.empty()) std::cerr << failures;
    assert(failures.empty());
}
