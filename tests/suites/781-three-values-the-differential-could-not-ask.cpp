// Phase 781, finding 781: three properties the selector differential measured
// and then had to drop, because this engine reads them back differently from
// both of its references. Phase 751's census (docs/findings/751) excluded
// `outline-width` on 64 of 400 selectors, `scroll-margin-top` on 40 and
// `inset-block-start` on 22: on every one of those the two references agreed
// with each other and the engine did not. This suite holds the three to what
// the references say, so that the differential can ask them again.
//
// Every expected value below was taken from jsdom 31.0.0 and Chromium 158.0.0
// through the differential's own probes (tools/selectors/diff_selectors.py's
// run_jsdom / run_chromium), and the two agreed on all of them. Where they
// disagree with the spec's text, the reference's answer is the one written
// here and the disagreement is named at the assertion.
//
// The three defects, as the source stood:
//
// * `outline-width` was zeroed when `outline-style` was `none` -- CSS UI 4
//   §2.1's computed-value line. Both references keep the declared length, and
//   `border-top-width` shows the rule does apply to a border: `7px` with no
//   style reads `0px` for the border and `7px` for the outline.
// * the logical insets were stored nowhere: `inset-block-start: 7px` read `""`.
//   The computed value is the declaration's own -- a percentage stays a
//   percentage, `auto` stays `auto`, a writing mode changes neither (CSS
//   Logical 1 §4) -- and the two shorthands expand into their pairs.
// * `scroll-margin` and `scroll-padding` were consumed and dropped (`""` for
//   every longhand), the shorthand stored whole and its longhands unknown.
//   `scroll-margin-*` starts at `0px` and may be negative, `scroll-padding-*`
//   starts at `auto`, may be a percentage and may not be negative (CSS Scroll
//   Snap 1 §4-5).
TEST(the_three_computed_values_the_selector_differential_could_not_ask) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>781</title><style>"
        // 1. outline widths: a length with no style at all, a rounded one, a
        //    keyword, and a border beside them for the rule that does apply.
        "#o1 { outline-width: 7px }"
        "#o2 { outline-style: solid; outline-width: 7.4px }"
        "#o3 { outline-style: none; outline-width: 3.7px }"
        "#o4 { outline-width: thin }"
        "#o5 { outline-width: medium }"
        "#o6 { outline-width: 0.4px }"
        "#b1 { border-top-width: 7px }"
        "#b2 { border-top-style: solid; border-top-width: 7.4px }"
        // 2. logical insets: longhands, a percentage, a negative, `auto`, the
        //    two shorthands, and a child for the initial value.
        "#i1 { inset-block-start: 7px; inset-inline-start: 3px }"
        "#i2 { inset-block-start: 50% }"
        "#i3 { inset-inline-start: -7px }"
        "#i4 { inset-block: 1px 2px }"
        "#i5 { inset-inline: 1px 2px }"
        "#i6 { inset-block-start: 7px }"
        // 3. scroll margins and paddings.
        "#s1 { scroll-margin-top: 7px }"
        "#s2 { scroll-margin-top: -7px }"
        "#s3 { scroll-margin: 1px 2px 3px 4px }"
        "#s4 { scroll-padding-left: 7px }"
        "#s5 { scroll-padding-top: 10% }"
        "#s6 { scroll-padding: 5px }"
        "#s7 { scroll-margin-top: 9px }"
        "</style></head><body>"
        "<div id=o1></div><div id=o2></div><div id=o3></div><div id=o4></div><div id=o5></div>"
        "<div id=o6></div><div id=b1></div><div id=b2></div>"
        "<div id=i1></div><div id=i2></div><div id=i3></div><div id=i4></div><div id=i5></div>"
        "<div id=i6><span id=i6k style='display:block'>k</span></div>"
        "<div id=s1></div><div id=s2></div><div id=s3></div><div id=s4></div><div id=s5></div>"
        "<div id=s6></div><div id=s7></div>"
        "</body></html>");
    js.notify_document_loaded();
    auto cs = [&](const char* id, const char* property) {
        return js.eval(std::string("getComputedStyle(document.getElementById('") + id + "')).getPropertyValue('" +
                       property + "')")
            .to_string();
    };

    // ---- 1. a width is a width, and only a drawn border loses it ----------
    //
    // jsdom 31 and Chromium 158: `#o1` 7px, `#o2` 7px (7.4 floors),
    // `#o3` 3px (3.7 floors -- the `none` does not zero it), `#o4` 1px,
    // `#o5` 3px, `#o6` 1px (0.4 rounds up to the least drawn width).
    {
        assert(cs("o1", "outline-width") == "7px");
        assert(cs("o2", "outline-width") == "7px");
        assert(cs("o3", "outline-width") == "3px");
        assert(cs("o4", "outline-width") == "1px");
        assert(cs("o5", "outline-width") == "3px");
        assert(cs("o6", "outline-width") == "1px");
        // The control: the same declaration on a border is 0px when nobody
        // drew it, and 7px when somebody did. If this read 7px, the rule that
        // zeroes a width would have been deleted rather than narrowed.
        assert(cs("b1", "border-top-width") == "0px");
        assert(cs("b2", "border-top-width") == "7px");
        // An outline nobody declared is `medium`, and reads 3px: jsdom 31 and
        // Chromium 158 both answer `3px` for a plain div (and the conformance
        // corpus records this in tests/dom-conformance/README.md).
        assert(cs("o4", "outline-style") == "none");
        assert(cs("i1", "outline-width") == "3px");
    }

    // ---- 2. the logical insets are read back as they were declared --------
    //
    // jsdom 31 and Chromium 158 agree on every value here. The percentage and
    // the negative stay as written: resolution needs a layout this property
    // does not ask for, and neither reference resolves them either.
    {
        assert(cs("i1", "inset-block-start") == "7px");
        assert(cs("i1", "inset-block-end") == "auto");
        assert(cs("i1", "inset-inline-start") == "3px");
        assert(cs("i1", "inset-inline-end") == "auto");
        assert(cs("i2", "inset-block-start") == "50%");
        assert(cs("i3", "inset-inline-start") == "-7px");
        // `inset-block: 1px 2px` is start then end, as `gap` is row then
        // column; `inset-inline` the same across the inline axis.
        assert(cs("i4", "inset-block-start") == "1px" && cs("i4", "inset-block-end") == "2px");
        assert(cs("i5", "inset-inline-start") == "1px" && cs("i5", "inset-inline-end") == "2px");
        // The shorthand reads back whole, and collapsed when the pair is one
        // value: both references answer "1px 2px" here and "50% auto" for a
        // pair that is not equal.
        assert(cs("i4", "inset-block") == "1px 2px");
        assert(cs("i2", "inset-block") == "50% auto");
        // The initial value, and no inheritance: a child of a box with a
        // logical inset of its own reads `auto` (jsdom 31, Chromium 158).
        assert(cs("i6k", "inset-block-start") == "auto");
        assert(cs("i6k", "inset-inline-start") == "auto");
    }

    // ---- 3. scroll margins and paddings -----------------------------------
    {
        assert(cs("s1", "scroll-margin-top") == "7px");
        assert(cs("s2", "scroll-margin-top") == "-7px"); // may be negative
        // `scroll-margin: 1px 2px 3px 4px` is top, right, bottom, left, and
        // the shorthand reads back the four (both references).
        assert(cs("s3", "scroll-margin-top") == "1px" && cs("s3", "scroll-margin-right") == "2px" &&
               cs("s3", "scroll-margin-bottom") == "3px" && cs("s3", "scroll-margin-left") == "4px");
        assert(cs("s3", "scroll-margin") == "1px 2px 3px 4px");
        assert(cs("s4", "scroll-padding-left") == "7px");
        assert(cs("s5", "scroll-padding-top") == "10%");
        // One value is all four, and the initial value of a padding is `auto`
        // where a margin's is `0px` (both references).
        assert(cs("s6", "scroll-padding-top") == "5px" && cs("s6", "scroll-padding-right") == "5px" &&
               cs("s6", "scroll-padding-bottom") == "5px" && cs("s6", "scroll-padding-left") == "5px");
        assert(cs("s6", "scroll-padding") == "5px");
        assert(cs("o1", "scroll-margin-top") == "0px");
        assert(cs("o1", "scroll-padding-top") == "auto");
        // Not inherited: a child of a box with a scroll margin of 9px has
        // none of its own (both references).
        assert(cs("s7", "scroll-margin-top") == "9px");
        assert(cs("s7", "scroll-margin-right") == "0px");
        assert(cs("s7", "scroll-padding-top") == "auto");
    }

    // ---- 4. the same three through the CSSOM's setters --------------------
    //
    // A declaration is one thing and `el.style` another: `scroll-padding-top`
    // refuses a negative length while `scroll-margin-top` takes one, and the
    // shorthands expand from `el.style` exactly as they do in a sheet. jsdom
    // 31's `CSSStyleDeclaration` and Chromium 158's agree on all of it.
    {
        const std::string setter = js.eval(R"JS((function () {
            var d = document.createElement('div');
            d.style.scrollPaddingTop = '-5px';
            var refused = [d.style.scrollPaddingTop, d.style.cssText];
            d.style.cssText = '';
            d.style.scrollMarginTop = '-5px';
            var margin = d.style.scrollMarginTop;
            d.style.cssText = '';
            d.style.scrollMargin = '1px 2px';
            var shorthand = [d.style.cssText, d.style.scrollMarginTop, d.style.scrollMarginLeft];
            d.style.cssText = '';
            d.style.insetBlock = '1px 2px';
            var insets = [d.style.cssText, d.style.insetBlockStart, d.style.insetBlockEnd];
            d.style.cssText = '';
            d.style.insetBlockStart = 'auto';
            d.style.scrollPaddingLeft = '10%';
            var mixed = [d.style.insetBlockStart, d.style.scrollPaddingLeft];
            return JSON.stringify([refused, margin, shorthand, insets, mixed]);
        })())JS").to_string();
        assert(setter ==
               "[[\"\",\"\"],\"-5px\",[\"scroll-margin: 1px 2px;\",\"1px\",\"2px\"],"
               "[\"inset-block: 1px 2px;\",\"1px\",\"2px\"],[\"auto\",\"10%\"]]");
    }
}
