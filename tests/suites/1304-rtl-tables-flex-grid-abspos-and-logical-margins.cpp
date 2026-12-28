// Phase 1304, finding 1304: RTL horizontal alignment and margin resolution for
// tables, flex containers, grid containers, out-of-flow static positions,
// `dir`-attribute logical properties, automatic table surplus distribution,
// `display: inline-table`, and atomic inlines after text on RTL lines.
// Every expectation matches Chromium 158.0.8127.0 (font advances within 0.02px).
TEST(rtl_tables_flex_grid_abspos_and_logical_margins) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
  body { margin: 0; font: 16px/20px monospace; }
  .cb { width: 400px; }
  .rtl { direction: rtl; }
  table { border-collapse: collapse; border-spacing: 0; }
  td { padding: 0; border: 0; height: 20px; }
</style>

<!-- 1..12: all twelve cases from docs/tasks/947 -->
<div class="cb rtl">
  <table id="t1"><tr><td id="t1c1" style="width:100px"></td><td style="width:60px"></td></tr></table>
</div>
<div class="cb rtl">
  <table id="t2" style="display:inline-table"><tr><td id="t2c1" style="width:100px"></td><td style="width:60px"></td></tr></table>
</div>
<div class="cb rtl">
  <table id="t3" style="direction:ltr"><tr><td id="t3c1" style="width:100px"></td><td style="width:60px"></td></tr></table>
</div>
<div class="cb">
  <table id="t4" style="direction:rtl;margin-left:auto"><tr><td style="width:100px"></td></tr></table>
</div>
<div class="cb rtl">
  <table id="t5" style="margin:0 auto"><tr><td style="width:100px"></td></tr></table>
</div>
<div class="cb rtl">
  <div id="f1" style="display:flex;width:100px;height:20px"></div>
</div>
<div class="cb rtl" style="display:flex">
  <div id="f2" style="width:100px;height:20px"></div>
</div>
<div class="cb rtl" style="position:relative;height:20px">
  <div id="a1" style="position:absolute;width:100px;height:20px"></div>
</div>
<div class="cb rtl">
  <div id="m1" style="width:100px;height:20px;margin-inline-start:30px"></div>
</div>
<div class="cb">
  <table id="t6" style="direction:rtl;width:300px"><tr><td id="t6c1" style="width:100px"></td><td></td></tr></table>
</div>
<div class="cb">
  <table id="t7" style="direction:rtl;width:100%"><tr><td style="width:100px"></td><td id="t7c2" style="width:60px"></td></tr></table>
</div>

<!-- dir="rtl" attribute settles before logical properties -->
<div class="cb" dir="rtl">
  <div id="dir_mis" style="width:100px;height:20px;margin-inline-start:30px"></div>
</div>
<div class="cb">
  <div id="dir_self" dir="rtl" style="width:100px;height:20px;margin-inline-start:30px"></div>
</div>

<!-- over-constrained margin-left in RTL block / flex / grid / table -->
<div class="cb rtl">
  <div id="blk_ml" style="width:100px;height:20px;margin-left:40px"></div>
  <div id="flx_ml" style="display:flex;width:100px;height:20px;margin-left:40px"></div>
  <div id="grd_ml" style="display:grid;width:100px;height:20px;margin-left:40px"></div>
  <table id="tbl_ml" style="width:100px;margin-left:40px"><tr><td style="width:100px"></td></tr></table>
</div>

<!-- flex & grid RTL main/inline axes, column flex, span, justify, caption -->
<div class="cb rtl" style="display:flex;flex-direction:row-reverse">
  <div id="frr1" style="width:100px;height:20px"></div>
  <div id="frr2" style="width:60px;height:20px"></div>
</div>
<div class="cb rtl" style="display:flex;justify-content:center">
  <div id="fc1" style="width:100px;height:20px"></div>
  <div id="fc2" style="width:60px;height:20px"></div>
</div>
<div class="cb rtl" style="display:flex;justify-content:space-between">
  <div id="fsb1" style="width:100px;height:20px"></div>
  <div id="fsb2" style="width:60px;height:20px"></div>
</div>
<div class="cb rtl" style="display:flex;flex-direction:column;width:300px">
  <div id="fcol" style="height:20px"></div>
</div>
<div class="cb rtl" style="display:grid;grid-template-columns:100px 60px">
  <div id="g1" style="height:20px"></div>
  <div id="g2" style="height:20px"></div>
</div>
<div class="cb rtl" style="display:grid;grid-template-columns:80px 80px;justify-content:space-between">
  <div id="gsb1" style="height:20px"></div>
  <div id="gsb2" style="height:20px"></div>
</div>
<div class="cb rtl" style="display:grid;grid-template-columns:80px 80px 80px">
  <div id="gspan" style="grid-column:span 2;height:20px"></div>
</div>
<div class="cb rtl">
  <table id="tcap"><caption id="cap" style="height:18px">c</caption><tr><td id="tc_a" style="width:120px"></td><td id="tc_b" style="width:80px"></td></tr></table>
</div>
<div class="cb rtl" style="height:60px">
  <div id="rel" style="position:relative;width:330px;height:60px;padding:15px 30px;box-sizing:border-box">
    <div id="abs" style="position:absolute;width:80px;height:20px"></div>
  </div>
</div>

<!-- inline-table CSSOM blockification + RTL atomic inlines after text -->
<div class="cb">
  <div id="disp_inl" style="display:inline-table"></div>
  <div id="disp_flt" style="display:inline-table;float:left"></div>
  <div id="disp_abs" style="display:inline-table;position:absolute"></div>
</div>
<div class="cb rtl">hello <span id="tinl" style="display:inline-table;width:80px;height:20px"></span></div>
<div class="cb rtl">hello <span id="ib" style="display:inline-block;width:80px;height:20px"></span></div>
<div class="cb rtl">hello <span id="ifx" style="display:inline-flex;width:80px;height:20px"></span></div>
<div class="cb rtl">שלום <span id="heb_ib" style="display:inline-block;width:80px;height:20px"></span></div>
<div class="cb rtl"><span>hello </span><span id="sp_ib" style="display:inline-block;width:80px;height:20px"></span></div>
<div class="cb rtl" style="font-size:0;line-height:20px"><i id="bi1" style="display:inline-block;width:10px;height:10px"></i><i id="bi2" style="display:inline-block;width:20px;height:10px"></i><i id="bi3" style="display:inline-block;width:30px;height:10px"></i></div>
)HTML";

    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var errs = [];
        function rect(id) {
            return document.getElementById(id).getBoundingClientRect();
        }
        function checkBox(id, x, w, h, tol) {
            var r = rect(id);
            var t = tol || 0.02;
            if (Math.abs(r.left - x) > t) errs.push(id + '.left=' + r.left + ' expected ' + x);
            if (w !== null && Math.abs(r.width - w) > t) errs.push(id + '.width=' + r.width + ' expected ' + w);
            if (h !== null && Math.abs(r.height - h) > t) errs.push(id + '.height=' + r.height + ' expected ' + h);
        }
        function checkDisp(id, exp) {
            var d = getComputedStyle(document.getElementById(id)).display;
            if (d !== exp) errs.push(id + '.display=' + d + ' expected ' + exp);
        }

        // 1..12 from docs/tasks/947
        checkBox('t1',   240, 160, 20);
        checkBox('t1c1', 300, 100, 20);
        checkBox('t2',   240, 160, 20);
        checkBox('t2c1', 300, 100, 20);
        checkBox('t3c1', 240, 100, 20);
        checkBox('t4',   300, 100, 20);
        checkBox('t5',   150, 100, 20);
        checkBox('f1',   300, 100, 20);
        checkBox('f2',   300, 100, 20);
        checkBox('a1',   300, 100, 20);
        checkBox('m1',   270, 100, 20);
        checkBox('t6c1', 200, 100, 20);
        checkBox('t7c2',   0, 150, 20);

        checkBox('dir_mis',  270, 100, 20);
        checkBox('dir_self',   0, 100, 20);
        if (getComputedStyle(document.getElementById('dir_self')).marginRight !== '30px') {
            errs.push('dir_self.marginRight=' + getComputedStyle(document.getElementById('dir_self')).marginRight);
        }
        checkBox('blk_ml',  300, 100, 20);
        checkBox('flx_ml',  300, 100, 20);
        checkBox('grd_ml',  300, 100, 20);
        checkBox('tbl_ml',  300, 100, 20);

        checkBox('frr1',   0, 100, 20);
        checkBox('frr2', 100,  60, 20);
        checkBox('fc1',  180, 100, 20);
        checkBox('fc2',  120,  60, 20);
        checkBox('fsb1', 300, 100, 20);
        checkBox('fsb2',   0,  60, 20);
        checkBox('fcol',   0, 300, 20);

        checkBox('g1',   300, 100, 20);
        checkBox('g2',   240,  60, 20);
        checkBox('gsb1', 320,  80, 20);
        checkBox('gsb2',   0,  80, 20);
        checkBox('gspan', 240, 160, 20);

        checkBox('tcap', 200, 200, 38);
        checkBox('cap',  200, 200, 18);
        checkBox('tc_a', 280, 120, 20);
        checkBox('tc_b', 200,  80, 20);
        checkBox('rel',   70, 330, 60);
        checkBox('abs',  290,  80, 20);

        checkDisp('disp_inl', 'inline-table');
        checkDisp('disp_flt', 'table');
        checkDisp('disp_abs', 'table');

        checkBox('tinl',   262.19, 80, 20, 0.05);
        checkBox('ib',     262.19, 80, 20, 0.05);
        checkBox('ifx',    262.19, 80, 20, 0.05);
        checkBox('heb_ib', 274.95, 80, 20, 0.05);
        checkBox('sp_ib',  262.19, 80, 20, 0.05);
        checkBox('bi1',    390,    10, 10);
        checkBox('bi2',    370,    20, 10);
        checkBox('bi3',    340,    30, 10);

        window.__errs = errs.join('\n');
    )JS");

    const std::string errs = js.eval("window.__errs").to_string();
    if (!errs.empty()) std::cerr << errs << "\n";
    assert(errs.empty());
}
