// Phase 1382, finding 1382: `margin`, `padding`, `border-width`,
// `border-style` and `inset` are `<value>{1,4}` and `border` is
// `<'line-width> || <'line-style'> || <color>` -- each is one declaration,
// so a component the grammar refuses invalidates it whole (CSS Syntax 3
// §4.1.4) and a CSS-wide keyword is the whole value, never one side beside
// another (CSS Cascade 5 §2). The engine's one-to-four split copied each
// token into its side and let `apply_longhand` keep whatever parsed, and
// the `border` expansion took the last width and the last colour it saw:
// Chromium 158 drops the declaration, so an earlier one stands and nothing
// paints from the invalid value. Measured on the pages below before the
// change, every invalid case differed from Chromium in paint (the family
// probe page's 9,664 pixels); after it, each expected pixel is the
// browser's.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 7 December 2026 at 800x600. Cases that
// lean on the used `medium` border width with no width written, on dash
// phase, or on `var()` are held out: those differ from Chromium for
// reasons of their own and are filed beside this row.
TEST(an_invalid_token_in_a_box_shorthand_leaves_the_others_applied) {
    using namespace litebird;

    constexpr int kW = 800;
    constexpr int kH = 600;
    const Color white(255, 255, 255, 255);
    const Color green(0, 128, 0, 255);
    const Color black(0, 0, 0, 255);
    const Color red(255, 0, 0, 255);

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
    // A box of the base geometry at (left, top), green so both its presence
    // and its edges read off one pixel.
    const std::string base =
        "div{position:absolute;box-sizing:border-box;width:80px;height:60px;background:#008000}";

    // --- `margin: 1px red`: the colour is not a length, so the whole -----
    // declaration goes and the margin-left written before it stands: the
    // box's border box begins at 20 + 50, not at 20 and not at 20 + 1.
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;margin-left:50px;margin:1px red}",
            "<div id=a></div>");
        assert(bmp.get_pixel(71, 50) == green);
        assert(bmp.get_pixel(40, 50) == white);
    }

    // --- A CSS-wide keyword beside a component invalidates the margin ----
    // Chromium drops `1px inherit` whole; the split used to write
    // `inherit` into the left as a length of zero over the 50px.
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;margin-left:50px;margin:1px inherit}",
            "<div id=a></div>");
        assert(bmp.get_pixel(71, 50) == green);
        assert(bmp.get_pixel(40, 50) == white);
    }

    // --- A fifth value is not four --------------------------------------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;margin-left:50px;margin:1px 2px 3px 4px 5px}",
            "<div id=a></div>");
        assert(bmp.get_pixel(71, 50) == green);
        assert(bmp.get_pixel(40, 50) == white);
    }

    // --- `padding: 1px red` beside a padding-left that stands ------------
    // The box is content-box: with the 9px left padding kept the border box
    // runs to 20 + 80 + 9, and the green background covers the padding.
    {
        const BitmapRenderer bmp = render(
            "div{position:absolute;box-sizing:content-box;width:80px;height:60px;background:#008000}"
            "#a{left:20px;top:20px;padding-left:9px;padding:1px red}",
            "<div id=a></div>");
        assert(bmp.get_pixel(105, 50) == green);
        assert(bmp.get_pixel(112, 50) == white);
    }

    // --- `border-width: 1px nonsense`: the earlier 5px stands ------------
    // The ring stays five pixels of the colour the rule set; the split used
    // to keep `1px` on the top and bottom and read `nonsense` as zero on
    // the sides.
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border-style:solid;border-color:#000000;"
                  "border-width:5px;border-width:1px nonsense}",
            "<div id=a></div>");
        assert(bmp.get_pixel(21, 50) == black);
        assert(bmp.get_pixel(60, 21) == black);
        assert(bmp.get_pixel(60, 50) == green);
    }

    // --- `border-style: solid dashed bogus`: the earlier solid stands ----
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border-width:5px;border-color:#000000;"
                  "border-style:solid;border-style:solid dashed bogus}",
            "<div id=a></div>");
        assert(bmp.get_pixel(21, 50) == black);
        assert(bmp.get_pixel(97, 50) == black);
        assert(bmp.get_pixel(60, 50) == green);
    }

    // --- `inset: 1px red` beside the left and top that stand -------------
    // Chromium reads `left: 60px; top: 20px`; the split used to write the
    // `1px` into the top and read the `red` as zero on every side.
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:60px;top:20px;inset:1px red}",
            "<div id=a></div>");
        assert(bmp.get_pixel(61, 50) == green);
        assert(bmp.get_pixel(40, 50) == white);
    }

    // --- The `border` shorthand: two widths in one declaration -----------
    // `border: 1px solid red 2px` is invalid whole, so the box wears no
    // border at all -- green to the edge where the split used to paint a
    // two-pixel red ring.
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border:1px solid red 2px}",
            "<div id=a></div>");
        assert(bmp.get_pixel(20, 50) == green);
        assert(bmp.get_pixel(99, 50) == green);
    }

    // --- Two widths, the other order -------------------------------------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border:1px 2px solid red}",
            "<div id=a></div>");
        assert(bmp.get_pixel(20, 50) == green);
        assert(bmp.get_pixel(99, 50) == green);
    }

    // --- Two styles: `none` then `solid` ---------------------------------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border:none solid}",
            "<div id=a></div>");
        assert(bmp.get_pixel(20, 50) == green);
    }

    // --- Two colours ------------------------------------------------------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border:1px solid red blue}",
            "<div id=a></div>");
        assert(bmp.get_pixel(20, 50) == green);
        assert(bmp.get_pixel(99, 50) == green);
    }

    // --- A keyword beside a component of `border` -------------------------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border:1px solid inherit}",
            "<div id=a></div>");
        assert(bmp.get_pixel(20, 50) == green);
    }

    // --- Controls: the valid forms split exactly as they did -------------
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;margin:10px 20px}",
            "<div id=a></div>");
        assert(bmp.get_pixel(41, 50) == green);
        assert(bmp.get_pixel(30, 50) == white);
    }
    {
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border:5px solid #000000}",
            "<div id=a></div>");
        assert(bmp.get_pixel(21, 50) == black);
        assert(bmp.get_pixel(60, 50) == green);
    }
    {
        // `border: none red` is one style and one colour: valid, and it
        // paints no border.
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border:none red}",
            "<div id=a></div>");
        assert(bmp.get_pixel(20, 50) == green);
    }
    {
        // `thin` is a line width of one pixel wherever a border width is
        // read (CSS Backgrounds 3 §3): the used ring is one pixel, not the
        // zero the length parser reads for an unknown unit.
        const BitmapRenderer bmp = render(
            base + "#a{left:20px;top:20px;border-style:solid;border-color:#000000;"
                  "border-width:thin}",
            "<div id=a></div>");
        assert(bmp.get_pixel(20, 50) == black);
        assert(bmp.get_pixel(21, 50) == green);
        assert(bmp.get_pixel(60, 50) == green);
    }
}
