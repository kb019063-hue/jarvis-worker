// Phase 1278, finding 1278: a completed parse lists winners by their last
// application place, but a direct script replacement keeps its existing slot.
TEST(a_parsed_duplicate_occupies_its_winning_position) {
    TestPage page;
    page.load("<!doctype html><html><head></head><body></body></html>");
    auto parse = [&](const std::string& text, const std::string& door) {
        // The fixed CSS test inputs below contain no single quotes.
        return page.js.eval("(function () { var text = '" + text + "', door = '" + door + "';"
            " var e = document.createElement('div'), style = e.style, h;"
            " if (door === 'cssText') style.cssText = text;"
            " else if (door === 'attribute') e.setAttribute('style', text);"
            " else { h = document.createElement('style'); h.textContent = '.x {' + text + '}';"
            " document.head.appendChild(h); style = h.sheet.cssRules[0].style; }"
            " var names = []; for (var i = 0; i < style.length; i++) names.push(style.item(i));"
            " var out = names.join(',') + ' / ' + style.cssText;"
            " if (h) h.remove(); return out; })()").to_string();
    };
    for (const std::string door : {"cssText", "attribute", "rule"}) {
        // normal
        assert(parse("width:10px; color:red; width:30px; height:20px;", door) ==
               "color,width,height / color: red; width: 30px; height: 20px;");
        // identical
        assert(parse("width:10px; color:red; width:10px; height:20px;", door) ==
               "color,width,height / color: red; width: 10px; height: 20px;");
        // multi
        assert(parse("width:10px; color:red; height:20px; width:30px; color:blue;", door) ==
               "height,width,color / height: 20px; width: 30px; color: blue;");
        // custom
        assert(parse("--x:one; color:red; --x:two; height:20px;", door) ==
               "color,--x,height / color: red; --x: two; height: 20px;");
        // logical
        assert(parse("margin-left:1px; color:red; margin-inline-start:2px; margin-left:3px;", door) ==
               "color,margin-inline-start,margin-left / color: red; margin-inline-start: 2px; margin-left: 3px;");
        // invalid-later
        assert(parse("width:10px; color:red; width:banana; height:20px;", door) ==
               "width,color,height / width: 10px; color: red; height: 20px;");
        // sh-after
        assert(parse("margin-top:1px; color:red; margin:2px; height:20px;", door) ==
               "color,margin-top,margin-right,margin-bottom,margin-left,height / color: red; margin: 2px; height: 20px;");
        // lh-after
        assert(parse("margin:1px; color:red; margin-top:2px; height:20px;", door) ==
               "margin-right,margin-bottom,margin-left,color,margin-top,height / margin: 2px 1px 1px; color: red; height: 20px;");
        // sh-duplicate
        assert(parse("margin:1px; color:red; margin:2px; height:20px;", door) ==
               "color,margin-top,margin-right,margin-bottom,margin-left,height / color: red; margin: 2px; height: 20px;");
        // sh-identical
        assert(parse("margin:1px; color:red; margin:1px; height:20px;", door) ==
               "color,margin-top,margin-right,margin-bottom,margin-left,height / color: red; margin: 1px; height: 20px;");
    }
    // Importance decides the winning value, not a later normal declaration.
    // Reference implementations disagree about priority *list ordering*; pin
    // these values/priorities without asserting either reference's list order.
    for (const std::string text : {
             "width:10px !important; color:red; width:30px; height:20px;",
             "width:30px; color:red; width:10px !important; height:20px;",
             "width:30px !important; color:red; width:10px !important; height:20px;"}) {
        assert(page.js.eval("(function () { var s = document.createElement('div').style;"
                            " s.cssText = '" + text + "'; return s.getPropertyValue('width') + ':' +"
                            " s.getPropertyPriority('width'); })()").to_string() == "10px:important");
    }
    assert(page.js.eval("(function () { var s = document.createElement('div').style;"
                        " s.cssText = 'margin-top:1px !important; color:red; margin:2px;';"
                        " return [s.getPropertyValue('margin-top'), s.getPropertyPriority('margin-top'),"
                        " s.getPropertyValue('margin-right')].join('|'); })()").to_string() ==
           "1px|important|2px");
    // Neither script door is a declaration-list parse: replacements stay put.
    assert(page.js.eval("(function () { var s = document.createElement('div').style;"
                        " s.cssText = 'width:10px; color:red; height:20px;';"
                        " s.setProperty('width', '30px'); s.color = 'blue';"
                        " return Array.from(s).join(',') + ' / ' + s.cssText; })()").to_string() ==
           "width,color,height / width: 30px; color: blue; height: 20px;");
    // The `cssText` parse puts the normal declaration first even when the block
    // lists two (Phase 1445: Chromium 158 answers `color, width` there), and
    // the later `setProperty` only replaces in place.
    assert(page.js.eval("(function () { var s = document.createElement('div').style;"
                        " s.cssText = 'width:10px !important; color:red;';"
                        " s.setProperty('width', '30px');"
                        " return Array.from(s).join(',') + ' / ' + s.cssText; })()").to_string() ==
           "color,width / color: red; width: 30px;");
}
