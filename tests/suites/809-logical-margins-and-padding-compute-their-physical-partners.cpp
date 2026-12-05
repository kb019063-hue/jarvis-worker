// Phase 809, finding 809: computed CSSOM values map logical margins and
// padding to physical partners for every modern writing mode; aliases share
// the cascade winner. This changes computed-style mapping, not layout.
TEST(logical_margins_and_padding_compute_their_physical_partners) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;

    struct WritingModeCase {
        const char* id;
        const char* mode;
        const char* direction;
        // Physical order: top, right, bottom, left.
        const char* logical_margin_physical[4];
        const char* logical_padding_physical[4];
        // Logical order: block-start, block-end, inline-start, inline-end.
        const char* physical_margin_logical[4];
        const char* physical_padding_logical[4];
    };
    const WritingModeCase writing_modes[] = {
        {"vrl-ltr", "vertical-rl", "ltr", {"3px", "7px", "5px", "11px"}, {"23px", "17px", "29px", "19px"},
         {"16px", "15px", "13px", "14px"}, {"20px", "19px", "17px", "18px"}},
        {"vrl-rtl", "vertical-rl", "rtl", {"5px", "7px", "3px", "11px"}, {"29px", "17px", "23px", "19px"},
         {"16px", "15px", "14px", "13px"}, {"20px", "19px", "18px", "17px"}},
        {"vlr-ltr", "vertical-lr", "ltr", {"3px", "11px", "5px", "7px"}, {"23px", "19px", "29px", "17px"},
         {"15px", "16px", "13px", "14px"}, {"19px", "20px", "17px", "18px"}},
        {"vlr-rtl", "vertical-lr", "rtl", {"5px", "11px", "3px", "7px"}, {"29px", "19px", "23px", "17px"},
         {"15px", "16px", "14px", "13px"}, {"19px", "20px", "18px", "17px"}},
        {"srl-ltr", "sideways-rl", "ltr", {"3px", "7px", "5px", "11px"}, {"23px", "17px", "29px", "19px"},
         {"16px", "15px", "13px", "14px"}, {"20px", "19px", "17px", "18px"}},
        {"srl-rtl", "sideways-rl", "rtl", {"5px", "7px", "3px", "11px"}, {"29px", "17px", "23px", "19px"},
         {"16px", "15px", "14px", "13px"}, {"20px", "19px", "18px", "17px"}},
        {"slr-ltr", "sideways-lr", "ltr", {"5px", "11px", "3px", "7px"}, {"29px", "19px", "23px", "17px"},
         {"15px", "16px", "14px", "13px"}, {"19px", "20px", "18px", "17px"}},
        {"slr-rtl", "sideways-lr", "rtl", {"3px", "11px", "5px", "7px"}, {"23px", "19px", "29px", "17px"},
         {"15px", "16px", "13px", "14px"}, {"19px", "20px", "17px", "18px"}},
    };

    std::string html = R"HTML(<!DOCTYPE html><html><head><title>809</title>
<style>
#specific.x { margin-top:41px; padding-top:42px; }
.x { margin-block-start:43px; padding-block-start:44px; }
#important { margin-top:51px !important; padding-top:52px !important; margin-block-start:53px; padding-block-start:54px; }
#important-reverse { margin-top:55px; padding-top:56px; margin-block-start:57px !important; padding-block-start:58px !important; }
#sheet-logical-last { margin-top:31px; padding-top:32px; }
#sheet-logical-last { margin-block-start:37px; padding-block-start:38px; }
#sheet-physical-last { margin-block-start:41px; padding-block-start:42px; }
#sheet-physical-last { margin-top:43px; padding-top:44px; }
</style></head><body>
<div id=ltr style='writing-mode:horizontal-tb;direction:ltr;margin-block-start:7px;margin-block-end:11px;margin-inline-start:3px;margin-inline-end:5px;padding-block-start:17px;padding-block-end:19px;padding-inline-start:23px;padding-inline-end:29px'></div>
<div id=rtl style='writing-mode:horizontal-tb;direction:rtl;margin-block-start:7px;margin-block-end:11px;margin-inline-start:3px;margin-inline-end:5px;padding-block-start:17px;padding-block-end:19px;padding-inline-start:23px;padding-inline-end:29px'></div>
<div id=physical style='writing-mode:horizontal-tb;direction:ltr;margin-top:13px;margin-bottom:14px;margin-left:15px;margin-right:16px;padding-top:17px;padding-bottom:18px;padding-left:19px;padding-right:20px'></div>
<div id=physical-rtl style='writing-mode:horizontal-tb;direction:rtl;margin-top:13px;margin-bottom:14px;margin-left:15px;margin-right:16px;padding-top:17px;padding-bottom:18px;padding-left:19px;padding-right:20px'></div>
<div id=zeros style='writing-mode:horizontal-tb;direction:ltr;margin-block-start:0;margin-block-end:0;margin-inline-start:0;margin-inline-end:0;padding-block-start:0;padding-block-end:0;padding-inline-start:0;padding-inline-end:0'></div>
<div id=empty style='writing-mode:horizontal-tb;direction:ltr'></div>
<div id=order-logical-last style='writing-mode:horizontal-tb;direction:ltr;margin-top:111px;margin-block-start:107px;margin-left:151px;margin-inline-start:147px;padding-top:211px;padding-block-start:207px;padding-left:251px;padding-inline-start:247px'></div>
<div id=order-physical-last style='writing-mode:horizontal-tb;direction:ltr;margin-block-start:117px;margin-top:113px;margin-inline-start:157px;margin-left:153px;padding-block-start:217px;padding-top:213px;padding-inline-start:257px;padding-left:253px'></div>
<div id=order-rtl style='writing-mode:horizontal-tb;direction:rtl;margin-right:61px;margin-inline-start:67px;padding-right:71px;padding-inline-start:73px'></div>
<div id=order-vertical style='writing-mode:vertical-rl;direction:rtl;margin-right:61px;margin-block-start:67px;padding-right:71px;padding-block-start:73px'></div>
<div id=shorthand-physical-first style='writing-mode:horizontal-tb;margin:1px 2px 3px 4px;margin-block-start:7px;padding:11px 12px 13px 14px;padding-block-start:17px'></div>
<div id=shorthand-physical-last style='writing-mode:horizontal-tb;margin-block-start:7px;margin:1px 2px 3px 4px;padding-block-start:17px;padding:11px 12px 13px 14px'></div>
<div id=specific class=x style='writing-mode:horizontal-tb;direction:ltr'></div>
<div id=important style='writing-mode:horizontal-tb'></div>
<div id=important-reverse style='writing-mode:horizontal-tb'></div>
<div id=sheet-logical-last style='writing-mode:horizontal-tb'></div>
<div id=sheet-physical-last style='writing-mode:horizontal-tb'></div>
<div id=legacy-lr style='writing-mode:lr;direction:ltr;margin-block-start:7px;margin-inline-start:3px'></div>
<div id=legacy-tb style='writing-mode:tb;direction:rtl;margin-block-start:7px;margin-block-end:11px;margin-inline-start:3px;margin-inline-end:5px'></div>
)HTML";

    auto add_div = [&](const std::string& id, const std::string& style) {
        html += "<div id='" + id + "' style='" + style + "'></div>";
    };
    for (const auto& mode : writing_modes) {
        std::string logical_style = std::string("writing-mode:") + mode.mode + ";direction:" + mode.direction +
            ";margin-block-start:7px;margin-block-end:11px;margin-inline-start:3px;margin-inline-end:5px;"
            "padding-block-start:17px;padding-block-end:19px;padding-inline-start:23px;padding-inline-end:29px";
        std::string physical_style = std::string("writing-mode:") + mode.mode + ";direction:" + mode.direction +
            ";margin-top:13px;margin-right:16px;margin-bottom:14px;margin-left:15px;"
            "padding-top:17px;padding-right:20px;padding-bottom:18px;padding-left:19px";
        add_div(std::string("logical-") + mode.id, logical_style);
        add_div(std::string("physical-") + mode.id, physical_style);
    }
    html += "</body></html>";

    js.load_page(html);
    js.notify_document_loaded();
    auto cs = [&](const char* id, const char* property) {
        std::string script = "getComputedStyle(document.getElementById('";
        script += id;
        script += "')).getPropertyValue('";
        script += property;
        script += "')";
        return js.eval(script).to_string();
    };
    const char* margin_logical_names[] = {"margin-block-start", "margin-block-end", "margin-inline-start", "margin-inline-end"};
    const char* padding_logical_names[] = {"padding-block-start", "padding-block-end", "padding-inline-start", "padding-inline-end"};
    const char* margin_physical_names[] = {"margin-top", "margin-right", "margin-bottom", "margin-left"};
    const char* padding_physical_names[] = {"padding-top", "padding-right", "padding-bottom", "padding-left"};

    // In horizontal-tb, the block sides are top/bottom; inline sides follow direction.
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

    // RTL swaps inline partners but never the block axis.
    assert(cs("physical-rtl", "margin-block-start") == "13px");
    assert(cs("physical-rtl", "margin-block-end") == "14px");
    assert(cs("physical-rtl", "margin-inline-start") == "16px");
    assert(cs("physical-rtl", "margin-inline-end") == "15px");
    assert(cs("physical-rtl", "padding-block-start") == "17px");
    assert(cs("physical-rtl", "padding-block-end") == "18px");
    assert(cs("physical-rtl", "padding-inline-start") == "20px");
    assert(cs("physical-rtl", "padding-inline-end") == "19px");

    // The two references agree for these eight vertical/sideways mode and direction pairs.
    for (const auto& mode : writing_modes) {
        const std::string logical_id = std::string("logical-") + mode.id;
        const std::string physical_id = std::string("physical-") + mode.id;
        std::string expected_margin, expected_padding;
        for (std::size_t side = 0; side < 4; ++side) {
            assert(cs(logical_id.c_str(), margin_physical_names[side]) == mode.logical_margin_physical[side]);
            assert(cs(logical_id.c_str(), padding_physical_names[side]) == mode.logical_padding_physical[side]);
            assert(cs(physical_id.c_str(), margin_logical_names[side]) == mode.physical_margin_logical[side]);
            assert(cs(physical_id.c_str(), padding_logical_names[side]) == mode.physical_padding_logical[side]);
            if (side) {
                expected_margin += " ";
                expected_padding += " ";
            }
            expected_margin += mode.logical_margin_physical[side];
            expected_padding += mode.logical_padding_physical[side];
        }
        assert(cs(logical_id.c_str(), "margin") == expected_margin);
        assert(cs(logical_id.c_str(), "padding") == expected_padding);
        assert(cs(logical_id.c_str(), "margin-block-start") == "7px");
        assert(cs(logical_id.c_str(), "margin-block-end") == "11px");
        assert(cs(logical_id.c_str(), "margin-inline-start") == "3px");
        assert(cs(logical_id.c_str(), "margin-inline-end") == "5px");
        assert(cs(logical_id.c_str(), "padding-block-start") == "17px");
        assert(cs(logical_id.c_str(), "padding-block-end") == "19px");
        assert(cs(logical_id.c_str(), "padding-inline-start") == "23px");
        assert(cs(logical_id.c_str(), "padding-inline-end") == "29px");
    }

    // Declaration order and cascade priority unify physical/logical aliases.
    assert(cs("order-logical-last", "margin-top") == "107px");
    assert(cs("order-logical-last", "margin-block-start") == "107px");
    assert(cs("order-logical-last", "margin-left") == "147px");
    assert(cs("order-logical-last", "margin-inline-start") == "147px");
    assert(cs("order-logical-last", "padding-top") == "207px");
    assert(cs("order-logical-last", "padding-block-start") == "207px");
    assert(cs("order-logical-last", "padding-left") == "247px");
    assert(cs("order-logical-last", "padding-inline-start") == "247px");
    assert(cs("order-physical-last", "margin-top") == "113px");
    assert(cs("order-physical-last", "margin-block-start") == "113px");
    assert(cs("order-physical-last", "margin-left") == "153px");
    assert(cs("order-physical-last", "margin-inline-start") == "153px");
    assert(cs("order-physical-last", "padding-top") == "213px");
    assert(cs("order-physical-last", "padding-block-start") == "213px");
    assert(cs("order-physical-last", "padding-left") == "253px");
    assert(cs("order-physical-last", "padding-inline-start") == "253px");
    assert(cs("order-rtl", "margin-right") == "67px");
    assert(cs("order-rtl", "margin-inline-start") == "67px");
    assert(cs("order-rtl", "padding-right") == "73px");
    assert(cs("order-rtl", "padding-inline-start") == "73px");
    assert(cs("order-vertical", "margin-right") == "67px");
    assert(cs("order-vertical", "margin-block-start") == "67px");
    assert(cs("order-vertical", "padding-right") == "73px");
    assert(cs("order-vertical", "padding-block-start") == "73px");
    assert(cs("shorthand-physical-first", "margin") == "7px 2px 3px 4px");
    assert(cs("shorthand-physical-first", "margin-top") == "7px");
    assert(cs("shorthand-physical-first", "margin-block-start") == "7px");
    assert(cs("shorthand-physical-first", "padding") == "17px 12px 13px 14px");
    assert(cs("shorthand-physical-first", "padding-top") == "17px");
    assert(cs("shorthand-physical-first", "padding-block-start") == "17px");
    assert(cs("shorthand-physical-last", "margin") == "1px 2px 3px 4px");
    assert(cs("shorthand-physical-last", "margin-top") == "1px");
    assert(cs("shorthand-physical-last", "margin-block-start") == "1px");
    assert(cs("shorthand-physical-last", "padding") == "11px 12px 13px 14px");
    assert(cs("shorthand-physical-last", "padding-top") == "11px");
    assert(cs("shorthand-physical-last", "padding-block-start") == "11px");

    // Specificity beats later source order; !important beats a later normal alias.
    assert(cs("specific", "margin-top") == "41px");
    assert(cs("specific", "margin-block-start") == "41px");
    assert(cs("specific", "padding-top") == "42px");
    assert(cs("specific", "padding-block-start") == "42px");
    assert(cs("important", "margin-top") == "51px");
    assert(cs("important", "margin-block-start") == "51px");
    assert(cs("important", "padding-top") == "52px");
    assert(cs("important", "padding-block-start") == "52px");
    assert(cs("important-reverse", "margin-top") == "57px");
    assert(cs("important-reverse", "margin-block-start") == "57px");
    assert(cs("important-reverse", "padding-top") == "58px");
    assert(cs("important-reverse", "padding-block-start") == "58px");
    assert(cs("sheet-logical-last", "margin-top") == "37px");
    assert(cs("sheet-logical-last", "margin-block-start") == "37px");
    assert(cs("sheet-logical-last", "padding-top") == "38px");
    assert(cs("sheet-logical-last", "padding-block-start") == "38px");
    assert(cs("sheet-physical-last", "margin-top") == "43px");
    assert(cs("sheet-physical-last", "margin-block-start") == "43px");
    assert(cs("sheet-physical-last", "padding-top") == "44px");
    assert(cs("sheet-physical-last", "padding-block-start") == "44px");

    // The accepted legacy writing-mode keywords map like their modern aliases
    // in Chromium; jsdom refuses to compute styles for those legacy values.
    assert(cs("legacy-lr", "margin-top") == "7px");
    assert(cs("legacy-lr", "margin-left") == "3px");
    assert(cs("legacy-tb", "margin-right") == "7px");
    assert(cs("legacy-tb", "margin-left") == "11px");
    assert(cs("legacy-tb", "margin-bottom") == "3px");
    assert(cs("legacy-tb", "margin-top") == "5px");

    // A unitless zero on any logical longhand is a computed length; aliases and
    // shorthands use that same canonical value. Missing logical values are 0px.
    for (const char* property : {"margin-block-start", "margin-block-end", "margin-inline-start", "margin-inline-end",
                                 "margin-top", "margin-right", "margin-bottom", "margin-left",
                                 "padding-block-start", "padding-block-end", "padding-inline-start", "padding-inline-end",
                                 "padding-top", "padding-right", "padding-bottom", "padding-left"}) {
        assert(cs("zeros", property) == "0px");
    }
    assert(cs("zeros", "margin") == "0px");
    assert(cs("zeros", "padding") == "0px");
    for (const char* property : {"margin-block-start", "margin-block-end", "margin-inline-start", "margin-inline-end",
                                 "padding-block-start", "padding-block-end", "padding-inline-start", "padding-inline-end"}) {
        assert(cs("empty", property) == "0px");
    }
}
