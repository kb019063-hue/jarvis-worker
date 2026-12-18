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
        // `font-variant` line. The line order is Chromium 158's — the order
        // this phase wrote as the engine's own was measured again in Phase
        // 1173 (`/tmp/fo`), which found the browser's and mended it.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', '12px serif');"
            " e.style.setProperty('font-variant-ligatures', 'no-common-ligatures');"
            " return '[' + e.style.cssText + ']'";
        assert(ask(body) ==
               "[font-style: normal; font-variant: no-common-ligatures; font-size-adjust: none; "
               "font-language-override: normal; font-kerning: auto; font-optical-sizing: auto; "
               "font-feature-settings: normal; font-variation-settings: normal; font-weight: normal; "
               "font-stretch: normal; font-size: 12px; line-height: normal; font-family: serif;]");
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
        // reads and writes back as the keyword. Every longhand the shorthand does not spell out answers "" --
        // the six implicit resets answer "" too (Chromium 158 and main both
        // read that; jsdom 31 writes the resets, a split no lane grades and
        // the mend of 1032 reverses).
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
               "family=[] kerning=[] ct=[font: caption;]");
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

    {
        // The mend of 1032, from the landing sieve's own page: the variant
        // vocabulary §6.11 names (`common-ligatures` and the four words the
        // first pass had dropped), the functionals as bare names (`stylistic(a)`
        // is not `stylistic`), `historical-forms` last within its longhand,
        // and two words of one conflict group refused (`lining-nums
        // oldstyle-nums`), two of different groups kept (`ordinal
        // slashed-zero`).
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " var out = [];"
            " var vals = ['common-ligatures','discretionary-ligatures','historical-ligatures',"
            " 'contextual','no-contextual','common-ligatures small-caps ordinal jis78 sub',"
            " 'stylistic(a)','styleset(a, b)','character-variant(a)','swash(a)','ornaments(a)',"
            " 'annotation(a)','historical-forms stylistic(a)','ordinal slashed-zero',"
            " 'tabular-nums oldstyle-nums','jis78 ruby'];"
            " for (var i = 0; i < vals.length; i++) {"
            "   var d = document.createElement('div'); document.body.appendChild(d);"
            "   d.style.setProperty('font-variant', vals[i]);"
            "   out.push(vals[i] + '=>' + d.style.getPropertyValue('font-variant')); }"
            " return out.join(' | ');";
        assert(ask(body) ==
               "common-ligatures=>common-ligatures | "
               "discretionary-ligatures=>discretionary-ligatures | "
               "historical-ligatures=>historical-ligatures | contextual=>contextual | "
               "no-contextual=>no-contextual | "
               "common-ligatures small-caps ordinal jis78 sub=>"
               "common-ligatures small-caps ordinal jis78 sub | stylistic(a)=>stylistic(a) | "
               "styleset(a, b)=>styleset(a, b) | character-variant(a)=>character-variant(a) | "
               "swash(a)=>swash(a) | ornaments(a)=>ornaments(a) | annotation(a)=>annotation(a) | "
               "historical-forms stylistic(a)=>stylistic(a) historical-forms | "
               "ordinal slashed-zero=>ordinal slashed-zero | "
               "tabular-nums oldstyle-nums=>tabular-nums oldstyle-nums | jis78 ruby=>jis78 ruby");
    }
    {
        // What a conflict refuses: `normal` beside anything, `none` beside
        // anything, one word twice, two words of a conflict group, the two
        // emoji forms together, and a word no longhand names. Each refusal
        // declares nothing at all.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " var out = [];"
            " var vals = ['normal small-caps','none small-caps','small-caps small-caps',"
            " 'lining-nums oldstyle-nums','jis78 jis83','text emoji','small-caps nonsense',"
            " 'common-ligatures common-ligatures'];"
            " for (var i = 0; i < vals.length; i++) {"
            "   var d = document.createElement('div'); document.body.appendChild(d);"
            "   d.style.setProperty('font-variant', vals[i]);"
            "   out.push(vals[i] + '=>[' + d.style.getPropertyValue('font-variant') + ']'"
            "     + ' len=' + d.style.length); }"
            " return out.join(' | ');";
        assert(ask(body) ==
               "normal small-caps=>[] len=0 | none small-caps=>[] len=0 | "
               "small-caps small-caps=>[] len=0 | lining-nums oldstyle-nums=>[] len=0 | "
               "jis78 jis83=>[] len=0 | text emoji=>[] len=0 | small-caps nonsense=>[] len=0 | "
               "common-ligatures common-ligatures=>[] len=0");
    }
    {
        // The longhands round-trip the same words, and their cssText keeps
        // each longhand's own input order.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font-variant-ligatures', 'common-ligatures');"
            " e.style.setProperty('font-variant-numeric', 'ordinal slashed-zero');"
            " e.style.setProperty('font-variant-east-asian', 'jis78 full-width ruby');"
            " return e.style.getPropertyValue('font-variant-ligatures') + ' '"
            "  + e.style.getPropertyValue('font-variant-numeric') + ' '"
            "  + e.style.getPropertyValue('font-variant-east-asian') + ' ' + e.style.cssText;";
        assert(ask(body) ==
               "common-ligatures ordinal slashed-zero jis78 full-width ruby "
               "font-variant-ligatures: common-ligatures; "
               "font-variant-numeric: ordinal slashed-zero; "
               "font-variant-east-asian: jis78 full-width ruby;");
    }
    {
        // The family slot: a run of custom idents may itself BE `bold`,
        // `italic` or `small-caps` (`font: 12px bold` is family `bold`), but
        // a bare CSS-wide keyword or `default`, a digit-leading ident, `#`,
        // an empty list item, a percentage ahead of the size (a `%` is not a
        // weight) and a doubled prefix slot each refuse the whole `font`.
        // `status-bar` is the sixth system font (`status` refuses).
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " var out = [];"
            " var vals = ['12px bold','12px italic','12px small-caps','12px serif italic',"
            " '12px default','12px inherit','12px 1serif','12px #abc','12px serif,','12px,serif',"
            " '75% 12px serif','50% 12px serif','bold bold 12px serif','italic italic 12px serif',"
            " 'small-caps small-caps 12px serif','status-bar','status'];"
            " for (var i = 0; i < vals.length; i++) {"
            "   var d = document.createElement('div'); document.body.appendChild(d);"
            "   d.style.setProperty('font', vals[i]);"
            "   out.push(vals[i] + '=>[' + d.style.getPropertyValue('font') + ']'"
            "     + ' len=' + d.style.length); }"
            " return out.join(' | ');";
        assert(ask(body) ==
               "12px bold=>[12px bold] len=19 | 12px italic=>[12px italic] len=19 | "
               "12px small-caps=>[12px small-caps] len=19 | 12px serif italic=>[] len=0 | "
               "12px default=>[] len=0 | 12px inherit=>[] len=0 | 12px 1serif=>[] len=0 | "
               "12px #abc=>[] len=0 | 12px serif,=>[] len=0 | 12px,serif=>[] len=0 | "
               "75% 12px serif=>[] len=0 | 50% 12px serif=>[] len=0 | "
               "bold bold 12px serif=>[] len=0 | italic italic 12px serif=>[] len=0 | "
               "small-caps small-caps 12px serif=>[] len=0 | status-bar=>[status-bar] len=19 | "
               "status=>[] len=0");
    }
    {
        // The computed `font-stretch` is a percentage (CSS Fonts 4 maps the
        // nine keywords at computed-value time: `condensed` is `75%`,
        // `ultra-expanded` `200%`), while the `font` aggregate keeps the
        // keyword and the declared stretch reads it back as one.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.style.setProperty('font', 'condensed 12px serif');"
            " var s = e.style.getPropertyValue('font') + ' ' + e.style.getPropertyValue('font-stretch');"
            " var g = document.createElement('div'); document.body.appendChild(g);"
            " g.setAttribute('style', 'font: condensed 12px serif');"
            " var cs = getComputedStyle(g);"
            " var h = document.createElement('div'); document.body.appendChild(h);"
            " h.setAttribute('style', 'font-variant-numeric: tabular-nums; font-stretch: ultra-expanded');"
            " var ch = getComputedStyle(h);"
            " return s + ' | ' + cs.getPropertyValue('font') + ' ' + cs.getPropertyValue('font-stretch')"
            "  + ' | ' + ch.getPropertyValue('font-stretch');";
        assert(ask(body) ==
               "condensed 12px serif condensed | condensed 12px serif 75% | 200%");
    }
    {
        // `font-variation-settings`: `normal`, or a four-character tag and
        // its number per item, tags repeatable. A bare tag, an unquoted tag,
        // a three-character tag and `nonsense` refuse the value.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " var out = [];"
            " var vals = ['normal','\"wght\" 500.5','\"wght\" -1','\"wght\" 500, \"wght\" 600',"
            " '\"wght\"','wght 500','\"wgh\" 500','nonsense'];"
            " for (var i = 0; i < vals.length; i++) {"
            "   var d = document.createElement('div'); document.body.appendChild(d);"
            "   d.style.setProperty('font-variation-settings', vals[i]);"
            "   out.push(vals[i] + '=>[' + d.style.getPropertyValue('font-variation-settings') + ']'"
            "     + ' len=' + d.style.length); }"
            " return out.join(' | ');";
        assert(ask(body) ==
               "normal=>[normal] len=1 | \"wght\" 500.5=>[\"wght\" 500.5] len=1 | "
               "\"wght\" -1=>[\"wght\" -1] len=1 | "
               "\"wght\" 500, \"wght\" 600=>[\"wght\" 500, \"wght\" 600] len=1 | "
               "\"wght\"=>[] len=0 | wght 500=>[] len=0 | \"wgh\" 500=>[] len=0 | "
               "nonsense=>[] len=0");
    }
    {
        // `font-language-override`: `normal`, or a string of at most three
        // characters trimmed to the canonical quote (`"ENG "` is `"ENG"`).
        // `TRK` unquoted and `"ENGLISH"` refuse the value.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " var out = [];"
            " var vals = ['normal','\"E\"','\"ENG \"','\"ENGLISH\"','TRK'];"
            " for (var i = 0; i < vals.length; i++) {"
            "   var d = document.createElement('div'); document.body.appendChild(d);"
            "   d.style.setProperty('font-language-override', vals[i]);"
            "   out.push(vals[i] + '=>[' + d.style.getPropertyValue('font-language-override') + ']'"
            "     + ' len=' + d.style.length); }"
            " return out.join(' | ');";
        assert(ask(body) ==
               "normal=>[normal] len=1 | \"E\"=>[\"E\"] len=1 | "
               "\"ENG \"=>[\"ENG\"] len=1 | \"ENGLISH\"=>[] len=0 | TRK=>[] len=0");
    }
    {
        // The system font's own-name read holds only while every longhand it
        // would cover is undeclared: a `!important` longhand beside it and
        // `font` answers `""`. A `setProperty` of the shorthand replaces the
        // covered longhands even at `!important` (the cssText is the
        // shorthand alone); a `removeProperty` of one of the nineteen leaves
        // no expressible `font` and the read is `""`.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.setAttribute('style', 'font-family: monospace !important; font-size: 30px; font: menu');"
            " var blocked = e.style.getPropertyValue('font');"
            " var g = document.createElement('div'); document.body.appendChild(g);"
            " g.setAttribute('style', 'font-family: monospace !important; font-size: 30px;');"
            " g.style.setProperty('font', '12px italic');"
            " var replaced = g.style.getPropertyValue('font') + ' [' + g.style.cssText + ']';"
            " var h = document.createElement('div'); document.body.appendChild(h);"
            " h.setAttribute('style', 'font: italic 700 20px/2 serif;');"
            " h.style.removeProperty('font-size');"
            " return '[' + blocked + '] ' + replaced + ' [' + h.style.getPropertyValue('font') + ']';";
        assert(ask(body) == "[] 12px italic [font: 12px italic;] []");
    }
    {
        // A system font's block: the shorthand reads back as its keyword and
        // the longhand it would have set is empty (`font-size` `""`).
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.setAttribute('style', 'font-size: 20px; font: caption');"
            " return 'font=[' + e.style.getPropertyValue('font') + '] size=['"
            "  + e.style.getPropertyValue('font-size') + ']';";
        assert(ask(body) == "font=[caption] size=[]");
    }

    {
        // The second mend (Junco's page and the Lander's second): a system
        // font's shorthand resets `line-height` to `normal` — the entry it
        // leaves reads `""` and the computed value is the reset, not a
        // parent's number resolved down (a parent's `line-height: 2` would
        // answer 40px where the browser and main read `normal`).
        const std::string body =
            "var host = document.createElement('div'); document.body.appendChild(host);"
            " host.setAttribute('style', 'line-height: 2');"
            " var e = document.createElement('div'); host.appendChild(e);"
            " e.setAttribute('style', 'font-variant: normal; font-weight: 900;"
            "  font-size: 22px; font-style: italic; font: caption');"
            " var f = document.createElement('div'); host.appendChild(f);"
            " f.setAttribute('style', 'font: 12px serif');"
            " var g = document.createElement('div'); host.appendChild(g);"
            " g.setAttribute('style', 'line-height: 4');"
            " return 'sys=[' + getComputedStyle(e).getPropertyValue('line-height') + ']'"
            "  + ' plain=[' + getComputedStyle(f).getPropertyValue('line-height') + ']'"
            "  + ' own=[' + getComputedStyle(g).getPropertyValue('line-height') + ']';";
        assert(ask(body) == "sys=[normal] plain=[normal] own=[64px]");
    }
    {
        // A system font's `font-variant` aggregate is `normal`: the seven
        // longhands it leaves are present but empty (each reads `""`) and
        // that shape aggregates to `normal` in both references, where a
        // longhand that is not there at all still answers `""`.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.setAttribute('style', 'font-variant: small-caps tabular-nums; font: menu');"
            " var m = document.createElement('div'); document.body.appendChild(m);"
            " m.setAttribute('style', 'font-variant-ligatures: none; font-variant: small-caps');"
            " return 'sysfv=[' + e.style.getPropertyValue('font-variant') + ']'"
            "  + ' six=[' + m.style.getPropertyValue('font-variant') + ']';";
        assert(ask(body) == "sysfv=[normal] six=[small-caps]");
    }
    {
        // The computed `font` after `font: initial` is expressible again:
        // `font-feature-settings` and its companions had no initial value in
        // the table and answered `""`, which emptied the aggregate (`""`
        // where the browser and main read `16px serif`). The same aggregate
        // reads through `unset` and `revert-layer`.
        const std::string body =
            "var e = document.createElement('div'); document.body.appendChild(e);"
            " e.setAttribute('style', 'font: initial; font-family: serif');"
            " var f = document.createElement('div'); document.body.appendChild(f);"
            " f.setAttribute('style', 'font: unset; font-family: serif');"
            " var g = document.createElement('div'); document.body.appendChild(g);"
            " g.setAttribute('style', 'font: revert-layer; font-size: 20px');"
            " var h = document.createElement('div'); document.body.appendChild(h);"
            " h.setAttribute('style', 'font-feature-settings: initial');"
            " return 'initial=[' + getComputedStyle(e).getPropertyValue('font') + ']'"
            "  + ' unset=[' + getComputedStyle(f).getPropertyValue('font') + ']'"
            "  + ' revertlayer=[' + getComputedStyle(g).getPropertyValue('font') + ']'"
            "  + ' fs=[' + getComputedStyle(h).getPropertyValue('font-feature-settings') + ']';";
        assert(ask(body) ==
               "initial=[16px serif] unset=[16px serif] revertlayer=[20px serif] fs=[normal]");
    }
}
