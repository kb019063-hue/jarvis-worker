// Phase 1173, finding 1173: a `font` shorthand hands its nineteen longhands
// out in the browser's order, as `style[i]` and as the order a cssText that
// can no longer be one `font` lists them in. Phase 1032 set the nineteen and
// their reset values; it kept them in an order of its own — the seven
// `font-variant-*` longhands first, then the six resets — where Chromium 158
// and jsdom 31.0.0 put `font-size-adjust`, `font-language-override`,
// `font-kerning`, `font-optical-sizing`, `font-feature-settings` and
// `font-variation-settings` between `font-variant-alternates` and
// `font-variant-position`. The strings below are Chromium 158's answers
// (`/tmp/fo`, the page `fo`), read whole.
TEST(the_font_shorthand_hands_its_nineteen_out_in_the_browsers_order) {
    using namespace litebird;
    TestPage page;
    page.load(
        "<!doctype html><html><head><style>"
        "#r { font: italic 12px serif }"
        "#s { font: 12px serif; font-kerning: none }"
        "</style></head><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    const std::string order =
        "font-style,font-variant-caps,font-variant-ligatures,font-variant-numeric,"
        "font-variant-east-asian,font-variant-alternates,font-size-adjust,"
        "font-language-override,font-kerning,font-optical-sizing,font-feature-settings,"
        "font-variation-settings,font-variant-position,font-variant-emoji,font-weight,"
        "font-stretch,font-size,line-height,font-family";

    {
        // The element door: `setProperty` and a cssText both leave the
        // nineteen in the order, and `item(i)` picks them out of it.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', 'italic 12px serif');"
            " var a = [];"
            " for (var i = 0; i < e.style.length; i++) a.push(e.style[i]);"
            " return e.style.length + '|' + a.join(',') + '|' + e.style.item(6) + '|' +"
            " e.style.item(12) + '|' + e.style.item(18) + '|' + e.style.cssText;";
        assert(ask(body) == "19|" + order + "|font-size-adjust|font-variant-position|font-family|font: italic 12px serif;");
        const std::string parsed =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.cssText = 'font: 12px / 1.5 serif';"
            " var a = [];"
            " for (var i = 0; i < e.style.length; i++) a.push(e.style[i]);"
            " return a.join(',') + '|' + e.style.cssText;";
        assert(ask(parsed) == order + "|font: 12px / 1.5 serif;");
    }
    {
        // The order the values land in is the order, and no value moves to
        // another longhand: `small-caps` is the caps slot, `bold` the weight,
        // `12px` the size, `14px` the line height and the resets their own.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', 'small-caps bold 12px/14px serif');"
            " var names = ['font-style','font-variant-caps','font-weight','font-stretch','font-size',"
            " 'line-height','font-family','font-size-adjust','font-kerning','font-optical-sizing',"
            " 'font-feature-settings','font-variant-position'];"
            " var out = [];"
            " for (var i = 0; i < names.length; i++) out.push(names[i] + '=' + e.style.getPropertyValue(names[i]));"
            " return out.join(' ');";
        assert(ask(body) ==
               "font-style=normal font-variant-caps=small-caps font-weight=bold font-stretch=normal "
               "font-size=12px line-height=14px font-family=serif font-size-adjust=none font-kerning=auto "
               "font-optical-sizing=auto font-feature-settings=normal font-variant-position=normal");
    }
    {
        // A cssText that is no longer one `font` lists the nineteen in the
        // order too, with `font-variant` collapsed where its seven were
        // (Chromium's thirteen, the two `font-variant-position`/`-emoji`
        // slots being `normal` and written by `font-variant`'s own value).
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', 'italic 12px serif');"
            " e.style.fontKerning = 'none';"
            " return e.style.length + '|' + e.style.cssText;";
        assert(ask(body) ==
               "19|font-style: italic; font-variant: normal; font-size-adjust: none; "
               "font-language-override: normal; font-kerning: none; font-optical-sizing: auto; "
               "font-feature-settings: normal; font-variation-settings: normal; font-weight: normal; "
               "font-stretch: normal; font-size: 12px; line-height: normal; font-family: serif;");
        // A longhand that takes one back to the shorthand's own value lets
        // the block be one `font` again, written in the shorthand's grammar.
        const std::string back =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', '12px serif');"
            " e.style.fontStretch = 'condensed';"
            " return e.style.cssText + '|' + e.style.getPropertyValue('font-stretch');";
        assert(ask(back) == "font: condensed 12px serif;|condensed");
        const std::string removed =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', '12px serif');"
            " e.style.removeProperty('font-kerning');"
            " var a = [];"
            " for (var i = 0; i < e.style.length; i++) a.push(e.style[i]);"
            " return e.style.length + '|' + a.join(',');";
        assert(ask(removed) ==
               "18|font-style,font-variant-caps,font-variant-ligatures,font-variant-numeric,"
               "font-variant-east-asian,font-variant-alternates,font-size-adjust,"
               "font-language-override,font-optical-sizing,font-feature-settings,"
               "font-variation-settings,font-variant-position,font-variant-emoji,font-weight,"
               "font-stretch,font-size,line-height,font-family");
    }
    {
        // The rule door answers the same way: a `font` in a stylesheet is
        // nineteen declarations in the order.
        const std::string body =
            "var s = document.styleSheets[0].cssRules[0].style;"
            " var a = [];"
            " for (var i = 0; i < s.length; i++) a.push(s[i]);"
            " return s.length + '|' + a.join(',') + '|' + s.cssText;";
        assert(ask(body) == "19|" + order + "|font: italic 12px serif;");
    }
    {
        // A system font declares none of them and keeps its name; the
        // nineteen it does not write are still the nineteen, in the order,
        // each answering "".
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', 'caption');"
            " var a = [];"
            " for (var i = 0; i < e.style.length; i++) a.push(e.style[i]);"
            " return e.style.length + '|' + a.join(',') + '|' +"
            " JSON.stringify(e.style.getPropertyValue('font')) + JSON.stringify(e.style.getPropertyValue('font-size'))"
            " + JSON.stringify(e.style.cssText);";
        assert(ask(body) == "19|" + order + "|\"caption\"\"\"\"font: caption;\"");
    }
    {
        // `font-variant` is its own shorthand and keeps its own seven, in the
        // order CSS Fonts 4 §6.11 writes them — this phase leaves it alone.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font-variant', 'small-caps');"
            " var a = [];"
            " for (var i = 0; i < e.style.length; i++) a.push(e.style[i]);"
            " return e.style.length + '|' + a.join(',') + '|' + e.style.cssText;";
        assert(ask(body) ==
               "7|font-variant-ligatures,font-variant-alternates,font-variant-caps,"
               "font-variant-numeric,font-variant-east-asian,font-variant-position,"
               "font-variant-emoji|font-variant: small-caps;");
    }
}
