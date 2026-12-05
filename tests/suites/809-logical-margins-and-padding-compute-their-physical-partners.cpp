// Phase 809, finding 809: horizontal logical margins and padding expose
// their physical computed counterparts in CSSOM. jsdom 31 and Chromium 158
// agree in both directions; vertical writing modes are outside this engine's
// supported layout and are not claimed here.
TEST(horizontal_logical_margins_and_padding_compute_their_physical_partners) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>809</title></head><body>"
        "<div id=ltr style='writing-mode:horizontal-tb;direction:ltr;"
        "margin-block-start:7px;margin-block-end:11px;margin-inline-start:3px;margin-inline-end:5px;"
        "padding-block-start:17px;padding-block-end:19px;padding-inline-start:23px;padding-inline-end:29px'></div>"
        "<div id=rtl style='writing-mode:horizontal-tb;direction:rtl;"
        "margin-block-start:7px;margin-block-end:11px;margin-inline-start:3px;margin-inline-end:5px;"
        "padding-block-start:17px;padding-block-end:19px;padding-inline-start:23px;padding-inline-end:29px'></div>"
        "<div id=physical style='writing-mode:horizontal-tb;direction:ltr;"
        "margin-top:13px;margin-bottom:14px;margin-left:15px;margin-right:16px;"
        "padding-top:17px;padding-bottom:18px;padding-left:19px;padding-right:20px'></div>"
        "<div id=physical-rtl style='writing-mode:horizontal-tb;direction:rtl;"
        "margin-top:13px;margin-bottom:14px;margin-left:15px;margin-right:16px;"
        "padding-top:17px;padding-bottom:18px;padding-left:19px;padding-right:20px'></div>"
        "<div id=zeros style='writing-mode:horizontal-tb;direction:ltr;"
        "margin-block-start:0;margin-block-end:0;margin-inline-start:0;margin-inline-end:0;"
        "padding-block-start:0;padding-block-end:0;padding-inline-start:0;padding-inline-end:0'></div>"
        "<div id=empty style='writing-mode:horizontal-tb;direction:ltr'></div>"
        "</body></html>");
    js.notify_document_loaded();
    auto cs = [&](const char* id, const char* property) {
        std::string script = "getComputedStyle(document.getElementById('";
        script += id;
        script += "')).getPropertyValue('";
        script += property;
        script += "')";
        return js.eval(script).to_string();
    };

    // In horizontal-tb the block sides are top/bottom, while the inline sides
    // follow direction. The declared logical values remain available as such.
    assert(cs("ltr", "margin-block-start") == "7px");
    assert(cs("ltr", "margin-block-end") == "11px");
    assert(cs("ltr", "margin-inline-start") == "3px");
    assert(cs("ltr", "margin-inline-end") == "5px");
    assert(cs("ltr", "margin-top") == "7px");
    assert(cs("ltr", "margin-right") == "5px");
    assert(cs("ltr", "margin-bottom") == "11px");
    assert(cs("ltr", "margin-left") == "3px");
    assert(cs("ltr", "margin") == "7px 5px 11px 3px");

    assert(cs("ltr", "padding-block-start") == "17px");
    assert(cs("ltr", "padding-block-end") == "19px");
    assert(cs("ltr", "padding-inline-start") == "23px");
    assert(cs("ltr", "padding-inline-end") == "29px");
    assert(cs("ltr", "padding-top") == "17px");
    assert(cs("ltr", "padding-right") == "29px");
    assert(cs("ltr", "padding-bottom") == "19px");
    assert(cs("ltr", "padding-left") == "23px");
    assert(cs("ltr", "padding") == "17px 29px 19px 23px");

    assert(cs("rtl", "margin-block-start") == "7px");
    assert(cs("rtl", "margin-block-end") == "11px");
    assert(cs("rtl", "margin-inline-start") == "3px");
    assert(cs("rtl", "margin-inline-end") == "5px");
    assert(cs("rtl", "margin-top") == "7px");
    assert(cs("rtl", "margin-right") == "3px");
    assert(cs("rtl", "margin-bottom") == "11px");
    assert(cs("rtl", "margin-left") == "5px");
    assert(cs("rtl", "margin") == "7px 3px 11px 5px");

    assert(cs("rtl", "padding-block-start") == "17px");
    assert(cs("rtl", "padding-block-end") == "19px");
    assert(cs("rtl", "padding-inline-start") == "23px");
    assert(cs("rtl", "padding-inline-end") == "29px");
    assert(cs("rtl", "padding-top") == "17px");
    assert(cs("rtl", "padding-right") == "23px");
    assert(cs("rtl", "padding-bottom") == "19px");
    assert(cs("rtl", "padding-left") == "29px");
    assert(cs("rtl", "padding") == "17px 23px 19px 29px");

    // A physical-only declaration is also readable through its logical names.
    assert(cs("physical", "margin-top") == "13px");
    assert(cs("physical", "margin-right") == "16px");
    assert(cs("physical", "margin-bottom") == "14px");
    assert(cs("physical", "margin-left") == "15px");
    assert(cs("physical", "margin-block-start") == "13px");
    assert(cs("physical", "margin-block-end") == "14px");
    assert(cs("physical", "margin-inline-start") == "15px");
    assert(cs("physical", "margin-inline-end") == "16px");
    assert(cs("physical", "padding-top") == "17px");
    assert(cs("physical", "padding-right") == "20px");
    assert(cs("physical", "padding-bottom") == "18px");
    assert(cs("physical", "padding-left") == "19px");
    assert(cs("physical", "padding-block-start") == "17px");
    assert(cs("physical", "padding-block-end") == "18px");
    assert(cs("physical", "padding-inline-start") == "19px");
    assert(cs("physical", "padding-inline-end") == "20px");

    // The inline reverse mapping follows direction too: under rtl, start is
    // the physical right side and end is the physical left side.
    assert(cs("physical-rtl", "margin-block-start") == "13px");
    assert(cs("physical-rtl", "margin-block-end") == "14px");
    assert(cs("physical-rtl", "margin-inline-start") == "16px");
    assert(cs("physical-rtl", "margin-inline-end") == "15px");
    assert(cs("physical-rtl", "padding-block-start") == "17px");
    assert(cs("physical-rtl", "padding-block-end") == "18px");
    assert(cs("physical-rtl", "padding-inline-start") == "20px");
    assert(cs("physical-rtl", "padding-inline-end") == "19px");

    // A unitless zero on any logical longhand is a computed length, and the
    // physical aliases and shorthands use that same canonical value.
    for (const char* property : {"margin-block-start", "margin-block-end", "margin-inline-start", "margin-inline-end",
                                 "margin-top", "margin-right", "margin-bottom", "margin-left",
                                 "padding-block-start", "padding-block-end", "padding-inline-start", "padding-inline-end",
                                 "padding-top", "padding-right", "padding-bottom", "padding-left"}) {
        assert(cs("zeros", property) == "0px");
    }
    assert(cs("zeros", "margin") == "0px");
    assert(cs("zeros", "padding") == "0px");

    // The logical longhands have their own zero initial computed value even
    // when neither spelling is declared.
    for (const char* property : {"margin-block-start", "margin-block-end", "margin-inline-start", "margin-inline-end",
                                 "padding-block-start", "padding-block-end", "padding-inline-start", "padding-inline-end"}) {
        assert(cs("empty", property) == "0px");
    }
}
