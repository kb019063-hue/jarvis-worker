// Phase 921, finding 921: a flex item's percentage margins, paddings, and
// widths resolve against the flex container's inner inline size (CSS Flexbox 1
// §4.2), not against the item's own width or the equal-split initial probe
// width. Before this change, the row pass in LayoutBox::layout_flex() called
// child->layout(child_avail_w) without setting child->width_basis_override, so
// resolve_percentages() used child_avail_w (50px for width:50px, 200px for
// width:200px, or container_width / N for auto-width items).
//
// Each expectation below is CSS Flexbox 1 §4.2 arithmetic (also checked against
// Chromium 158.0.8127.0 via tools/reference/reference_boxes.cjs), together with
// controls for fixed px margins, column containers, negative padding clamping,
// descendant percentage isolation, zero-width containers, and dynamic resize.
TEST(a_flex_items_percentage_margin_and_padding) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0');
        var checks = [];
        function eq(name, got, exp) {
            if (Math.abs(got - exp) > 0.01) {
                checks.push(name + ': got ' + got + ', expected ' + exp);
            }
        }
        function addHtml(html) {
            var host = document.createElement('div');
            host.innerHTML = html;
            document.body.appendChild(host);
            return host;
        }
        function rect(id) {
            return document.getElementById(id).getBoundingClientRect();
        }

        // --- Task 898 table (400px row container) + negative percentage ---
        addHtml(
            '<div style="display:flex;width:400px;height:20px"><div id="t1" style="margin-left:5%;width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="t2" style="margin-left:5%;width:200px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="t3" style="padding-left:5%;width:50px"><div id="t3i" style="width:10px;height:10px"></div></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="t4a" style="margin-right:5%;width:50px"></div><div id="t4b" style="width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="t5" style="margin-left:calc(10px + 5%);width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="t6" style="margin-left:20px;width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="t7" style="width:50%"></div></div>' +
            '<div id="c8" style="display:flex;flex-direction:column;width:400px;height:100px"><div id="t8" style="margin-top:5%;height:20px;width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="t9a" style="margin-left:-5%;width:50px"></div><div id="t9b" style="width:50px"></div></div>'
        );
        eq('t1 margin-left:5% w:50', rect('t1').left, 20);
        eq('t2 margin-left:5% w:200', rect('t2').left, 20);
        eq('t3 padding-left:5% inner left', rect('t3i').left, 20);
        eq('t3 padding-left:5% outer width', rect('t3').width, 70);
        eq('t4 margin-right:5% next left', rect('t4b').left, 70);
        eq('t5 margin-left:calc(10px+5%)', rect('t5').left, 30);
        eq('t6 control margin-left:20px', rect('t6').left, 20);
        eq('t7 control single width:50%', rect('t7').width, 200);
        eq('t8 control column margin-top:5%', rect('t8').top - rect('c8').top, 20);
        eq('t9 negative margin-left:-5%', rect('t9a').left, -20);
        eq('t9 negative margin-left next left', rect('t9b').left, 30);

        // --- All four edges, shorthands, calc subtraction, negative clamping ---
        addHtml(
            '<div id="cm1" style="display:flex;width:400px;height:100px;align-items:flex-start"><div id="mtop" style="margin-top:5%;width:50px;height:20px"></div></div>' +
            '<div id="cm2" style="display:flex;width:400px"><div id="mbot" style="margin-bottom:5%;width:50px;height:20px"></div></div>' +
            '<div id="cp4" style="display:flex;width:400px;align-items:flex-start"><div id="pad4" style="padding:5%;width:50px;height:20px"><div id="pad4i" style="width:10px;height:10px"></div></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="msh1" style="margin:0 5%;width:50px"></div><div id="msh2" style="width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="mshc" style="margin:0 calc(10px + 5%);width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="mshn1" style="margin:0 -5%;width:50px"></div><div id="mshn2" style="width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="mnegc" style="margin-left:calc(10px - 5%);width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="pneg" style="padding-left:calc(5px - 10%);width:50px"><div id="pnegi" style="width:10px;height:10px"></div></div></div>'
        );
        eq('row margin-top:5%', rect('mtop').top - rect('cm1').top, 20);
        eq('row margin-bottom:5% container h', rect('cm2').height, 40);
        eq('padding:5% width', rect('pad4').width, 90);
        eq('padding:5% height', rect('pad4').height, 60);
        eq('padding:5% inner dx', rect('pad4i').left - rect('pad4').left, 20);
        eq('padding:5% inner dy', rect('pad4i').top - rect('pad4').top, 20);
        eq('margin:0 5% first left', rect('msh1').left, 20);
        eq('margin:0 5% second left', rect('msh2').left, 90);
        eq('margin:0 calc(10px+5%) left', rect('mshc').left, 30);
        eq('margin:0 -5% first left', rect('mshn1').left, -20);
        eq('margin:0 -5% second left', rect('mshn2').left, 10);
        eq('margin-left:calc(10px-5%)', rect('mnegc').left, -10);
        eq('padding-left:calc(5px-10%) clamped', rect('pnegi').left - rect('pneg').left, 0);

        // --- box-sizing: border-box, padding > width, descendant isolation ---
        addHtml(
            '<div style="display:flex;width:400px;height:20px"><div id="bb" style="box-sizing:border-box;padding-left:5%;width:50px"><div id="bbi" style="width:50%;height:10px"></div></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="cb" style="padding-left:5%;width:50px"><div id="cbi" style="width:50%;height:10px"></div></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="bbo" style="box-sizing:border-box;padding-left:20%;width:50px"><div id="bboi" style="width:10px;height:10px"></div></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="nest" style="display:flex;margin-left:5%;width:100px;height:20px"><div id="nesti" style="margin-left:10%;width:20px;height:20px"></div></div></div>'
        );
        eq('border-box width preserved', rect('bb').width, 50);
        eq('border-box inner left', rect('bbi').left, 20);
        eq('border-box descendant 50% of 30', rect('bbi').width, 15);
        eq('content-box descendant 50% of 50', rect('cbi').width, 25);
        eq('border-box pad>width outer width', rect('bbo').width, 80);
        eq('border-box pad>width inner left', rect('bboi').left, 80);
        eq('nested flex outer left (5% of 400)', rect('nest').left, 20);
        eq('nested flex inner dx (10% of 100)', rect('nesti').left - rect('nest').left, 10);

        // --- Multi-item width/min-width/max-width/flex-basis (not width / N) ---
        addHtml(
            '<div style="display:flex;width:400px;height:20px"><div id="w1" style="width:50%;flex-shrink:0"></div><div id="w2" style="width:50%;flex-shrink:0"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="fb1" style="flex:0 0 50px;margin-left:5%"></div><div id="fb2" style="flex:0 0 50px;margin-left:5%"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="minw" style="width:20px;min-width:25%"></div><div id="maxw" style="width:300px;max-width:50%"></div></div>'
        );
        eq('two width:50% first width', rect('w1').width, 200);
        eq('two width:50% second left', rect('w2').left, 200);
        eq('two flex-basis:50px first left', rect('fb1').left, 20);
        eq('two flex-basis:50px second left', rect('fb2').left, 90);
        eq('min-width:25%', rect('minw').width, 100);
        eq('max-width:50%', rect('maxw').width, 200);

        // --- Padded/bordered container uses inner content width (360px) ---
        addHtml(
            '<div style="display:flex;width:400px;box-sizing:border-box;border:10px solid #000;padding:10px;height:60px"><div id="padc" style="margin-left:5%;width:50px"></div></div>'
        );
        eq('padded+bordered container inner basis 360', rect('padc').left, 38);

        // --- Direction, wrap, grow, shrink, alignment, gap ---
        addHtml(
            '<div style="display:flex;flex-direction:row-reverse;width:400px;height:20px"><div id="rev" style="margin-right:5%;width:50px"></div></div>' +
            '<div id="cw" style="display:flex;flex-wrap:wrap;width:400px"><div id="wr1" style="width:200px;height:20px"></div><div id="wr2" style="margin-left:5%;width:190px;height:20px"></div></div>' +
            '<div id="cwr" style="display:flex;flex-wrap:wrap-reverse;width:400px"><div id="wrr1" style="width:200px;height:20px"></div><div id="wrr2" style="margin-left:5%;width:190px;height:20px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="g1" style="margin-left:10%;width:50px;flex-grow:1"></div><div id="g2" style="width:50px;flex-grow:1"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="s1" style="margin-left:5%;width:200px"></div><div id="s2" style="margin-right:5%;width:200px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="sm1" style="margin-left:5%;width:200px;min-width:55%"></div><div id="sm2" style="width:200px"></div></div>' +
            '<div style="display:flex;justify-content:center;width:400px;height:20px"><div id="jc" style="margin-left:5%;width:50px"></div></div>' +
            '<div style="display:flex;justify-content:flex-end;width:400px;height:20px"><div id="je" style="margin-right:5%;width:50px"></div></div>' +
            '<div style="display:flex;gap:10px;width:400px;height:20px"><div id="gg1" style="margin-right:5%;width:50px"></div><div id="gg2" style="margin-left:5%;width:50px"></div></div>' +
            '<div id="cstr" style="display:flex;width:400px;height:100px"><div id="str" style="margin-top:5%;margin-bottom:5%;padding-top:5%;width:50px"><div id="stri" style="width:10px;height:10px"></div></div></div>'
        );
        eq('row-reverse margin-right:5%', rect('rev').left, 330);
        eq('wrap item 2 pushed down', rect('wr2').top - rect('cw').top, 20);
        eq('wrap item 2 left', rect('wr2').left, 20);
        eq('wrap-reverse item 2 top', rect('wrr2').top - rect('cwr').top, 0);
        eq('wrap-reverse item 2 left', rect('wrr2').left, 20);
        eq('flex-grow left', rect('g1').left, 40);
        eq('flex-grow width', rect('g1').width, 180);
        eq('flex-grow sibling left', rect('g2').left, 220);
        eq('flex-shrink item 1 left', rect('s1').left, 20);
        eq('flex-shrink item 1 width', rect('s1').width, 180);
        eq('flex-shrink item 2 left', rect('s2').left, 200);
        eq('flex-shrink min-width:55% floor', rect('sm1').width, 220);
        eq('flex-shrink sibling after floor', rect('sm2').width, 160);
        eq('justify-content:center left', rect('jc').left, 185);
        eq('justify-content:flex-end left', rect('je').left, 330);
        eq('gap + margin-right/left:5%', rect('gg2').left, 100);
        eq('stretch top margin:5%', rect('str').top - rect('cstr').top, 20);
        eq('stretch border-box height', rect('str').height, 60);
        eq('stretch inner padding-top:5%', rect('stri').top - rect('str').top, 20);

        // --- Zero-width container (width_basis_override == 0.0 must be active) ---
        addHtml(
            '<div style="display:flex;width:0px;height:20px"><div id="z1" style="margin-left:5%;width:50px"></div><div id="z2" style="margin-left:calc(10px + 5%);width:50px"></div></div>' +
            '<div style="display:flex;width:0px;height:20px"><div id="z3" style="margin-left:5%;width:50px;flex-shrink:0"></div><div id="z4" style="margin-left:calc(10px + 5%);width:50px;flex-shrink:0"></div></div>'
        );
        eq('0px container margin-left:5%', rect('z1').left, 0);
        eq('0px container shrunk calc(10px+5%)', rect('z2').left, 10);
        eq('0px container no-shrink margin-left:5%', rect('z3').left, 0);
        eq('0px container no-shrink calc(10px+5%)', rect('z4').left, 60);

        // --- Item & container display variants + column controls ---
        addHtml(
            '<div style="display:inline-flex;width:400px;height:20px"><div id="ifx" style="margin-left:5%;width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:20px"><div id="ib" style="display:inline-block;margin-left:5%;width:50px"></div></div>' +
            '<div style="display:flex;width:400px;height:40px"><div id="grd" style="display:grid;grid-template-columns:1fr;margin-left:5%;padding-left:5%;width:50px;height:20px"><div id="grdi" style="width:10px;height:10px"></div></div></div>' +
            '<div id="ccol" style="display:flex;flex-direction:column;width:400px"><div id="col1" style="margin-left:5%;padding-left:5%;margin-bottom:5%;width:50px;height:20px"><div id="col1i" style="width:10px;height:10px"></div></div><div id="col2" style="width:50px;height:20px"></div></div>' +
            '<div id="ccolr" style="display:flex;flex-direction:column-reverse;width:400px;height:100px"><div id="colr1" style="margin-bottom:5%;margin-left:5%;width:50px;height:20px"></div></div>'
        );
        eq('inline-flex item margin-left:5%', rect('ifx').left, 20);
        eq('inline-block item margin-left:5%', rect('ib').left, 20);
        eq('grid item margin-left:5%', rect('grd').left, 20);
        eq('grid item padding-left:5%', rect('grdi').left, 40);
        eq('column item margin-left:5%', rect('col1').left, 20);
        eq('column item padding-left:5%', rect('col1i').left, 40);
        eq('column item margin-bottom:5% next dy', rect('col2').top - rect('ccol').top, 40);
        eq('column-reverse margin-left:5%', rect('colr1').left, 20);
        eq('column-reverse margin-bottom:5%', rect('colr1').top - rect('ccolr').top, 60);

        // --- Dynamic resize: saved width_basis_override restored, re-layout exact ---
        addHtml(
            '<div id="dfc" style="display:flex;width:400px;height:20px">' +
              '<div id="da" style="width:50%;flex-shrink:0"></div>' +
              '<div id="db" style="margin-left:calc(10px + 5%);padding-left:5%;width:50px;flex-shrink:0"><div id="dbi" style="width:50%;height:10px"></div></div>' +
            '</div>' +
            '<div id="dfw" style="display:flex;flex-wrap:wrap;width:400px">' +
              '<div style="flex:0 0 200px;height:20px"></div>' +
              '<div id="de" style="margin-left:5%;width:190px;height:20px"></div>' +
            '</div>'
        );
        eq('resize 400 da.width', rect('da').width, 200);
        eq('resize 400 db.left', rect('db').left, 230);
        eq('resize 400 db.width', rect('db').width, 70);
        eq('resize 400 dbi.width', rect('dbi').width, 25);
        eq('resize 400 de wrapped dy', rect('de').top - rect('dfw').top, 20);

        document.getElementById('dfc').style.width = '600px';
        document.getElementById('dfw').style.width = '600px';
        eq('resize 600 da.width', rect('da').width, 300);
        eq('resize 600 db.left', rect('db').left, 340);
        eq('resize 600 db.width', rect('db').width, 80);
        eq('resize 600 dbi.width', rect('dbi').width, 25);
        eq('resize 600 de unwrapped dy', rect('de').top - rect('dfw').top, 0);
        eq('resize 600 de unwrapped left', rect('de').left, 230);

        document.getElementById('dfc').style.width = '200px';
        document.getElementById('dfw').style.width = '200px';
        eq('resize 200 da.width', rect('da').width, 100);
        eq('resize 200 db.left', rect('db').left, 120);
        eq('resize 200 db.width', rect('db').width, 60);
        eq('resize 200 dbi.width', rect('dbi').width, 25);
        eq('resize 200 de re-wrapped dy', rect('de').top - rect('dfw').top, 20);
        eq('resize 200 de re-wrapped left', rect('de').left, 10);

        window.__failures = checks.join('\n');
    )JS");

    const std::string failures = js.eval("window.__failures").to_string();
    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());
}
