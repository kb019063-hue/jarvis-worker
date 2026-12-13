// Phase 1099: the logical spellings of an out-of-flow box's four insets
// resolve to the same used sides as the physical properties.
TEST(resolved_logical_insets) {
    using namespace litebird;
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        document.body.style.margin='0';
        var host=document.createElement('div');
        host.style.cssText='position:relative;width:400px;height:200px';
        document.body.appendChild(host);
        var e=document.createElement('div');
        e.style.cssText='position:absolute;width:50px;height:20px;left:11px;right:13px;top:7px;bottom:9px';
        host.appendChild(e);
        function logical() {
          var s=getComputedStyle(e);
          return [s.insetInlineStart,s.insetInlineEnd,s.insetBlockStart,s.insetBlockEnd,s.insetInline,s.insetBlock].join('|');
        }
    )JS");
    assert(js.eval("logical()").to_string() == "11px|13px|7px|9px|11px 13px|7px 9px");
    js.eval("e.style.direction='rtl'");
    assert(js.eval("logical()").to_string() == "13px|11px|7px|9px|13px 11px|7px 9px");
    js.eval("e.style.cssText += ';writing-mode:vertical-rl;direction:ltr'");
    assert(js.eval("logical()").to_string() == "7px|9px|13px|11px|7px 9px|13px 11px");
    js.eval("e.style.cssText += ';writing-mode:vertical-lr;direction:rtl'");
    assert(js.eval("logical()").to_string() == "9px|7px|11px|13px|9px 7px|11px 13px");
    js.eval("e.style.cssText += ';writing-mode:sideways-lr;direction:ltr'");
    assert(js.eval("logical()").to_string() == "9px|7px|11px|13px|9px 7px|11px 13px");
    js.eval("e.style.cssText='position:absolute;width:50px;height:20px;inset-inline-start:10px'");
    assert(js.eval("logical()").to_string() == "10px|340px|0px|180px|10px 340px|0px 180px");
    js.eval("e.style.position='static';e.style.cssText='width:50px;height:20px'");
    assert(js.eval("logical()").to_string() == "auto|auto|auto|auto|auto|auto");
    js.eval("e.style.cssText='position:absolute;inset-inline-start:10%;';e.hidden=true");
    assert(js.eval("getComputedStyle(e).insetInlineStart").to_string() == "10%");
    assert(js.eval("getComputedStyle(e).insetInlineEnd").to_string() == "auto");
}
