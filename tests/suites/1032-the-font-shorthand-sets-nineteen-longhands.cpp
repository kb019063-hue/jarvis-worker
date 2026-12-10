// Phase 1032, finding 1032: the `font` shorthand sets all nineteen of its
// longhands. The probes are the ones this phase asked of jsdom 31.0.0 and
// Chromium 158 directly (the declaration-API and declaration-list lanes only
// graded `length`); these strings are what those two agree on and what the
// engine answers. Where the two split, the block says which one the engine
// keeps and why the split is not gradeable: the stretch longhand's name
// (jsdom `font-width`, Chromium `font-stretch`), a quoted family's case
// (jsdom unwrites the quotes), and `-webkit-control` (Blink's system font
// alone).
TEST(the_font_shorthand_sets_nineteen_longhands) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };

    {
        // The nineteen: the seven `font-variant-*` longhands stand where
        // `font-variant` stood, and every covered longhand is written.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', 'italic small-caps bold 12px/14px serif');"
            " var names = ['font-style','font-variant-ligatures','font-variant-alternates',"
            " 'font-variant-caps','font-variant-numeric','font-variant-east-asian',"
            " 'font-variant-position','font-variant-emoji','font-weight','font-stretch',"
            " 'font-size','line-height','font-family','font-feature-settings','font-kerning',"
            " 'font-language-override','font-optical-sizing','font-size-adjust',"
            " 'font-variation-settings'];"
            " var out = [e.style.length];"
            " for (var i = 0; i < names.length; i++)"
            "   out.push(names[i] + '=' + e.style.getPropertyValue(names[i]));"
            " return out.join(' ');";
        assert(ask(body) ==
               "19 font-style=italic font-variant-ligatures=normal font-variant-alternates=normal "
               "font-variant-caps=small-caps font-variant-numeric=normal font-variant-east-asian=normal "
               "font-variant-position=normal font-variant-emoji=normal font-weight=bold "
               "font-stretch=normal font-size=12px line-height=14px font-family=serif "
               "font-feature-settings=normal font-kerning=auto font-language-override=normal "
               "font-optical-sizing=auto font-size-adjust=none font-variation-settings=normal");
    }
    {
        // The resets (CSS Fonts 4 §6.2): every covered longhand the
        // shorthand does not write takes its reset value, not the value it
        // had. This is the half a table alone does not give.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " var pre = ['font-style','font-variant-caps','font-weight','font-stretch',"
            " 'font-size-adjust','font-kerning','font-optical-sizing','font-feature-settings',"
            " 'font-variation-settings','font-language-override','font-family','font-size','line-height'];"
            " var vals = ['italic','small-caps','900','expanded','0.5','none','none','\"smcp\"',"
            " '\"wght\" 400','\"RUS\"','cursive','20px','3'];"
            " for (var i = 0; i < pre.length; i++) e.style.setProperty(pre[i], vals[i]);"
            " e.style.setProperty('font', '12px serif');"
            " var names = ['font-style','font-variant-ligatures','font-variant-caps',"
            " 'font-variant-alternates','font-variant-numeric','font-variant-east-asian',"
            " 'font-variant-position','font-variant-emoji','font-weight','font-stretch',"
            " 'font-size-adjust','font-kerning','font-optical-sizing','font-feature-settings',"
            " 'font-variation-settings','font-language-override','font-family','font-size','line-height'];"
            " var out = ['len=' + e.style.length];"
            " for (var i = 0; i < names.length; i++)"
            "   out.push(names[i] + '=' + e.style.getPropertyValue(names[i]));"
            " return out.join(' ');";
        assert(ask(body) ==
               "len=19 font-style=normal font-variant-ligatures=normal font-variant-caps=normal "
               "font-variant-alternates=normal font-variant-numeric=normal font-variant-east-asian=normal "
               "font-variant-position=normal font-variant-emoji=normal font-weight=normal "
               "font-stretch=normal font-size-adjust=none font-kerning=auto font-optical-sizing=auto "
               "font-feature-settings=normal font-variation-settings=normal font-language-override=normal "
               "font-family=serif font-size=12px line-height=normal");
    }
    {
        // The shorthand reads back whole, and its `cssText` is one `font`
        // line with the slash spaced (all three answer alike).
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', 'small-caps bold condensed 12px/1.5 cursive');"
            " return 'f=[' + e.style.getPropertyValue('font') + ']'"
            " + ' fv=[' + e.style.getPropertyValue('font-variant') + ']'"
            " + ' fst=[' + e.style.getPropertyValue('font-stretch') + ']'"
            " + ' ct=[' + e.style.cssText + ']';";
        assert(ask(body) ==
               "f=[small-caps bold condensed 12px / 1.5 cursive] fv=[small-caps] fst=[condensed] "
               "ct=[font: small-caps bold condensed 12px / 1.5 cursive;]");
    }
    {
        // A covered longhand changed under the shorthand: the block is
        // written expanded, and the seven of `font-variant` collapse into one
        // `font-variant` line. The line order is the engine's own — jsdom 31
        // and Chromium 158 write the same declarations in different orders,
        // so no lane grades the expanded text.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', '12px serif');"
            " e.style.setProperty('font-variant-ligatures', 'no-common-ligatures');"
            " return '[' + e.style.cssText + ']'";
        assert(ask(body) ==
               "[font-style: normal; font-variant: no-common-ligatures; font-weight: normal; "
               "font-stretch: normal; font-size: 12px; line-height: normal; font-family: serif; "
               "font-feature-settings: normal; font-kerning: auto; font-language-override: normal; "
               "font-optical-sizing: auto; font-size-adjust: none; font-variation-settings: normal;]");
    }
    {
        // `font-variant` is the seven's shorthand: a set writes the seven
        // (`length` 7), the sub-longhands read, and the shorthand reads back
        // as one value. A block with only one sub-longhand answers `""` for
        // the shorthand, which is what both references answer.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font-variant', 'no-common-ligatures small-caps ordinal');"
            " var out = ['len=' + e.style.length,"
            "  'fv=[' + e.style.getPropertyValue('font-variant') + ']',"
            "  'fvn=[' + e.style.getPropertyValue('font-variant-numeric') + ']',"
            "  'ct=[' + e.style.cssText + ']'];"
            " var f = document.createElement('div'); document.body.appendChild(f);"
            " f.style.setProperty('font-variant-ligatures', 'no-common-ligatures');"
            " out.push('one-len=' + f.style.length + ' one-fv=['"
            "  + f.style.getPropertyValue('font-variant') + '] one-ct=[' + f.style.cssText + ']');"
            " return out.join(' ');";
        assert(ask(body) ==
               "len=7 fv=[no-common-ligatures small-caps ordinal] fvn=[ordinal] "
               "ct=[font-variant: no-common-ligatures small-caps ordinal;] "
               "one-len=1 one-fv=[] one-ct=[font-variant-ligatures: no-common-ligatures;]");
    }
    {
        // With one sub-longhand missing the shorthand answers `""`, and the
        // cssText lists the longhands in grammar order — the one expanded
        // text jsdom 31 and Chromium 158 write alike, so it is gradeable.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font-variant-ligatures', 'no-common-ligatures');"
            " e.style.setProperty('font-variant-alternates', 'historical-forms');"
            " e.style.setProperty('font-variant-caps', 'small-caps');"
            " e.style.setProperty('font-variant-numeric', 'ordinal');"
            " e.style.setProperty('font-variant-east-asian', 'ruby');"
            " e.style.setProperty('font-variant-position', 'sub');"
            " return 'fv=[' + e.style.getPropertyValue('font-variant') + ']'"
            " + ' ct=[' + e.style.cssText + ']';";
        assert(ask(body) ==
               "fv=[] ct=[font-variant-ligatures: no-common-ligatures; "
               "font-variant-alternates: historical-forms; font-variant-caps: small-caps; "
               "font-variant-numeric: ordinal; font-variant-east-asian: ruby; "
               "font-variant-position: sub;]");
    }
    {
        // A system font: five keywords both references take as the whole
        // value (`status` both refuse), nineteen longhands, and the shorthand
        // reads and writes back as the keyword. The longhands the shorthand
        // does not spell answer "" and the six it cannot spell answer their
        // resets — jsdom 31's split of the same nineteen (Chromium 158
        // answers "" for the six too, which no lane can grade).
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " var out = [];"
            " var ks = ['menu','caption','icon','status','message-box','small-caption','-webkit-control'];"
            " for (var i = 0; i < ks.length; i++) {"
            "   var d = document.createElement('div'); document.body.appendChild(d);"
            "   d.style.setProperty('font', ks[i]);"
            "   out.push(ks[i] + ':' + d.style.length + ':[' + d.style.getPropertyValue('font') + ']');"
            " }"
            " var c = document.createElement('div'); document.body.appendChild(c);"
            " c.style.setProperty('font', 'caption');"
            " out.push('family=[' + c.style.getPropertyValue('font-family') + ']'"
            "  + ' kerning=[' + c.style.getPropertyValue('font-kerning') + ']'"
            "  + ' ct=[' + c.style.cssText + ']');"
            " return out.join(' ');";
        assert(ask(body) ==
               "menu:19:[menu] caption:19:[caption] icon:19:[icon] status:0:[] "
               "message-box:19:[message-box] small-caption:19:[small-caption] -webkit-control:0:[] "
               "family=[] kerning=[auto] ct=[font: caption;]");
    }
    {
        // What is refused whole: a size with no family, a prefix with no
        // size, a stray keyword, and a variant word the shorthand's variant
        // slot does not take (§6.2's `<font-variant-css2>` is `normal` or
        // `small-caps`).
        const std::string body =
            "var out = [];"
            " var vs = ['12px','italic','menu extra','oldstyle-nums 12px serif'];"
            " for (var i = 0; i < vs.length; i++) {"
            "   var e = document.createElement('div'); document.body.appendChild(e);"
            "   e.style.setProperty('font', vs[i]);"
            "   out.push('[' + e.style.cssText + ']');"
            " }"
            " return out.join(' ');";
        assert(ask(body) == "[] [] [] []");
    }
    {
        // The edges both references take: `oblique` with an angle (read and
        // written back as `oblique 10deg`), a stretch keyword, and a
        // percentage size.
        const std::string body =
            " var out = [];"
            " var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', 'oblique 10deg 12px serif');"
            " out.push('[' + e.style.getPropertyValue('font-style') + ']'"
            "  + ' [' + e.style.cssText + ']');"
            " var s = document.createElement('div'); document.body.appendChild(s);"
            " s.style.setProperty('font', 'condensed 12px serif');"
            " out.push('[' + s.style.getPropertyValue('font-stretch') + ']');"
            " var p = document.createElement('div'); document.body.appendChild(p);"
            " p.style.setProperty('font', '80% serif');"
            " out.push('len=' + p.style.length + ' [' + p.style.getPropertyValue('font-size') + ']');"
            " return out.join(' ');";
        assert(ask(body) ==
               "[oblique 10deg] [font: oblique 10deg 12px serif;] [condensed] len=19 [80%]");
    }
    {
        // A CSS-wide keyword is nineteen declarations of that keyword.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', 'inherit');"
            " return 'len=' + e.style.length + ' f=[' + e.style.getPropertyValue('font') + ']'"
            " + ' fs=[' + e.style.getPropertyValue('font-style') + ']';";
        assert(ask(body) == "len=19 f=[inherit] fs=[inherit]");
    }
    {
        // The two places the references split, pinned as the engine answers
        // them. A quoted family is written back quoted (Chromium's answer;
        // jsdom 31 drops the quotes), and the stretch longhand is named
        // `font-stretch` (Chromium's and this engine's name; jsdom 31 calls
        // it `font-width` and answers `font-stretch` too but only there).
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', '12px \"My Font\", serif');"
            " var s = document.createElement('div'); document.body.appendChild(s);"
            " s.style.setProperty('font', '12px serif');"
            " return 'fam=[' + e.style.getPropertyValue('font-family') + ']'"
            " + ' stretch=[' + s.style.getPropertyValue('font-stretch') + ']'"
            " + ' width=[' + s.style.getPropertyValue('font-width') + ']';";
        assert(ask(body) == "fam=[\"My Font\", serif] stretch=[normal] width=[]");
    }
}
