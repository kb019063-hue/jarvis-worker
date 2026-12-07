// Phase 840, finding 840: a zero length is read back with its unit. Every
// reference value below was measured in jsdom 31.0.0 and Chromium 158.0; the
// two agree on each one. The five properties the row named and five more of
// the same defect are asked through three doors: a style rule, a style
// attribute and el.style.setProperty. Number-typed zeroes (opacity, z-index)
// are the control a blanket "0 becomes 0px" would break.
//
// The pins run over two documents. One document that reads the computed style
// of thirty-five elements leaves a later transfer's ArrayBuffer whole (the
// defect this suite dodges, filed as its own row in
// docs/tasks/840-a-transferred-arraybuffer-stays-whole-after-thirty-five-computed-reads.md);
// each half here reads fewer.
TEST(a_zero_length_is_read_back_with_its_unit) {
    using namespace litebird;

    auto cs = [](JsInterpreter& js, const char* id, const char* property) {
        std::string script = "getComputedStyle(document.getElementById('";
        script += id;
        script += "')).getPropertyValue('";
        script += property;
        script += "')";
        return js.eval(script).to_string();
    };

    // The row's own list, through a style rule: the zero of a length is `0px`.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>840</title><style>"
        ".s0 { margin-top: 0 } .s1 { perspective: 0 } .s2 { margin-block-start: 0 }"
        ".s3 { padding-inline-start: 0 } .s4 { padding-block-end: 0 }"
        ".s5 { margin-inline-start: 0 } .s6 { column-width: 0 }"
        ".s7 { text-underline-offset: 0 } .s8 { text-decoration-thickness: 0 }"
        ".s9 { stroke-width: 0 }"
        ".n0 { opacity: 0 } .n1 { z-index: 0 }"
        "</style></head><body>"
        "<div id=s0 class=s0></div><div id=s1 class=s1></div><div id=s2 class=s2></div>"
        "<div id=s3 class=s3></div><div id=s4 class=s4></div><div id=s5 class=s5></div>"
        "<div id=s6 class=s6></div><div id=s7 class=s7></div><div id=s8 class=s8></div>"
        "<div id=s9 class=s9></div>"
        "<div id=n0 class=n0></div><div id=n1 class=n1></div>"
        "<div id=i1 style='perspective:0'></div>"
        "<div id=i2 style='text-decoration-thickness:0'></div>"
        "<div id=i3 style='stroke-width:0'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(cs(js, "s0", "margin-top") == "0px");
    assert(cs(js, "s1", "perspective") == "0px");
    assert(cs(js, "s2", "margin-block-start") == "0px");
    assert(cs(js, "s3", "padding-inline-start") == "0px");
    assert(cs(js, "s4", "padding-block-end") == "0px");
    assert(cs(js, "s5", "margin-inline-start") == "0px");
    // The same defect the measurements found in four more grammars.
    assert(cs(js, "s6", "column-width") == "0px");
    assert(cs(js, "s7", "text-underline-offset") == "0px");
    assert(cs(js, "s8", "text-decoration-thickness") == "0px");
    assert(cs(js, "s9", "stroke-width") == "0px");
    // A number-typed zero is not a length and keeps its `0`.
    assert(cs(js, "n0", "opacity") == "0");
    assert(cs(js, "n1", "z-index") == "0");

    // The same answers through a style attribute and through el.style.
    assert(cs(js, "i1", "perspective") == "0px");
    assert(cs(js, "i2", "text-decoration-thickness") == "0px");
    assert(cs(js, "i3", "stroke-width") == "0px");
    }

    // The grammar each rule carries, the initial values, and the read-backs
    // that need declarations made after load.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>840</title></head><body>"
        "<div id=u1></div><div id=u2></div><div id=u3></div>"
        "<div id=g0 style='perspective:5px'></div>"
        "<div id=g1 style='perspective:5em'></div>"
        "<div id=g2 style='perspective:calc(10px + 2em)'></div>"
        "<div id=g3 style='perspective:none'></div>"
        "<div id=g4 style='perspective:50%'></div>"
        "<div id=g5 style='perspective:-5px'></div>"
        "<div id=g6 style='perspective:10'></div>"
        "<div id=g7 style='column-width:-5px'></div>"
        "<div id=g8 style='column-width:auto'></div>"
        "<div id=g9 style='text-underline-offset:-5px'></div>"
        "<div id=g10 style='text-underline-offset:50%'></div>"
        "<div id=g11 style='text-underline-offset:10'></div>"
        "<div id=g12 style='text-decoration-thickness:From-Font'></div>"
        "<div id=g13 style='text-decoration-thickness:50%'></div>"
        "<div id=g14 style='text-decoration-thickness:10'></div>"
        "<div id=g15 style='stroke-width:5em'></div>"
        "<div id=g16 style='stroke-width:50%'></div>"
        "</body></html>");
    js.notify_document_loaded();

    js.eval("var w = document.getElementById('u1');"
            "w.style.setProperty('perspective', '0');"
            "var v = document.getElementById('u2');"
            "v.style.setProperty('text-decoration-thickness', '0');");
    assert(cs(js, "u1", "perspective") == "0px");
    assert(js.eval("document.getElementById('u1').style.getPropertyValue('perspective')").to_string() == "0px");
    assert(cs(js, "u2", "text-decoration-thickness") == "0px");

    // Nothing was declared for these: the initial values the two references
    // read back (the two text longhands had no entry at all before Phase 840).
    assert(cs(js, "u1", "text-decoration-thickness") == "auto");
    assert(cs(js, "u2", "text-underline-offset") == "auto");
    assert(cs(js, "u3", "stroke-width") == "1px");
    assert(cs(js, "u3", "perspective") == "none");
    assert(cs(js, "u3", "column-width") == "auto");

    // A length keeps its unit and resolves what needs resolving.
    assert(cs(js, "g0", "perspective") == "5px");
    assert(cs(js, "g1", "perspective") == "80px");
    assert(cs(js, "g2", "perspective") == "42px");
    assert(cs(js, "g3", "perspective") == "none");

    // The grammar each rule carries, as both references read it: a percentage
    // and a negative length are refused for `perspective` (the declaration is
    // dropped and the computed value is the initial `none`, with nothing in
    // the style text), a negative length for `column-width` (`auto`), while
    // the two text longhands keep both.
    assert(cs(js, "g4", "perspective") == "none");
    assert(cs(js, "g5", "perspective") == "none");
    assert(js.eval("document.getElementById('g5').style.getPropertyValue('perspective')").to_string() == "");
    assert(cs(js, "g6", "perspective") == "none");
    assert(cs(js, "g7", "column-width") == "auto");
    assert(cs(js, "g8", "column-width") == "auto");
    assert(cs(js, "g9", "text-underline-offset") == "-5px");
    assert(cs(js, "g10", "text-underline-offset") == "50%");
    assert(cs(js, "g11", "text-underline-offset") == "auto");
    assert(cs(js, "g12", "text-decoration-thickness") == "from-font");
    assert(cs(js, "g13", "text-decoration-thickness") == "50%");
    assert(cs(js, "g14", "text-decoration-thickness") == "auto");

    // An SVG geometry property keeps a bare number as written: the two
    // references disagree on what a bare number reads back (jsdom 31 `10`,
    // Chromium 158 `10px`), so no reference answer exists for `10`; this
    // only pins what the paint path reads. Percentages and lengths agree.
    assert(cs(js, "g15", "stroke-width") == "80px");
    assert(cs(js, "g16", "stroke-width") == "50%");
    }
}
