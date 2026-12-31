// Phase 1538, finding 1538: an `@import` that names a `layer` or a `supports()`
// is read as the CSS Cascading 5 §4.1 grammar says: `layer` or `layer(name)`,
// then `supports(...)`, then the media list. Until this phase the whole tail was
// read as the media query, so such an import matched nothing and its rules
// never reached the cascade: `getComputedStyle` and the layout both lost them.
//
// Every string here is Chromium 158's, asked over `page3.html` of the phase
// (`.scratch-next/import-layer/`, docs/phases/1538-...md): the nine imports and
// the sheets they load, read through `CSSImportRule`, and the colours of eight
// elements. One thing is not asserted: the `mediaText` of the ninth import, a
// `layer(...)` written after `supports(...)`. Chromium keeps the media list as
// written and this engine serialises it as `not all`; the cascade is the same
// either way (the import does not apply), and the phase's docs say so.
TEST(an_import_s_layer_and_supports_reach_the_cascade) {
    using namespace litebird;
    TestPage page;
    page.load(
        "<!doctype html><html><head><meta charset=\"utf-8\">"
        "<style id=\"s\">@import url(\"data:text/css,p{color:red}\") layer(base);\n"
        "@import url(\"data:text/css,div{color:blue}\") layer(a) supports(not (display:flex));\n"
        "@import url(\"data:text/css,span{color:purple}\") layer(b) supports(display:flex);\n"
        "@import url(\"data:text/css,span{background-color:orange}\") layer supports(display:grid) screen;\n"
        "@import url(\"data:text/css,em{color:pink}\") layer(a) supports(selector(p));\n"
        "@import url(\"data:text/css,b{color:teal}\") layer(a) supports((display:flex) and (color:red));\n"
        "@import url(\"data:text/css,i{color:navy}\") supports(font-tech(color-COLRv1));\n"
        "@import url(\"data:text/css,u{color:maroon}\") layer print;\n"
        "@import url(\"data:text/css,q{color:olive}\") supports(display:grid) layer(base.sub);\n"
        "</style>"
        "<style id=\"s1\">@import url(\"data:text/css,p{color:red}\") layer(a);\n"
        "@import url(\"data:text/css,p{color:blue}\") layer(b);</style>"
        "<style id=\"s2\">@import url(\"data:text/css,span{color:green}\") layer;\n"
        "@import url(\"data:text/css,span{color:orange}\") layer;</style>"
        "<style id=\"s3\">p{font-size:20px}</style>"
        "</head><body><p>p</p><div>d</div><span>s</span><em>e</em><b>b</b><i>i</i><u>u</u><q>q</q></body></html>");
    JsInterpreter& js = page.js;
    auto read = [&](const char* expression) { return js.eval(expression).to_string(); };

    // The sheet's nine rules, as CSSOM reads them: the kind, the text, the
    // layer and the support text, the media list (not for the ninth, above),
    // the URL, and the rules of the sheet each one loaded.
    const std::string rules = read(R"JS(
        var sheet = document.getElementById('s').sheet;
        var out = ['count=' + sheet.cssRules.length];
        for (var i = 0; i < 9; i++) {
            var r = sheet.cssRules[i];
            var m = i === 8 ? '' : ' media=[' + r.media.mediaText + ']';
            out.push(i + ' type=' + r.type + ' text=' + r.cssText + ' layerName=' + r.layerName +
                ' supportsText=' + r.supportsText + m + ' href=' + r.href +
                ' sheetRules=' + r.styleSheet.cssRules.length);
        }
        out.join('\n');
    )JS");
    const std::string expected_rules = R"TXT(count=9
0 type=3 text=@import url("data:text/css,p{color:red}") layer(base); layerName=base supportsText=null media=[] href=data:text/css,p{color:red} sheetRules=1
1 type=3 text=@import url("data:text/css,div{color:blue}") layer(a) supports(not (display:flex)); layerName=a supportsText=not (display:flex) media=[] href=data:text/css,div{color:blue} sheetRules=1
2 type=3 text=@import url("data:text/css,span{color:purple}") layer(b) supports(display:flex); layerName=b supportsText=display:flex media=[] href=data:text/css,span{color:purple} sheetRules=1
3 type=3 text=@import url("data:text/css,span{background-color:orange}") layer supports(display:grid) screen; layerName= supportsText=display:grid media=[screen] href=data:text/css,span{background-color:orange} sheetRules=1
4 type=3 text=@import url("data:text/css,em{color:pink}") layer(a) supports(selector(p)); layerName=a supportsText=selector(p) media=[] href=data:text/css,em{color:pink} sheetRules=1
5 type=3 text=@import url("data:text/css,b{color:teal}") layer(a) supports((display:flex) and (color:red)); layerName=a supportsText=(display:flex) and (color:red) media=[] href=data:text/css,b{color:teal} sheetRules=1
6 type=3 text=@import url("data:text/css,i{color:navy}") supports(font-tech(color-COLRv1)); layerName=null supportsText=font-tech(color-COLRv1) media=[] href=data:text/css,i{color:navy} sheetRules=1
7 type=3 text=@import url("data:text/css,u{color:maroon}") layer print; layerName= supportsText=null media=[print] href=data:text/css,u{color:maroon} sheetRules=1
8 type=3 text=@import url("data:text/css,q{color:olive}") supports(display:grid) layer(base.sub); layerName=null supportsText=display:grid href=data:text/css,q{color:olive} sheetRules=1)TXT";
    if (rules != expected_rules) std::fprintf(stderr, "RULES:\n%s\n--- expected:\n%s\n", rules.c_str(), expected_rules.c_str());
    assert(rules == expected_rules);

    // The cascade reads each import as its conditions say: a layer under
    // another, the anonymous layer, a `supports()` that does not hold, a media
    // list that does not match (`print`, and the ninth import's `layer` after
    // its `supports`), and a `supports()` that does (`font-tech`).
    const std::string colours = read(R"JS(
        var tags = ['p', 'div', 'span', 'em', 'b', 'i', 'u', 'q'];
        var out = [];
        for (var j = 0; j < tags.length; j++) {
            var cs = getComputedStyle(document.querySelector(tags[j]));
            out.push(tags[j] + ' color=' + cs.color + ' bg=' + cs.backgroundColor);
        }
        out.join('\n');
    )JS");
    const std::string expected_colours = R"TXT(p color=rgb(255, 0, 0) bg=rgba(0, 0, 0, 0)
div color=rgb(0, 0, 0) bg=rgba(0, 0, 0, 0)
span color=rgb(255, 165, 0) bg=rgb(255, 165, 0)
em color=rgb(255, 192, 203) bg=rgba(0, 0, 0, 0)
b color=rgb(0, 128, 128) bg=rgba(0, 0, 0, 0)
i color=rgb(0, 0, 128) bg=rgba(0, 0, 0, 0)
u color=rgb(0, 0, 0) bg=rgba(0, 0, 0, 0)
q color=rgb(0, 0, 0) bg=rgba(0, 0, 0, 0))TXT";
    if (colours != expected_colours) std::fprintf(stderr, "COLOURS:\n%s\n--- expected:\n%s\n", colours.c_str(), expected_colours.c_str());
    assert(colours == expected_colours);

    // The unlayered `font-size` is the sheet's own, and the layered colours
    // are ordered by their layers: the later layer wins, and the anonymous
    // layers each stand alone, so the later `layer` import's colour wins.
    const std::string order = read(R"JS(
        var cs = getComputedStyle(document.querySelector('p'));
        'p color=' + cs.color + ' size=' + cs.fontSize + '\n' +
        'span color=' + getComputedStyle(document.querySelector('span')).color;
    )JS");
    const std::string expected_order = R"TXT(p color=rgb(255, 0, 0) size=20px
span color=rgb(255, 165, 0))TXT";
    if (order != expected_order) std::fprintf(stderr, "ORDER:\n%s\n--- expected:\n%s\n", order.c_str(), expected_order.c_str());
    assert(order == expected_order);
}
