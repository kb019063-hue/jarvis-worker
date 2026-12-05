// Phase 789, finding 789: CSSOM maps horizontal logical insets to physical
// computed values. The physical values below were measured in jsdom 31.0.0
// and Chromium 158.0.8127.0; both references agree. This holds horizontal-tb
// only: vertical writing-mode mapping is outside the engine's support and was
// not measured in either reference.
TEST(horizontal_logical_insets_are_also_their_physical_computed_values) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>789</title></head><body>"
        "<div id=ltr style='writing-mode:horizontal-tb;direction:ltr;"
        "inset-block-start:7px;inset-block-end:11px;inset-inline-start:3px;inset-inline-end:5px'></div>"
        "<div id=rtl style='writing-mode:horizontal-tb;direction:rtl;"
        "inset-block-start:7px;inset-block-end:11px;inset-inline-start:3px;inset-inline-end:5px'></div>"
        "<div id=physical style='writing-mode:horizontal-tb;top:13px;left:17px'></div>"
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

    // The logical properties keep their own computed values. In horizontal-tb
    // their block sides are top/bottom, and their inline sides follow direction.
    {
        assert(cs("ltr", "inset-block-start") == "7px");
        assert(cs("ltr", "inset-block-end") == "11px");
        assert(cs("ltr", "inset-inline-start") == "3px");
        assert(cs("ltr", "inset-inline-end") == "5px");
        assert(cs("ltr", "top") == "7px");
        assert(cs("ltr", "bottom") == "11px");
        assert(cs("ltr", "left") == "3px");
        assert(cs("ltr", "right") == "5px");
        assert(cs("ltr", "inset") == "7px 5px 11px 3px");
    }
    {
        assert(cs("rtl", "inset-block-start") == "7px");
        assert(cs("rtl", "inset-block-end") == "11px");
        assert(cs("rtl", "inset-inline-start") == "3px");
        assert(cs("rtl", "inset-inline-end") == "5px");
        assert(cs("rtl", "top") == "7px");
        assert(cs("rtl", "bottom") == "11px");
        assert(cs("rtl", "right") == "3px");
        assert(cs("rtl", "left") == "5px");
        assert(cs("rtl", "inset") == "7px 3px 11px 5px");
    }

    // An explicitly declared physical inset continues to report its own value.
    assert(cs("physical", "top") == "13px");
    assert(cs("physical", "left") == "17px");
}
