// Phase 1599, finding 1599: a style wrapper that held a precise integer kept it after its
// `style` attribute was removed and restored, so a later CSSOM write of the same value
// was a no-op and the cascade read the rounded public text (1234570 for calc(1234567)).
// `load()` took its cached block as current whenever the public text matched, and the write
// compared only the block's own text. The answers are Chromium 158's, read through
// tests/computed/1533-style-precision-control.js and the sequence of Phase 1599's probe.
TEST(a_cssom_rewrite_after_restoring_style_keeps_the_rounded_integer) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load("<!doctype html><html><head><meta charset=\"utf-8\"></head><body></body></html>");
    JsInterpreter& js = page.js;

    // The sequence on one element: its wrapper is the one kept from the first write.
    const std::string seq = js.eval(R"JS(
        var out = [];
        var e=document.createElement('div');document.body.appendChild(e);
        e.style.zIndex='calc(1234567)';var text=e.getAttribute('style');
        out.push('s1 attr=' + text + ' z=' + getComputedStyle(e).zIndex);
        e.removeAttribute('style');
        e.setAttribute('style',text);
        out.push('s3 attr=' + e.getAttribute('style') + ' z=' + getComputedStyle(e).zIndex);
        e.style.zIndex='calc(1234567)';
        out.push('s4 attr=' + e.getAttribute('style') + ' z=' + getComputedStyle(e).zIndex);
        var f=document.createElement('div');document.body.appendChild(f);
        f.setAttribute('style',text);
        f.style.zIndex='calc(1234567)';
        out.push('fresh attr=' + f.getAttribute('style') + ' z=' + getComputedStyle(f).zIndex);
        var g=document.createElement('div');document.body.appendChild(g);
        g.setAttribute('style',text);
        out.push('g-restored-only z=' + getComputedStyle(g).zIndex);
        g.style.zIndex='calc(1234567)';
        out.push('g-after-style z=' + getComputedStyle(g).zIndex + ' attr=' + g.getAttribute('style'));
        out.join('\n');
    )JS").to_string();
    const std::string seq_expected = "s1 attr=z-index: calc(1.23457e+06); z=1234567\ns3 attr=z-index: calc(1.23457e+06); z=1234570\ns4 attr=z-index: calc(1.23457e+06); z=1234567\nfresh attr=z-index: calc(1.23457e+06); z=1234567\ng-restored-only z=1234570\ng-after-style z=1234567 attr=z-index: calc(1.23457e+06);";
    if (seq != seq_expected) std::fprintf(stderr, "SEQ:\n%s\n--- expected:\n%s\n", seq.c_str(), seq_expected.c_str());
    assert(seq == seq_expected);

    // The control's thirteen questions, read in the same order.
    const std::string control = js.eval(R"JS(
        var out = [];
        function run(probe){
        var e=document.createElement('div');document.body.appendChild(e);
        function report(q){out.push(probe+' '+q+' => '+getComputedStyle(e).zIndex);}
        e.style.zIndex='calc(1234567)';var text=e.getAttribute('style');report('CSSOM initial');
        e.setAttribute('style',text);report('same style');
        e.setAttribute('style',text+' ');report('changed style');
        e.style.zIndex='calc(1234567)';e.removeAttribute('style');report('removed style');
        e.setAttribute('style',text);report('restored public text');
        e.style.zIndex='calc(1234567)';if(probe==='read')report('CSSOM restore before ARIA');
        e.setAttribute('aria-controls','c');report('ordinary ARIA attribute write');
        }
        run('read');run('no-read');
        out.join('\n');
    )JS").to_string();
    const std::string control_expected = "read CSSOM initial => 1234567\nread same style => 1234567\nread changed style => 1234570\nread removed style => auto\nread restored public text => 1234570\nread CSSOM restore before ARIA => 1234567\nread ordinary ARIA attribute write => 1234567\nno-read CSSOM initial => 1234567\nno-read same style => 1234567\nno-read changed style => 1234570\nno-read removed style => auto\nno-read restored public text => 1234570\nno-read ordinary ARIA attribute write => 1234567";
    if (control != control_expected) std::fprintf(stderr, "CONTROL:\n%s\n--- expected:\n%s\n", control.c_str(), control_expected.c_str());
    assert(control == control_expected);
}
