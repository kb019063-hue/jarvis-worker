// The realm index must not root every replaced sheet, but a reachable member
// of its CSSOM graph must keep the original wrappers and their expandos.
TEST(stylesheet_replacement_gc_preserves_cssom_identity) {
    using namespace litebird;
    TestPage page;
    auto& js = page.load("<!doctype html><style id=s>@media screen{.a{color:red}} .b{color:blue}</style>");
    js.eval(R"JS(
        var el=document.getElementById('s'), old=el.sheet;
        var group=old.cssRules[0], inner=group.cssRules[0], media=old.media;
        var list=old.cssRules, decl=inner.style;
        old.tag='sheet'; group.tag='group'; inner.tag='inner'; media.tag='media';
        el.textContent='.new{color:green}';
    )JS");
    Heap::default_heap().collect_garbage();
    assert(js.eval("old===inner.parentStyleSheet && old===group.parentStyleSheet && old.media===media && old.cssRules[0]===group && group.cssRules[0]===inner && old.tag==='sheet' && media.tag==='media'").is_truthy());
    // Each kind of retained member independently anchors the graph.
    js.eval("old=null;group=null;inner=null;media=null;decl=null;");
    Heap::default_heap().collect_garbage();
    assert(js.eval("list[0].tag==='group' && list[0].parentStyleSheet.tag==='sheet' && list[0].parentStyleSheet.media.tag==='media'").is_truthy());
    js.eval("var keep=list[0].cssRules[0];list=null;");
    Heap::default_heap().collect_garbage();
    assert(js.eval("keep.tag==='inner' && keep.parentRule.tag==='group' && keep.parentStyleSheet.tag==='sheet'").is_truthy());
    js.eval("keep=null;");
    Heap::default_heap().collect_garbage();

    // A declaration or media list alone must also keep the parent graph.
    js.eval(R"JS(
        el.textContent='@font-face{font-family:before;src:url(x)}';
        var parent=el.sheet, font=parent.cssRules[0]; parent.tag='from-declaration';
        var onlyDecl=font.style; el.textContent='.other{color:red}'; parent=null; font=null;
    )JS");
    Heap::default_heap().collect_garbage();
    assert(js.eval("onlyDecl.parentRule.parentStyleSheet.tag==='from-declaration'").is_truthy());
    js.eval("onlyDecl=null;var m=el.sheet.media;el.sheet.tag='from-media';el.textContent='.other{color:blue}';");
    Heap::default_heap().collect_garbage();
    // The list remains usable even when no sheet wrapper is held directly.
    assert(js.eval("m.mediaText==='' ").is_truthy());
    js.eval("m=null;");
    Heap::default_heap().collect_garbage();

    // A borrowed getter must find the sheet's original cache even when the
    // caller comes from another realm.
    js.eval(R"JS(
        var frame=document.createElement('iframe');document.body.appendChild(frame);
        var child=frame.contentDocument, childStyle=child.createElement('style');
        childStyle.textContent='.x{color:red}';child.head.appendChild(childStyle);
        var childSheet=childStyle.sheet, childRule=childSheet.cssRules[0];
        var borrowed=Object.getOwnPropertyDescriptor(CSSRule.prototype,'parentStyleSheet').get;
    )JS");
    assert(js.eval("borrowed.call(childRule)===childSheet").is_truthy());
    js.eval("childStyle.textContent='.y{color:blue}';");
    Heap::default_heap().collect_garbage();
    assert(js.eval("borrowed.call(childRule)===childSheet").is_truthy());
    js.eval("frame.remove();frame=null;child=null;childStyle=null;childSheet=null;childRule=null;borrowed=null;");
    Heap::default_heap().collect_garbage();

    // Settled residues at different batch sizes stay flat after collection,
    // including rules, declarations, and media as well as bare sheets.
    auto batch = [&](int count) {
        js.eval("for(var j=0;j<" + std::to_string(count) + ";j++){"
                "el.textContent='.x{color:'+(j%2?'red':'blue')+'}';"
                "var x=el.sheet; x.cssRules[0].style.color; x.media.mediaText;} x=null;");
        Heap::default_heap().collect_garbage();
        return Heap::default_heap().collect_garbage().alive_cells;
    };
    size_t small = batch(200), large = batch(2000);
    std::fprintf(stderr, "CSSOM replacement GC residue: %zu -> %zu cells\n", small, large);
    assert(large <= small + 32);

    // An old disabled sheet's native address must not disable an unrelated
    // newly allocated sheet after the old wrapper has been collected.
    for (int k = 0; k < 20; ++k) {
        js.eval("el.textContent='body{color:red}';el.sheet.disabled=true;el.textContent='body{color:blue}';el.sheet;");
        Heap::default_heap().collect_garbage();
        assert(js.eval("!el.sheet.disabled && getComputedStyle(document.body).color==='rgb(0, 0, 255)'").is_truthy());
    }
}
