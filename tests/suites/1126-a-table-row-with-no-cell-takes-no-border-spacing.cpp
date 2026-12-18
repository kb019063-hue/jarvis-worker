// Phase 1126, finding 1126: a table whose rows hold no cells and whose
// columns have no width materializes zero grid columns, so border-spacing is
// neither added horizontally nor vertically around cell-less rows.
//
// Verified against Chromium 158.0.0 (`build/reference`) with
// `body { margin: 0; font: 16px/20px monospace }`:
// - `<table><tr></tr></table>` with the UA 2px border-spacing is `0 x 0`
//   (`offsetHeight` 0, first row at `0, 0` of `0 x 0`, computed height `0px`).
// - With `border-spacing: 5px`, multiple empty `<tr>`s, or empty `<tr>`s in
//   `<thead>`/`<tbody>`/`<tfoot>`, it stays `0 x 0`; with `padding: 4px` it is
//   `8 x 8` (`content-box` computed height `0px`, `border-box` `8px`), row at
//   `4, 4`; with `width: 200px; border-spacing: 5px` (automatic or fixed) it is
//   `200 x 0`, row at `0, 0` of `200 x 0`.
// - A `<col>` or childless `<colgroup>` with a positive CSS or HTML `width`
//   (or any `<col>` under `table-layout: fixed` with a definite table width)
//   materializes its columns, so `<col style="width: 80px"><tr></tr>` with
//   `border-spacing: 5px` is `90 x 10`, row at `5, 5` of `80 x 0`, while
//   `<col>` with `width: auto`, `style="width: 0"`, or `width="0"` in
//   automatic layout leaves zero columns (`0 x 0`).
// - In `table-layout: fixed; width: 100px`, specified `<col>`/`<colgroup>`
//   columns scale up to fill the table's available width (`100 x 4`, row
//   `2, 2` of `96 x 0`); in automatic `width: 0`, `<col>`/`<colgroup>` widths
//   do not widen an empty column past `width: 0` (`4 x 4`, row `2, 2` of
//   `0 x 0`).
// - A row-less row group in a row-less table takes the table's content width
//   (`0` when `width: auto`, `100` when `width: 100px`), and a collapsed table
//   with an extra `<col>` column that holds no cell still resolves its top and
//   bottom outer borders across the occupied columns (`offsetHeight` 28).
TEST(a_table_row_with_no_cell_takes_no_border_spacing) {
    using namespace litebird;

    TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    page.load(R"HTML(<!doctype html>
<style>
  body { margin: 0; font: 16px/20px monospace; }
  .w { width: 300px; }
  td.box, th.box { padding: 0; }
  .b { width: 20px; height: 20px; }
</style>
<div class="w"><table id="ua-empty-tr"><tr></tr></table></div>
<div class="w"><table id="s5-empty-tr" style="border-spacing: 5px"><tr></tr></table></div>
<div class="w"><table id="s7-11-empty-tr" style="border-spacing: 7px 11px"><tr></tr></table></div>
<div class="w"><table id="three-empty-trs" style="border-spacing: 5px"><tr></tr><tr></tr><tr></tr></table></div>
<div class="w"><table id="groups-empty-trs" style="border-spacing: 5px"><thead><tr></tr></thead><tbody><tr></tr><tr></tr></tbody><tfoot><tr></tr></tfoot></table></div>
<div class="w"><div id="css-empty-row" style="display: table; border-spacing: 5px"><div id="css-r0" style="display: table-row"></div></div></div>
<div class="w"><table id="pad4-cbox" style="box-sizing: content-box; padding: 4px"><tr></tr></table></div>
<div class="w"><table id="pad4-bbox" style="box-sizing: border-box; padding: 4px"><tr></tr></table></div>
<div class="w"><table id="border3" style="border: 3px solid"><tr></tr></table></div>
<div class="w"><table id="h10-bbox-pad4" style="height: 10px; box-sizing: border-box; padding: 4px"><tr></tr></table></div>
<div class="w"><table id="w200" style="width: 200px; border-spacing: 5px"><tr></tr></table></div>
<div class="w"><table id="fixed-w200" style="table-layout: fixed; width: 200px; border-spacing: 5px"><tr></tr></table></div>
<div class="w"><table id="top-cap" style="border-spacing: 5px"><caption style="width: 60px"><div style="height: 20px"></div></caption><tr></tr></table></div>
<div class="w"><table id="col-auto" style="border-spacing: 5px"><colgroup><col></colgroup><tr></tr></table></div>
<div class="w"><table id="col-w0" style="border-spacing: 5px"><colgroup><col style="width: 0"></colgroup><tr></tr></table></div>
<div class="w"><table id="col-attr-w0"><col width="0"><tr></tr></table></div>
<div class="w"><table id="col-attr-w40"><col width="40"><tr></tr></table></div>
<div class="w"><table id="col-w80" style="border-spacing: 5px"><colgroup><col style="width: 80px"></colgroup><tr></tr></table></div>
<div class="w"><table id="colgroup-span2-w40" style="border-spacing: 5px"><colgroup span="2" style="width: 40px"></colgroup><tr></tr></table></div>
<div class="w"><table id="fixed-w200-col" style="table-layout: fixed; width: 200px; border-spacing: 5px"><col><tr></tr></table></div>
<div class="w"><table id="fixed-w100-cg30" style="table-layout: fixed; width: 100px"><colgroup style="width: 30px"></colgroup><tr></tr></table></div>
<div class="w"><table id="fixed-w100-col30" style="table-layout: fixed; width: 100px"><col style="width: 30px"><tr></tr></table></div>
<div class="w"><table id="w0-cg30" style="width: 0"><colgroup style="width: 30px"></colgroup><tr></tr></table></div>
<div class="w"><table id="w0-col30" style="width: 0"><col style="width: 30px"><tr></tr></table></div>
<div class="w"><table id="ctrl-before" style="border-spacing: 5px"><tr></tr><tr><td class="box"><div class="b"></div></td></tr></table></div>
<div class="w"><table id="ctrl-between" style="border-spacing: 5px"><tr><td class="box"><div class="b"></div></td></tr><tr></tr><tr><td class="box"><div class="b"></div></td></tr></table></div>
<div class="w"><table id="ctrl-empty-tbody" style="border-spacing: 5px"><thead><tr><td class="box"><div class="b"></div></td></tr></thead><tbody id="empty-mid-tbody"></tbody><tfoot><tr><td class="box"><div class="b"></div></td></tr></tfoot></table></div>
<div class="w"><table id="plain-empty-tbody-table"><tbody id="plain-empty-tbody"></tbody></table></div>
<div class="w"><table id="lone-empty-tbody-table" style="padding: 4px; border-spacing: 5px"><tbody id="lone-empty-tbody"></tbody></table></div>
<div class="w"><table id="sized-empty-tbody-table" style="width: 100px"><tbody id="sized-empty-tbody"></tbody></table></div>
<div class="w" id="collapsed-two-cols-wrap"><table id="collapsed-two-cols" style="border-collapse: collapse; border: 3px solid"><col style="width: 30px"><col style="width: 30px"><tr><td>x</td></tr></table><div id="after-collapsed-two-cols" style="height: 7px"></div></div>
</body></html>)HTML");

    auto num = [&page](const std::string& expr) {
        return static_cast<float>(page.js.eval(expr).to_number());
    };
    auto str = [&page](const std::string& expr) {
        return page.js.eval(expr).to_string();
    };
    auto assert_near = [](float got, float want, const char* what) {
        if (got < want - 0.01f || got > want + 0.01f) {
            std::cerr << what << ": got " << got << ", want " << want << "\n";
            assert(false);
        }
    };
    auto check_table = [&](const char* id, float w, float h, const char* cs_h,
                           float r0_x, float r0_y, float r0_w, float r0_h) {
        const std::string base = "document.getElementById('" + std::string(id) + "')";
        assert_near(num(base + ".offsetWidth"), w, id);
        assert_near(num(base + ".offsetHeight"), h, id);
        assert_near(num(base + ".getBoundingClientRect().width"), w, id);
        assert_near(num(base + ".getBoundingClientRect().height"), h, id);
        assert(str("getComputedStyle(" + base + ").height") == cs_h);
        const std::string row_expr =
            "(function(){ var t = " + base + ", r = t.querySelector('tr') || t.firstElementChild;"
            " var tb = t.getBoundingClientRect(), rb = r.getBoundingClientRect();"
            " return [rb.left - tb.left, rb.top - tb.top, rb.width, rb.height]; })()";
        assert_near(num(row_expr + "[0]"), r0_x, id);
        assert_near(num(row_expr + "[1]"), r0_y, id);
        assert_near(num(row_expr + "[2]"), r0_w, id);
        assert_near(num(row_expr + "[3]"), r0_h, id);
    };

    // Column-less tables with empty rows take zero border-spacing.
    check_table("ua-empty-tr", 0, 0, "0px", 0, 0, 0, 0);
    check_table("s5-empty-tr", 0, 0, "0px", 0, 0, 0, 0);
    check_table("s7-11-empty-tr", 0, 0, "0px", 0, 0, 0, 0);
    check_table("three-empty-trs", 0, 0, "0px", 0, 0, 0, 0);
    check_table("groups-empty-trs", 0, 0, "0px", 0, 0, 0, 0);
    check_table("css-empty-row", 0, 0, "0px", 0, 0, 0, 0);

    // Padding, border, border-box height floor, explicit width, and captions.
    check_table("pad4-cbox", 8, 8, "0px", 4, 4, 0, 0);
    check_table("pad4-bbox", 8, 8, "8px", 4, 4, 0, 0);
    check_table("border3", 6, 6, "6px", 3, 3, 0, 0);
    check_table("h10-bbox-pad4", 8, 10, "10px", 4, 4, 0, 0);
    check_table("w200", 200, 0, "0px", 0, 0, 200, 0);
    check_table("fixed-w200", 200, 0, "0px", 0, 0, 200, 0);
    assert_near(num("document.getElementById('top-cap').offsetHeight"), 20, "top-cap height");
    assert_near(num("(function(){ var t = document.getElementById('top-cap');"
                    " return t.querySelector('tr').getBoundingClientRect().top - t.getBoundingClientRect().top; })()"),
                20, "top-cap row top");

    // Column materialization from <col> and <colgroup>, including HTML width=""
    // attributes, fixed-layout surplus distribution, and automatic width: 0.
    check_table("col-auto", 0, 0, "0px", 0, 0, 0, 0);
    check_table("col-w0", 0, 0, "0px", 0, 0, 0, 0);
    check_table("col-attr-w0", 0, 0, "0px", 0, 0, 0, 0);
    assert_near(num("document.getElementById('col-attr-w40').offsetHeight"), 4, "col-attr-w40 height");
    check_table("col-w80", 90, 10, "10px", 5, 5, 80, 0);
    check_table("colgroup-span2-w40", 95, 10, "10px", 5, 5, 85, 0);
    check_table("fixed-w200-col", 200, 10, "10px", 5, 5, 190, 0);
    check_table("fixed-w100-cg30", 100, 4, "4px", 2, 2, 96, 0);
    check_table("fixed-w100-col30", 100, 4, "4px", 2, 2, 96, 0);
    check_table("w0-cg30", 4, 4, "4px", 2, 2, 0, 0);
    check_table("w0-col30", 4, 4, "4px", 2, 2, 0, 0);

    // Controls: tables with columns keep border-spacing around empty rows,
    // row-less row groups sit at the prior row's bottom or match the row-less
    // table's own content width, and a collapsed table with an extra <col>
    // column resolves top and bottom outer edges across its occupied columns.
    check_table("ctrl-before", 30, 35, "35px", 5, 5, 20, 0);
    assert_near(num("(function(){ var t = document.getElementById('ctrl-before');"
                    " return t.querySelectorAll('tr')[1].getBoundingClientRect().top - t.getBoundingClientRect().top; })()"),
                10, "ctrl-before second row top");
    assert_near(num("document.getElementById('ctrl-between').offsetHeight"), 60, "ctrl-between height");
    assert_near(num("(function(){ var t = document.getElementById('ctrl-between');"
                    " return t.querySelectorAll('tr')[1].getBoundingClientRect().top - t.getBoundingClientRect().top; })()"),
                30, "ctrl-between middle empty row top");
    assert_near(num("document.getElementById('ctrl-empty-tbody').offsetHeight"), 55, "ctrl-empty-tbody height");
    assert_near(num("(function(){ var t = document.getElementById('ctrl-empty-tbody');"
                    " var b = document.getElementById('empty-mid-tbody');"
                    " return b.getBoundingClientRect().top - t.getBoundingClientRect().top; })()"),
                25, "ctrl-empty-tbody y");

    assert_near(num("document.getElementById('plain-empty-tbody-table').offsetWidth"), 0, "plain-empty-tbody-table width");
    assert_near(num("document.getElementById('plain-empty-tbody').getBoundingClientRect().width"), 0, "plain-empty-tbody width");
    assert_near(num("document.getElementById('lone-empty-tbody-table').offsetWidth"), 8, "lone-empty-tbody-table width");
    assert_near(num("document.getElementById('lone-empty-tbody-table').offsetHeight"), 8, "lone-empty-tbody-table height");
    assert_near(num("(function(){ var t = document.getElementById('lone-empty-tbody-table');"
                    " var b = document.getElementById('lone-empty-tbody');"
                    " return b.getBoundingClientRect().left - t.getBoundingClientRect().left; })()"),
                4, "lone-empty-tbody x");
    assert_near(num("(function(){ var t = document.getElementById('lone-empty-tbody-table');"
                    " var b = document.getElementById('lone-empty-tbody');"
                    " return b.getBoundingClientRect().top - t.getBoundingClientRect().top; })()"),
                4, "lone-empty-tbody y");
    assert_near(num("document.getElementById('lone-empty-tbody').getBoundingClientRect().width"), 0, "lone-empty-tbody width");
    assert_near(num("document.getElementById('lone-empty-tbody').getBoundingClientRect().height"), 0, "lone-empty-tbody height");
    assert_near(num("document.getElementById('sized-empty-tbody-table').offsetWidth"), 100, "sized-empty-tbody-table width");
    assert_near(num("document.getElementById('sized-empty-tbody').getBoundingClientRect().width"), 100, "sized-empty-tbody width");

    assert_near(num("document.getElementById('collapsed-two-cols').offsetHeight"), 28, "collapsed-two-cols height");
    assert_near(num("(function(){ var w = document.getElementById('collapsed-two-cols-wrap');"
                    " var a = document.getElementById('after-collapsed-two-cols');"
                    " return a.getBoundingClientRect().top - w.getBoundingClientRect().top; })()"),
                28, "after-collapsed-two-cols top");
}
