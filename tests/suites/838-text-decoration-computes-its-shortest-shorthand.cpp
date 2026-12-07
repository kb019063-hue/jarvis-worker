// Phase 838, finding 838: computed text-decoration serialized every part,
// including the initial solid style and currentcolor. Chromium 158 and jsdom
// 31 agree on the expected values below; the inline and computed reads are
// distinguished because a computed color can equal currentcolor by coincidence.
TEST(text_decoration_computes_its_shortest_shorthand) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!doctype html><html><body><div id='parent' style='color:green;text-decoration:overline dashed blue'>"
        "<div id='plain'></div>"
        "<div id='none' style='text-decoration:none'></div>"
        "<div id='line' style='text-decoration:line-through'></div>"
        "<div id='style' style='text-decoration:underline wavy'></div>"
        "<div id='full' style='text-decoration:underline dotted red'></div>"
        "<div id='defaults' style='text-decoration:underline solid currentcolor'></div>"
        "<div id='same' style='color:red;text-decoration:underline red'></div>"
        "<div id='onlycolor' style='text-decoration-color:red'></div>"
        "<div id='onlystyle' style='text-decoration-style:dashed'></div>"
        "<div id='override' style='text-decoration:underline red;text-decoration-color:currentcolor'></div>"
        "<div id='inherit' style='text-decoration:inherit'></div>"
        "<div id='reset' style='text-decoration:initial'></div>"
        "<div id='thick' style='text-decoration:underline wavy 2px red'></div>"
        "<div id='longthick' style='text-decoration:underline;text-decoration-thickness:2px'></div>"
        "<div id='order' style='text-decoration:overline underline'></div>"
        "</div><div style='color:green;text-decoration:overline dashed currentcolor'>"
        "<div id='inherit-current' style='color:red;text-decoration:inherit'></div></div>"
        "<style>.sheet { text-decoration:underline dotted blue; } "
        ".sheet { text-decoration-color:currentcolor; text-decoration-thickness:3px; }</style>"
        "<div id='sheet' class='sheet'></div>"
        "<div id='reset-thickness' style='text-decoration-thickness:2px;text-decoration:underline'></div>"
        "</body></html>");
    js.notify_document_loaded();
    auto cs = [&](const char* id, const char* property) {
        return js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                       "')).getPropertyValue('" + property + "')").to_string();
    };
    assert(cs("plain", "text-decoration") == "none");
    assert(cs("none", "text-decoration") == "none");
    assert(cs("line", "text-decoration") == "line-through");
    assert(cs("line", "text-decoration-style") == "solid");
    assert(cs("line", "text-decoration-color") == "rgb(0, 128, 0)");
    assert(cs("style", "text-decoration") == "underline wavy");
    assert(cs("full", "text-decoration") == "underline dotted rgb(255, 0, 0)");
    assert(cs("defaults", "text-decoration") == "underline");
    // Explicit red is not currentcolor merely because color also computes red.
    assert(cs("same", "text-decoration") == "underline rgb(255, 0, 0)");
    assert(cs("onlycolor", "text-decoration") == "rgb(255, 0, 0)");
    assert(cs("onlystyle", "text-decoration") == "dashed");
    assert(cs("override", "text-decoration") == "underline");
    assert(cs("inherit", "text-decoration") == "overline dashed rgb(0, 0, 255)");
    assert(cs("reset", "text-decoration") == "none");
    assert(cs("thick", "text-decoration-thickness") == "2px");
    assert(cs("thick", "text-decoration") == "underline 2px wavy rgb(255, 0, 0)");
    assert(cs("longthick", "text-decoration") == "underline 2px");
    assert(cs("order", "text-decoration") == "underline overline");
    assert(cs("inherit-current", "text-decoration") == "overline dashed");
    assert(cs("inherit-current", "text-decoration-color") == "rgb(255, 0, 0)");
    assert(cs("sheet", "text-decoration") == "underline 3px dotted");
    assert(cs("reset-thickness", "text-decoration-thickness") == "auto");
    assert(cs("reset-thickness", "text-decoration") == "underline");
    assert(js.eval("document.getElementById('thick').style.length").to_number() == 4);
    assert(js.eval("document.getElementById('thick').style.textDecoration").to_string() ==
           "underline 2px wavy red");
}
