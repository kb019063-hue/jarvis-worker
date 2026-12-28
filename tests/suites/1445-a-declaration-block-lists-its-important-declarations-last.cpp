// Phase 1445, finding 1445: a parsed declaration block lists its normal
// declarations first and its important ones after them, as CSSOM §6.2 says --
// `color: red !important; width: 10px; height: 20px` is `width, height, color`
// in Chromium 158, and this engine listed `color, width, height`, the order
// the text was written in. Every string below was read off Chromium 158 on
// this page; the two references disagree where the important one is written
// first (jsdom 31 keeps the written order), and Chromium is what a page sees.
//
// Chromium's own small-set path is not a partition: a block of one or two
// listed properties keeps the order it was written in (`color: red
// !important; width: 10px` is `color, width` there), and this engine follows
// that too, because both references agree on it.
TEST(a_declaration_block_lists_its_important_declarations_last) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(
        <!DOCTYPE html><html><head><style id=s>
        #c1 { width: 10px; color: red !important; height: 20px; }
        #c2 { color: red !important; width: 10px; }
        #c3 { margin-left: 3px; margin: 1px !important; }
        #c4 { color: red !important; width: 10px; height: 20px; }
        #c5 { color: red !important; width: 10px; border: 1px solid; }
        #c6 { color: red !important; margin: 1px !important; width: 10px; }
        #c7 { margin-top: 1px !important; margin: 2px; }
        #c8 { color: red !important; margin: 1px; }
        #c9 { width: 10px; height: 20px; color: red !important; }
        #c10 { color: red; width: 10px; color: blue !important; height: 30px; }
        </style></head><body>
        <p id=c1></p><p id=c2></p><p id=c3></p><p id=c4></p><p id=c5></p>
        <p id=c6></p><p id=c7></p><p id=c8></p><p id=c9></p><p id=c10></p>
        <p id=inline></p><p id=script></p>
        </body></html>
    )HTML");

    auto ev = [&](const std::string& js) { return page.js.eval(js).to_string(); };
    // The listed names of the block of the rule `id` selects, and its text:
    // the page's ten rules are the sheet's own, in order.
    auto rule_of = [&](const char* id) {
        return ev(std::string("(function () { var rules = document.getElementById('s').sheet.cssRules;"
                              " for (var i = 0; i < rules.length; i++)"
                              "   if (rules[i].selectorText === '#") + id + "') return String(i);"
                              " return '-1'; })()");
    };
    auto names = [&](const char* id) {
        return ev("(function () { var st = document.getElementById('s').sheet.cssRules[" + rule_of(id) +
                  "].style; var o = []; for (var i = 0; i < st.length; i++) o.push(st.item(i));"
                  " return o.join(','); })()");
    };
    auto text = [&](const char* id) {
        return ev("document.getElementById('s').sheet.cssRules[" + rule_of(id) + "].style.cssText");
    };

    // 1. The important declaration is the last thing listed and the last thing
    //    written, wherever in the source it stood.
    assert(names("c1") == "width,height,color");
    assert(text("c1") == "width: 10px; height: 20px; color: red !important;");
    assert(names("c9") == "width,height,color");
    assert(text("c9") == "width: 10px; height: 20px; color: red !important;");

    // 2. A block of two keeps the order it was written in, as Chromium does:
    //    its own storage answers before any partition.
    assert(names("c2") == "color,width");
    assert(text("c2") == "color: red !important; width: 10px;");

    // 3. The normal longhands a shorthand expands to stand before the
    //    important declaration too, and the block lists the longhands.
    assert(names("c3") == "margin-top,margin-right,margin-bottom,margin-left");
    assert(text("c3") == "margin: 1px !important;");
    assert(names("c4") == "width,height,color");
    assert(names("c6") == "width,color,margin-top,margin-right,margin-bottom,margin-left");
    assert(text("c6") == "width: 10px; color: red !important; margin: 1px !important;");
    assert(names("c8") == "margin-top,margin-right,margin-bottom,margin-left,color");
    assert(text("c8") == "margin: 1px; color: red !important;");

    // 4. A longhand of an important shorthand, written again as a normal one,
    //    does not replace it: the important longhand is listed last, and the
    //    three normal ones keep the shorthand's order.
    assert(names("c7") == "margin-right,margin-bottom,margin-left,margin-top");
    assert(text("c7") == "margin-right: 2px; margin-bottom: 2px; margin-left: 2px; margin-top: 1px !important;");

    // 5. A shorthand's text stands where its first longhand stands, after the
    //    normals that surround it.
    assert(text("c5") == "width: 10px; border: 1px solid; color: red !important;");

    // 6. Importance still decides the value: the normal `color: red` written
    //    between them loses to the important blue.
    assert(names("c10") == "width,height,color");
    assert(text("c10") == "width: 10px; height: 30px; color: blue !important;");
    assert(ev("document.getElementById('s').sheet.cssRules[" + rule_of("c10") +
              "].style.getPropertyValue('color')") == "blue");
    assert(ev("document.getElementById('s').sheet.cssRules[" + rule_of("c10") +
              "].style.getPropertyPriority('color')") == "important");

    // 7. The `cssText` write is a block parse, so it answers the same order.
    assert(ev("(function () { var st = document.getElementById('inline').style;"
              " st.cssText = 'color: red !important; width: 10px; height: 20px;';"
              " var o = []; for (var i = 0; i < st.length; i++) o.push(st.item(i));"
              " return o.join(','); })()") == "width,height,color");
    assert(ev("document.getElementById('inline').style.cssText") ==
           "width: 10px; height: 20px; color: red !important;");

    // 8. A rule `insertRule` makes is a block parse too.
    assert(ev("(function () { var sheet = document.getElementById('s').sheet;"
              " sheet.insertRule('#z { padding: 1px; margin: 2px !important; }', 0);"
              " var st = sheet.cssRules[0].style, o = [];"
              " for (var i = 0; i < st.length; i++) o.push(st.item(i)); return o.join(','); })()")
           == "padding-top,padding-right,padding-bottom,padding-left,margin-top,margin-right,margin-bottom,margin-left");
    assert(ev("document.getElementById('s').sheet.cssRules[0].style.cssText")
           == "padding: 1px; margin: 2px !important;");

    // 9. A parsed block's order is decided once and then frozen: a script
    //    write updates in place or appends at the end and never partitions
    //    again. Chromium 158 keeps `color` first when it is made important
    //    after the parse, and appends a new normal property after an important
    //    one.
    assert(ev("(function () { var el = document.createElement('div');"
              " el.style.cssText = 'color: red; width: 10px; height: 20px;';"
              " el.style.setProperty('color', 'red', 'important');"
              " var o = []; for (var i = 0; i < el.style.length; i++) o.push(el.style.item(i));"
              " return o.join(','); })()") == "color,width,height");
    assert(ev("(function () { var el = document.createElement('div');"
              " el.style.cssText = 'color: red !important; width: 10px;';"
              " el.style.setProperty('height', '20px');"
              " var o = []; for (var i = 0; i < el.style.length; i++) o.push(el.style.item(i));"
              " return o.join(','); })()") == "width,color,height");
    assert(ev("(function () { var el = document.createElement('div');"
              " el.style.cssText = 'width: 10px; color: red !important; height: 20px;';"
              " el.style.setProperty('color', 'green');"
              " var o = []; for (var i = 0; i < el.style.length; i++) o.push(el.style.item(i));"
              " return o.join(',') + '|' + el.style.cssText; })()")
           == "width,height,color|width: 10px; height: 20px; color: green;");

    // 10. The `cssText` setter is the one parse Chromium partitions at every
    //     size: two properties written important-first come out normal-first
    //     there, while the same text as a `style` attribute keeps the written
    //     order. Both are measured, and both are kept.
    assert(ev("(function () { var el = document.createElement('div');"
              " el.style.cssText = 'color: red !important; width: 10px;';"
              " return el.style.item(0) + ',' + el.style.item(1); })()") == "width,color");
    assert(ev("(function () { var el = document.createElement('p');"
              " el.setAttribute('style', 'color: red !important; width: 10px;');"
              " return el.style.item(0) + ',' + el.style.item(1); })()") == "color,width");
    assert(ev("(function () { var el = document.createElement('p');"
              " el.style = 'color: red !important; width: 10px;';"
              " return el.style.item(0) + ',' + el.style.item(1); })()") == "width,color");

    // 11. A script's own writes on a fresh block keep their insertion order.
    assert(ev("(function () { var st = document.getElementById('script').style;"
              " st.setProperty('color', 'red', 'important'); st.setProperty('width', '10px');"
              " var o = []; for (var i = 0; i < st.length; i++) o.push(st.item(i));"
              " return o.join(','); })()") == "color,width");
    assert(ev("document.getElementById('script').style.cssText") ==
           "color: red !important; width: 10px;");
}
