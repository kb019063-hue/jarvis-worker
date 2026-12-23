// Phase 1344, finding 1344: `border-color` is `<color>{1,4}` (CSS
// Backgrounds 3 §2.1) and is one declaration, so an invalid value
// invalidates it whole (CSS Syntax 3 §4.1.4). The engine's one-to-four
// split took the first four tokens and let each longhand parse on its own:
// `border-color: red 5px` coloured the top and bottom edges red and left
// the other two at `currentcolor`, a fifth value was silently dropped, and
// a CSS-wide keyword beside a colour (`red inherit`) kept the colours —
// where Chromium 158 paints `currentcolor` on all four edges and stores
// nothing in the style object. Measured on the probe page the reftest
// holds: every one of those pages differed from Chromium in its border
// ring, and the whole page is identical after the change.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 22 December 2026 at 800x600. Every
// expected pixel below is the browser's; the element's `color` is
// `#336699` so `currentcolor` has a value that is neither black nor the
// background.
TEST(multi_value_border_color_parses_as_one_declaration) {
    using namespace litebird;

    constexpr int kW = 800;
    constexpr int kH = 600;
    const Color white(255, 255, 255, 255);

    auto render = [&](const std::string& css, const std::string& body) {
        auto doc = HtmlParser::parse("<!doctype html><style>html,body{margin:0;background:#ffffff}" +
                                     css + "</style>" + body);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(white);
        bmp.render(list);
        return bmp;
    };
    // The four mid-edge samples of an 80x60 border box at (20, top), five
    // pixels of border: the middle of each band, clear of the corners.
    auto edges_of = [&](const BitmapRenderer& bmp, int top, Color t, Color r, Color b, Color l) {
        assert(bmp.get_pixel(60, top + 2) == t);
        assert(bmp.get_pixel(97, top + 30) == r);
        assert(bmp.get_pixel(60, top + 57) == b);
        assert(bmp.get_pixel(22, top + 30) == l);
    };
    const Color red(255, 0, 0, 255);
    const Color green(0, 128, 0, 255);
    const Color blue(0, 0, 255, 255);
    const Color yellow(255, 255, 0, 255);
    const Color current(51, 102, 153, 255);   // #336699, the element's color

    const std::string base =
        "div{position:absolute;box-sizing:border-box;width:80px;height:60px;"
        "border-width:5px;border-style:solid;color:#336699}";

    // --- Four values, one per edge: the valid case, unchanged --------------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border-color:red green blue yellow}",
            "<div id=a></div>");
        edges_of(bmp, 20, red, green, blue, yellow);
    }

    // --- A currentcolor among colours is a colour, not a keyword alone -----
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border-color:red currentcolor blue green}",
            "<div id=a></div>");
        edges_of(bmp, 20, red, current, blue, green);
    }

    // --- A width beside a colour: the declaration colours no edge ----------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border-color:red 5px}",
            "<div id=a></div>");
        edges_of(bmp, 20, current, current, current, current);
    }

    // --- A fifth value is not four: the declaration is invalid -------------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border-color:red green blue yellow black}",
            "<div id=a></div>");
        edges_of(bmp, 20, current, current, current, current);
    }

    // --- A colour that is not a colour beside two that are -----------------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border-color:red green notacolor}",
            "<div id=a></div>");
        edges_of(bmp, 20, current, current, current, current);
    }

    // --- A CSS-wide keyword is the whole value, never one side of it -------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border-color:red inherit}",
            "<div id=a></div>");
        edges_of(bmp, 20, current, current, current, current);
    }

    // --- The invalid declaration loses to nothing: an earlier one stands ---
    // Chromium drops the invalid declaration from the cascade, so the blue
    // written before it still colours all four edges; the split used to
    // apply `red` over it on the top and bottom.
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border-color:blue;border-color:red 5px}",
            "<div id=a></div>");
        edges_of(bmp, 20, blue, blue, blue, blue);
    }
}
