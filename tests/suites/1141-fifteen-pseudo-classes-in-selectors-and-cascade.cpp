// Phase 1141, finding 1141: the fifteen pseudo-classes unknown to the script
// selector matcher (:open, :playing, :paused, :muted, :seeking, :stalled,
// :buffering, :volume-locked, :picture-in-picture, :future, :past, :current,
// :active-view-transition, :-webkit-autofill and :-webkit-any-link) parse with
// class specificity and match the same elements in both SelectorList and
// StyleResolver as Chromium 158.
TEST(fifteen_pseudo_classes_in_selectors_and_cascade) {
    // 1. Direct C++ specificity, case-insensitivity, and rejection of
    //    functional / double-colon forms across all fifteen pseudo-classes.
    static const char* const all_fifteen[] = {
        ":open", ":playing", ":paused", ":muted",
        ":seeking", ":stalled", ":buffering", ":volume-locked",
        ":picture-in-picture", ":future", ":past", ":current",
        ":active-view-transition", ":-webkit-autofill", ":-webkit-any-link",
    };
    for (const char* raw : all_fifteen) {
        SelectorList parsed;
        assert(SelectorList::parse(raw, parsed));
        assert(parsed.most_specific() == 1000L);

        std::string upper = raw;
        for (char& ch : upper) {
            if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
        }
        SelectorList parsed_upper;
        assert(SelectorList::parse(upper, parsed_upper));
        assert(parsed_upper.most_specific() == 1000L);

        SelectorList bad_empty_fn;
        assert(!SelectorList::parse(std::string(raw) + "()", bad_empty_fn));
        SelectorList bad_arg_fn;
        assert(!SelectorList::parse(std::string(raw) + "(div)", bad_arg_fn));
        SelectorList bad_element;
        assert(!SelectorList::parse(std::string(":") + raw, bad_element));
    }

    // 2. Recover all 30 #1119 `cs` width lines (`div:not(:X)` direct and inside
    //    `@media all`) plus all 15 `querySelector('div:not(:X)')` lines.
    for (const char* raw : all_fifteen) {
        TestPage page(TestPage::WithUrl{});
        const std::string selector = std::string("div:not(") + raw + ")";
        page.load("<!DOCTYPE html><html><head><style>" + selector +
                  " { width: 7px; } #d { width: 3px; }</style></head>"
                  "<body><div id=\"a\"></div><div id=\"d\"></div></body></html>");
        assert(page.js.eval(
            "var ss = document.styleSheets[0];"
            "(document.querySelector('" + selector + "') || {}).id + '|' +"
            "ss.cssRules.length + '|' + getComputedStyle(document.getElementById('a')).width"
        ).to_string() == "a|2|7px");

        TestPage media_page(TestPage::WithUrl{});
        media_page.load("<!DOCTYPE html><html><head><style>@media all { " + selector +
                        " { width: 7px; } }</style></head>"
                        "<body><div id=\"a\"></div></body></html>");
        assert(media_page.js.eval(
            "getComputedStyle(document.getElementById('a')).width"
        ).to_string() == "7px");
    }

    // 3. Live matching and cascade parity for :open, :paused, :playing, :muted,
    //    :-webkit-any-link, and the ten state-free pseudo-classes.
    TestPage page(TestPage::WithUrl{});
    page.load(
        "<!DOCTYPE html><html><head><style>"
        ".probe { display: block; width: 20px; color: rgb(10, 10, 10); padding-left: 0px; }"
        ".probe:open { width: 31px; color: rgb(31, 0, 0); }"
        ".probe:paused { width: 41px; color: rgb(41, 0, 0); }"
        ".probe:playing { width: 42px; color: rgb(42, 0, 0); }"
        ".probe:muted { padding-left: 13px; }"
        ".probe:-webkit-any-link { width: 51px; color: rgb(51, 0, 0); }"
        "#neg:seeking, #neg:stalled, #neg:buffering, #neg:volume-locked,"
        "#neg:picture-in-picture, #neg:future, #neg:past, #neg:current,"
        "#neg:active-view-transition, #neg:-webkit-autofill { width: 99px; color: rgb(99, 99, 99); }"
        "div#neg:not(:seeking):not(:stalled):not(:buffering):not(:volume-locked)"
        ":not(:picture-in-picture):not(:future):not(:past):not(:current)"
        ":not(:active-view-transition):not(:-webkit-autofill) { width: 77px; color: rgb(7, 8, 9); }"
        "</style></head><body><div id=\"arena\">"
        "<details id=\"d1\" class=\"probe\"><summary>s</summary></details>"
        "<details id=\"d2\" class=\"probe\" open><summary>s</summary></details>"
        "<dialog id=\"g1\" class=\"probe\">g</dialog>"
        "<dialog id=\"g2\" class=\"probe\" open>g</dialog>"
        "<div id=\"div-open\" class=\"probe\" open>x</div>"
        "<select id=\"sel\" class=\"probe\"><option>o</option></select>"
        "<video id=\"v1\" class=\"probe\"></video>"
        "<video id=\"v2\" class=\"probe\" muted></video>"
        "<audio id=\"au1\" class=\"probe\" style=\"display:block\"></audio>"
        "<audio id=\"au2\" class=\"probe\" muted style=\"display:block\"></audio>"
        "<div id=\"div-muted\" class=\"probe\" muted>m</div>"
        "<a id=\"l1\" class=\"probe\" href=\"#1\">a</a>"
        "<a id=\"l-empty\" class=\"probe\" href=\"\">a</a>"
        "<a id=\"l2\" class=\"probe\">a</a>"
        "<area id=\"ar1\" class=\"probe\" href=\"#2\">"
        "<area id=\"ar2\" class=\"probe\">"
        "<link id=\"lk1\" class=\"probe\" href=\"#3\">"
        "<div id=\"div-href\" class=\"probe\" href=\"#4\">d</div>"
        "<svg id=\"svg1\" xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" width=\"50\" height=\"50\">"
        "<a id=\"sa1\" class=\"probe\" href=\"#s1\"><rect id=\"sr1\" width=\"5\" height=\"5\"/></a>"
        "<a id=\"sa2\" class=\"probe\" xlink:href=\"#s2\"><rect width=\"5\" height=\"5\"/></a>"
        "<a id=\"sa3\" class=\"probe\"><rect width=\"5\" height=\"5\"/></a>"
        "<rect id=\"srect\" href=\"#r\" width=\"5\" height=\"5\"/>"
        "<details id=\"sdet\" open></details>"
        "<video id=\"svid\" muted></video>"
        "</svg>"
        "<math id=\"m1\"><a id=\"ma1\" href=\"#m\">m</a></math>"
        "<div id=\"neg\">n</div>"
        "</div></body></html>"
    );

    auto S = [&](const char* code) { return page.js.eval(code).to_string(); };

    assert(S("function q(s){return Array.from(document.querySelectorAll('#arena '+s)).map(function(e){return e.id;}).join(',')||'(none)';}"
             "[q(':open'), q(':paused'), q(':playing'), q(':muted'), q(':-webkit-any-link'), q(':any-link'), q(':link')].join(' | ')") ==
           "d2,g2 | v1,v2,au1,au2 | (none) | v2,au2 | l1,l-empty,ar1,sa1,sa2 | l1,l-empty,ar1,sa1,sa2 | l1,l-empty,ar1,sa1,sa2");

    // Ten state-free pseudo-classes never match in either script or cascade.
    assert(S("[':seeking',':stalled',':buffering',':volume-locked',':picture-in-picture',"
             "':future',':past',':current',':active-view-transition',':-webkit-autofill']"
             ".every(function(p){ return document.querySelectorAll(p).length === 0; }) + '|' +"
             "getComputedStyle(neg).width + '|' + getComputedStyle(neg).color") ==
           "true|77px|rgb(7, 8, 9)");

    // Cascade matches :open, :paused, :muted, and :-webkit-any-link initially.
    assert(S("function cs(e){var s=getComputedStyle(e);return s.width+'/'+s.color+'/'+s.paddingLeft;}"
             "[cs(d1), cs(d2), cs(g1), cs(g2), cs(document.getElementById('div-open')), cs(sel)].join(' ')") ==
           "20px/rgb(10, 10, 10)/0px 31px/rgb(31, 0, 0)/0px 20px/rgb(10, 10, 10)/0px "
           "31px/rgb(31, 0, 0)/0px 20px/rgb(10, 10, 10)/0px 20px/rgb(10, 10, 10)/0px");
    assert(S("[cs(v1), cs(v2), cs(au1), cs(au2), cs(document.getElementById('div-muted'))].join(' ')") ==
           "41px/rgb(41, 0, 0)/0px 41px/rgb(41, 0, 0)/13px 41px/rgb(41, 0, 0)/0px "
           "41px/rgb(41, 0, 0)/13px 20px/rgb(10, 10, 10)/0px");
    assert(S("[cs(l1), cs(l2), getComputedStyle(sa1).color, getComputedStyle(sa2).color, getComputedStyle(sa3).color].join(' ')") ==
           "51px/rgb(51, 0, 0)/0px 20px/rgb(10, 10, 10)/0px rgb(51, 0, 0) rgb(51, 0, 0) rgb(10, 10, 10)");

    // Dynamic :open transitions via .open, showModal(), and close().
    assert(S("d1.open = true; d2.open = false; g1.showModal(); g2.close();"
             "[q(':open'), q(':modal'), cs(d1), cs(d2), cs(g1), cs(g2)].join(' | ')") ==
           "d1,g1 | g1 | 31px/rgb(31, 0, 0)/0px | 20px/rgb(10, 10, 10)/0px | 31px/rgb(31, 0, 0)/0px | 20px/rgb(10, 10, 10)/0px");
    assert(S("g1.close(); [g1.matches(':open'), g1.matches(':modal'), cs(g1)].join('|')") ==
           "false|false|20px/rgb(10, 10, 10)/0px");

    // Foreign-namespace attributes do not satisfy HTML :open or :-webkit-any-link,
    // and null-namespace xlink:href does not satisfy SVG :-webkit-any-link.
    assert(S("var fd = document.createElement('details'); fd.setAttributeNS('urn:foo', 'open', '');"
             "var fa = document.createElement('a'); fa.setAttributeNS('urn:foo', 'href', '#x');"
             "var fsa = document.createElementNS('http://www.w3.org/2000/svg', 'a');"
             "fsa.setAttribute('xlink:href', '#plain');"
             "[fd.matches(':open'), fa.matches(':-webkit-any-link'), fsa.matches(':-webkit-any-link')].join('|')") ==
           "false|false|false");

    // Media live state vs content attribute, cloneNode, XHTML parse, and WAV play()/pause()/load().
    assert(S("var mv = document.createElement('video');"
             "mv.setAttribute('muted', '');"
             "var beforeProp = mv.muted + ':' + mv.defaultMuted + ':' + mv.matches(':muted');"
             "var cloned = mv.cloneNode(true);"
             "var cloneState = cloned.muted + ':' + cloned.matches(':muted');"
             "v2.removeAttribute('muted');"
             "var afterRemove = v2.muted + ':' + v2.matches(':muted');"
             "var xdoc = new DOMParser().parseFromString('<video xmlns=\"http://www.w3.org/1999/xhtml\" muted=\"muted\"/>', 'application/xhtml+xml').documentElement;"
             "var xmlState = xdoc.muted + ':' + xdoc.matches(':muted') + ':' + xdoc.matches(':paused');"
             "[beforeProp, cloneState, afterRemove, xmlState].join(' | ')") ==
           "false:true:false | true:true | true:true | true:true:true");

    assert(S("var buf = new ArrayBuffer(46), dv = new DataView(buf), u8 = new Uint8Array(buf);"
             "function w4(o,s){for(var i=0;i<4;++i)dv.setUint8(o+i,s.charCodeAt(i));}"
             "w4(0,'RIFF');dv.setUint32(4,38,true);w4(8,'WAVE');w4(12,'fmt ');"
             "dv.setUint32(16,16,true);dv.setUint16(20,1,true);dv.setUint16(22,1,true);"
             "dv.setUint32(24,8000,true);dv.setUint32(28,16000,true);dv.setUint16(32,2,true);dv.setUint16(34,16,true);"
             "w4(36,'data');dv.setUint32(40,2,true);dv.setInt16(44,0,true);"
             "var bin='';for(var i=0;i<u8.length;++i)bin+=String.fromCharCode(u8[i]);"
             "v1.src='data:audio/wav;base64,'+btoa(bin);"
             "v1.play(); v1.muted = true; v2.muted = false;"
             "var playingSnap = [q(':playing'), q(':paused'), q(':muted'), cs(v1), cs(v2)].join('|');"
             "v1.pause();"
             "var pausedSnap = [v1.matches(':playing'), v1.matches(':paused'), cs(v1)].join('|');"
             "v1.play(); v1.load();"
             "var loadSnap = [v1.matches(':playing'), v1.matches(':paused'), cs(v1)].join('|');"
             "[playingSnap, pausedSnap, loadSnap].join(' || ')") ==
           "v1|v2,au1,au2|v1,au2|42px/rgb(42, 0, 0)/13px|41px/rgb(41, 0, 0)/0px || "
           "false|true|41px/rgb(41, 0, 0)/13px || false|true|41px/rgb(41, 0, 0)/13px");

    // Dynamic :-webkit-any-link + composition inside :has(), :nth-child(of S), and closest().
    assert(S("l2.setAttribute('href', '#now'); l1.removeAttribute('href');"
             "sa3.setAttributeNS('http://www.w3.org/1999/xlink', 'xlink:href', '#sx3');"
             "sa1.removeAttribute('href');"
             "[q(':-webkit-any-link'), cs(l1), cs(l2),"
             " document.getElementById('arena').matches(':has(:open)'),"
             " document.getElementById('arena').matches(':has(:-webkit-any-link)'),"
             " (document.querySelector('#arena :nth-child(1 of :open)') || {id: 'none'}).id,"
             " (document.getElementById('sr1').closest(':-webkit-any-link') || {id: 'none'}).id,"
             " (sa3.firstChild.closest(':-webkit-any-link') || {id: 'none'}).id].join('|')") ==
           "l-empty,l2,ar1,sa2,sa3|20px/rgb(10, 10, 10)/0px|51px/rgb(51, 0, 0)/0px|true|true|d1|none|sa3");

    std::printf("      [selectors 1141] 15 pseudo-classes, #1119 cs recovery, and script/cascade parity\n");
    std::fflush(stdout);
}
