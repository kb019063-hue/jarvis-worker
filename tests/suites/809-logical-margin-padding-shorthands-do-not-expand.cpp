// Phase 809 shorthand follow-up: logical axis shorthands expand to logical
// longhands, whose computed values map to their physical partners.
TEST(logical_margin_and_padding_axis_shorthands_expand_to_physical_computed_values) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;

    js.load_page(R"HTML(<!DOCTYPE html><html><head><title>809 logical shorthands</title>
<style>
#sheet-vrl { writing-mode:vertical-rl;direction:ltr;margin-block:11px 12px;padding-block:15px 16px; }
#sheet-vlr-rtl { writing-mode:vertical-lr;direction:rtl;margin-inline:21px 22px;padding-inline:23px 24px; }
#sheet-physical-last { writing-mode:horizontal-tb;direction:ltr;margin-block:61px 62px;margin-top:63px;padding-inline:65px 66px;padding-left:67px; }
#sheet-logical-last { writing-mode:horizontal-tb;direction:ltr;margin-top:71px;margin-block:72px 73px;padding-left:74px;padding-inline:75px 76px; }
</style></head><body>
<div id=inline style='writing-mode:horizontal-tb;direction:ltr;margin-block:5px 6px;margin-inline:7px 8px;padding-block:15px 16px;padding-inline:17px 18px'></div>
<div id=inline-rtl style='writing-mode:horizontal-tb;direction:rtl;margin-inline:9px 10px;padding-inline:19px 20px'></div>
<div id=single style='writing-mode:horizontal-tb;direction:ltr;margin-block:4px;padding-inline:5px'></div>
<div id=invalid style='writing-mode:horizontal-tb;direction:ltr;padding-block:1px 2px;padding-block:-1px 3px;margin-inline:4px 5px;margin-inline:6px 7px 8px'></div>
<div id=cascade-logical-last style='writing-mode:horizontal-tb;direction:ltr;margin-top:31px;margin-block:32px 33px;padding-left:41px;padding-inline:42px 43px'></div>
<div id=cascade-physical-last style='writing-mode:horizontal-tb;direction:ltr;margin-block:52px 53px;margin-top:51px;padding-inline:62px 63px;padding-left:61px'></div>
<div id=cascade-important style='writing-mode:horizontal-tb;direction:ltr;margin-top:71px !important;margin-block:72px 73px;padding-inline-start:81px !important;padding-inline:82px 83px'></div>
<div id=sheet-vrl></div><div id=sheet-vlr-rtl></div>
<div id=sheet-physical-last></div><div id=sheet-logical-last></div>
<div id=style-set style='writing-mode:horizontal-tb;direction:rtl'></div>
</body></html>)HTML");
    js.notify_document_loaded();

    auto cs = [&](const char* id, const char* property) {
        std::string script = "getComputedStyle(document.getElementById('";
        script += id;
        script += "')).getPropertyValue('";
        script += property;
        script += "')";
        return js.eval(script).to_string();
    };

    // In horizontal LTR, block sides map to top/bottom and inline sides to
    // left/right. Each shorthand computes from its two logical longhands.
    assert(cs("inline", "margin-block") == "5px 6px");
    assert(cs("inline", "margin-block-start") == "5px");
    assert(cs("inline", "margin-block-end") == "6px");
    assert(cs("inline", "margin-top") == "5px");
    assert(cs("inline", "margin-bottom") == "6px");
    assert(cs("inline", "margin-inline") == "7px 8px");
    assert(cs("inline", "margin-inline-start") == "7px");
    assert(cs("inline", "margin-inline-end") == "8px");
    assert(cs("inline", "margin-left") == "7px");
    assert(cs("inline", "margin-right") == "8px");
    assert(cs("inline", "margin") == "5px 8px 6px 7px");

    assert(cs("inline", "padding-block") == "15px 16px");
    assert(cs("inline", "padding-block-start") == "15px");
    assert(cs("inline", "padding-block-end") == "16px");
    assert(cs("inline", "padding-top") == "15px");
    assert(cs("inline", "padding-bottom") == "16px");
    assert(cs("inline", "padding-inline") == "17px 18px");
    assert(cs("inline", "padding-inline-start") == "17px");
    assert(cs("inline", "padding-inline-end") == "18px");
    assert(cs("inline", "padding-left") == "17px");
    assert(cs("inline", "padding-right") == "18px");
    assert(cs("inline", "padding") == "15px 18px 16px 17px");

    // The inline axis reverses in horizontal RTL; its logical values do not.
    assert(cs("inline-rtl", "margin-inline") == "9px 10px");
    assert(cs("inline-rtl", "margin-inline-start") == "9px");
    assert(cs("inline-rtl", "margin-inline-end") == "10px");
    assert(cs("inline-rtl", "margin-right") == "9px");
    assert(cs("inline-rtl", "margin-left") == "10px");
    assert(cs("inline-rtl", "margin") == "0px 9px 0px 10px");
    assert(cs("inline-rtl", "padding-inline") == "19px 20px");
    assert(cs("inline-rtl", "padding-right") == "19px");
    assert(cs("inline-rtl", "padding-left") == "20px");
    assert(cs("inline-rtl", "padding") == "0px 19px 0px 20px");

    // A single component supplies both logical sides.
    assert(cs("single", "margin-block") == "4px");
    assert(cs("single", "margin-block-start") == "4px");
    assert(cs("single", "margin-block-end") == "4px");
    assert(cs("single", "margin") == "4px 0px");
    assert(cs("single", "padding-inline") == "5px");
    assert(cs("single", "padding-inline-start") == "5px");
    assert(cs("single", "padding-inline-end") == "5px");
    assert(cs("single", "padding") == "0px 5px");

    // Invalid shorthand syntax is atomic: neither side is partially updated.
    assert(cs("invalid", "padding-block-start") == "1px");
    assert(cs("invalid", "padding-block-end") == "2px");
    assert(cs("invalid", "padding-top") == "1px");
    assert(cs("invalid", "padding-bottom") == "2px");
    assert(cs("invalid", "margin-inline-start") == "4px");
    assert(cs("invalid", "margin-inline-end") == "5px");
    assert(cs("invalid", "margin-left") == "4px");
    assert(cs("invalid", "margin-right") == "5px");

    // Axis shorthands also expand from stylesheet rules. The logical axis then
    // maps through the same writing-mode/direction table as the longhands.
    assert(cs("sheet-vrl", "margin-block") == "11px 12px");
    assert(cs("sheet-vrl", "margin-right") == "11px");
    assert(cs("sheet-vrl", "margin-left") == "12px");
    assert(cs("sheet-vrl", "margin") == "0px 11px 0px 12px");
    assert(cs("sheet-vrl", "padding-block") == "15px 16px");
    assert(cs("sheet-vrl", "padding-right") == "15px");
    assert(cs("sheet-vrl", "padding-left") == "16px");
    assert(cs("sheet-vrl", "padding") == "0px 15px 0px 16px");

    // vertical-lr with RTL maps inline start/end to bottom/top.
    assert(cs("sheet-vlr-rtl", "margin-inline") == "21px 22px");
    assert(cs("sheet-vlr-rtl", "margin-bottom") == "21px");
    assert(cs("sheet-vlr-rtl", "margin-top") == "22px");
    assert(cs("sheet-vlr-rtl", "margin") == "22px 0px 21px");
    assert(cs("sheet-vlr-rtl", "padding-inline") == "23px 24px");
    assert(cs("sheet-vlr-rtl", "padding-bottom") == "23px");
    assert(cs("sheet-vlr-rtl", "padding-top") == "24px");
    assert(cs("sheet-vlr-rtl", "padding") == "24px 0px 23px");

    // Logical and physical aliases still share the winner after expansion.
    assert(cs("cascade-logical-last", "margin-top") == "32px");
    assert(cs("cascade-logical-last", "margin-block-start") == "32px");
    assert(cs("cascade-logical-last", "margin-block-end") == "33px");
    assert(cs("cascade-logical-last", "margin-block") == "32px 33px");
    assert(cs("cascade-logical-last", "padding-left") == "42px");
    assert(cs("cascade-logical-last", "padding-inline-start") == "42px");
    assert(cs("cascade-logical-last", "padding-inline-end") == "43px");
    assert(cs("cascade-logical-last", "padding-inline") == "42px 43px");

    assert(cs("cascade-physical-last", "margin-top") == "51px");
    assert(cs("cascade-physical-last", "margin-block-start") == "51px");
    assert(cs("cascade-physical-last", "margin-block-end") == "53px");
    assert(cs("cascade-physical-last", "margin-block") == "51px 53px");
    assert(cs("cascade-physical-last", "padding-left") == "61px");
    assert(cs("cascade-physical-last", "padding-inline-start") == "61px");
    assert(cs("cascade-physical-last", "padding-inline-end") == "63px");
    assert(cs("cascade-physical-last", "padding-inline") == "61px 63px");

    assert(cs("cascade-important", "margin-top") == "71px");
    assert(cs("cascade-important", "margin-block-start") == "71px");
    assert(cs("cascade-important", "margin-block-end") == "73px");
    assert(cs("cascade-important", "padding-inline-start") == "81px");
    assert(cs("cascade-important", "padding-left") == "81px");
    assert(cs("cascade-important", "padding-inline-end") == "83px");
    assert(cs("cascade-important", "padding-right") == "83px");

    // Stylesheet source order has the same alias behavior.
    assert(cs("sheet-physical-last", "margin-top") == "63px");
    assert(cs("sheet-physical-last", "margin-block-start") == "63px");
    assert(cs("sheet-physical-last", "margin-block-end") == "62px");
    assert(cs("sheet-physical-last", "padding-left") == "67px");
    assert(cs("sheet-physical-last", "padding-inline-start") == "67px");
    assert(cs("sheet-physical-last", "padding-inline-end") == "66px");
    assert(cs("sheet-logical-last", "margin-top") == "72px");
    assert(cs("sheet-logical-last", "margin-block-start") == "72px");
    assert(cs("sheet-logical-last", "padding-left") == "75px");
    assert(cs("sheet-logical-last", "padding-inline-start") == "75px");

    // CSSStyleDeclaration's shorthand setter and serializer use the same pair
    // expansion, then computed style maps the inline RTL physical partners.
    const std::string set_result = js.eval(
        "var e = document.getElementById('style-set');"
        "e.style.setProperty('margin-block', '91px 92px');"
        "e.style.setProperty('padding-inline', '93px 94px');"
        "e.style.getPropertyValue('margin-block') + '/' + e.style.getPropertyValue('padding-inline') + '/' +"
        "getComputedStyle(e).getPropertyValue('margin-top') + '/' +"
        "getComputedStyle(e).getPropertyValue('padding-right') + '/' +"
        "getComputedStyle(e).getPropertyValue('padding-left')").to_string();
    assert(set_result == "91px 92px/93px 94px/91px/93px/94px");
}
