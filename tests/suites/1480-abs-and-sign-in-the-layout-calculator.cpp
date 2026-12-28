// Phase 1480, finding 1480: `abs()` and `sign()` are math functions like the
// others (CSS Values 4 §10.9 and §10.10), and the layout's own calculator knew
// neither — `width: abs(-4em)` was laid out `auto` and `width:
// calc(abs(4em))` computed `0px` where Chromium 158 answers `64px`. Both are
// answered now, a `sign()` makes the 1, 0 or -1 it is, and a length beside a
// percentage inside `abs()` is kept whole and answered against the block, so
// `width: abs(50% - 10px)` in an 800px box is 390 and no longer the viewport's
// answer. A math function that makes no length is no declaration: `sign(-4em)`,
// `calc(0)`, `abs(0)` and `abs(-4em) + 4px` read back `""` and leave the box
// `auto`. Every string below was read from Chromium 158.0.8127.0 and from this
// engine through the same script (`/tmp/ab/p7{,c}.js`); the one reading the two
// still differ on — `abs(0px)`'s canonical form, `calc(0px)` in the browser —
// is Phase 907's echo lane and is asserted here by its computed value alone.
// In a page nobody has laid out a width keeps the negative its cascade computed
// (`calc(8px * sign(-4em))` is `-8px`), and the last group lays one out: the
// zero Chromium gives it.
//
// The echo is a cascade answer and needs no layout, so the first three groups
// ask the DOM. A used length is the block's, so the last group walks the tree
// the way Phase 1006's suite does.
TEST(abs_and_sign_in_the_layout_calculator) {
    using namespace litebird;
    TestPage page;
    page.load(
        "<!doctype html><html><body style='margin:0'>"
        "<div id='box' style='width:800px;height:400px'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    const std::string at =
        "function at(prop, v) { var e = document.createElement('div');"
        " document.getElementById('box').appendChild(e);"
        " e.setAttribute('style', prop + ': ' + v);"
        " return JSON.stringify(e.style.getPropertyValue(prop)) + ' / ' +"
        " JSON.stringify(getComputedStyle(e).getPropertyValue(prop)); }";

    {
        // A function that makes a length stands where a length does, with no
        // `calc()` around it, in every slot the engine has for one.
        assert(ask(at + "return [at('width', 'abs(-4em)'),"
                          " at('width', 'calc(abs(4em))'),"
                          " at('height', 'abs(-4em)'),"
                          " at('margin-left', 'abs(-1em)'),"
                          " at('padding-left', 'abs(-1em)'),"
                          " at('margin-top', 'abs(-1em)'),"
                          " at('text-indent', 'abs(-1em)'),"
                          " at('width', 'abs(0px)')].join('|');") ==
               "\"abs(-4em)\" / \"64px\"|\"abs(4em)\" / \"64px\"|"
               "\"abs(-4em)\" / \"64px\"|\"abs(-1em)\" / \"16px\"|"
               "\"abs(-1em)\" / \"16px\"|\"abs(-1em)\" / \"16px\"|"
               "\"abs(-1em)\" / \"16px\"|\"abs(0px)\" / \"0px\"");
    }
    {
        // The comparisons and products take it as an operand, and a product is
        // echoed with its folded number first and the kept call after it.
        assert(ask(at + "return [at('width', 'min(abs(-4em), 100px)'),"
                          " at('width', 'max(abs(-1em), 10px)'),"
                          " at('width', 'clamp(1px, abs(-4em), 100px)'),"
                          " at('width', 'calc(abs(4em) * 2)'),"
                          " at('width', 'calc(abs(-4em) - 4px)')].join('|');") ==
               "\"min(abs(-4em), 100px)\" / \"64px\"|"
               "\"max(abs(-1em), 10px)\" / \"16px\"|"
               "\"clamp(1px, abs(-4em), 100px)\" / \"64px\"|"
               "\"calc(2 * abs(4em))\" / \"128px\"|"
               "\"calc(-4px + abs(-4em))\" / \"60px\"");
    }
    {
        // A `sign()` is kept as a factor where the references keep it, and a
        // number slot reads the number an `abs()` makes. The used length a
        // kept `sign()` gives is the last group's.
        assert(ask(at + "return [at('width', 'calc(sign(-4em) * 8px)'),"
                          " at('width', 'calc(sign(0em) * 8px)'),"
                          " at('z-index', 'calc(abs(-3))')].join('|');") ==
               "\"calc(8px * sign(-4em))\" / \"-8px\"|"
               "\"calc(8px * sign(0em))\" / \"0px\"|\"calc(3)\" / \"3\"");
    }
    {
        // A function that makes no length is no declaration at all, and text
        // joined to one by an operator is no value: the box keeps the `auto`
        // width it had.
        assert(ask(at + "return [at('width', 'abs(-4em) + 4px'),"
                          " at('width', 'sign(-4em)'),"
                          " at('width', 'calc(0)'),"
                          " at('width', 'abs(0)')].join('|');") ==
               "\"\" / \"auto\"|\"\" / \"auto\"|"
               "\"\" / \"auto\"|\"\" / \"auto\"");
    }

    // A used length is the block's: 50% - 10px of the 800px box is 390, 25% -
    // 4px of the 400px one is 96, and a `sign()` of -4em turns 8px into the
    // zero a width clamps to where Chromium 158 answers the same.
    auto used = [&](const std::string& style) {
        auto doc = HtmlParser::parse(
            "<!doctype html><body style=\"margin:0\">"
            "<div id=wrap style=\"width:800px;height:400px\">"
            "<div id=t style=\"" + style + "\"></div></div>");
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 400.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 400.0f);
        assert(root);
        Rect found{};
        bool hit = false;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& b) {
                if (!b || hit) return;
                if (b->node && b->node->is_element() &&
                    b->node->as_element()->get_attribute("id") == "t") {
                    found = b->dimensions.border_box();
                    hit = true;
                    return;
                }
                for (const auto& ch : b->children) walk(ch);
            };
        walk(root);
        assert(hit);
        return std::to_string(static_cast<int>(found.width + 0.5f)) + "x" +
               std::to_string(static_cast<int>(found.height + 0.5f)) + " at " +
               std::to_string(static_cast<int>(found.x + 0.5f));
    };
    assert(used("width: abs(50% - 10px)") == "390x0 at 0");
    assert(used("height: abs(25% - 4px)") == "800x96 at 0");
    assert(used("width: max(abs(50% - 10px), 100px)") == "390x0 at 0");
    assert(used("width: clamp(1px, abs(50% - 10px), 100px)") == "100x0 at 0");
    assert(used("width: calc(abs(50% - 10px))") == "390x0 at 0");
    assert(used("width: calc(sign(-4em) * 8px)") == "0x0 at 0");
    assert(used("margin-left: abs(50% - 10px)") == "410x0 at 390");
    assert(used("width: abs(-4em) + 4px") == "800x0 at 0");
}
