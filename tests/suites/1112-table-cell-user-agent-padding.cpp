// Phase 1112: HTML table-cell padding is a presentational hint. These box
// sizes and computed values were measured in Chromium 158.
TEST(table_cell_padding_participates_in_layout_and_cascade) {
    using namespace litebird;
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        document.body.style.margin='0';
        document.body.innerHTML = '<table id="t" style="border-spacing:2px"><tr><td id="c"><i style="display:block;width:20px;height:10px"></i></td></tr></table>';
        var t=document.getElementById('t'), c=document.getElementById('c');
        function result() {
            var a=c.getBoundingClientRect(), b=t.getBoundingClientRect();
            return [getComputedStyle(c).paddingTop,a.width,a.height,b.width,b.height].join('|');
        }
    )JS");
    assert(js.eval("result()").to_string() == "1px|22|12|26|16");
    js.eval("t.setAttribute('cellpadding','4')");
    assert(js.eval("result()").to_string() == "4px|28|18|32|22");
    js.eval("c.style.padding='0'");
    assert(js.eval("result()").to_string() == "0px|20|10|24|14");
    js.eval("c.style.padding='revert'");
    assert(js.eval("result()").to_string() == "0px|20|10|24|14");
    js.eval("c.style.padding='revert-layer'");
    assert(js.eval("result()").to_string() == "4px|28|18|32|22");
    js.eval("c.style.padding='';t.setAttribute('cellpadding','bad')");
    assert(js.eval("result()").to_string() == "0px|20|10|24|14");
    js.eval("t.setAttribute('cellpadding','2.5')");
    assert(js.eval("result()").to_string() == "2px|24|14|28|18");
    js.eval("t.removeAttribute('cellpadding');t.style.borderCollapse='collapse';c.style.border='1px solid black'");
    assert(js.eval("result()").to_string() == "1px|23|13|24|14");
    js.eval("c.style.border='2px solid black'");
    assert(js.eval("result()").to_string() == "1px|24|14|26|16");
    js.eval("t.style.borderCollapse='separate';t.setAttribute('cellpadding','0');c.style.cssText='box-sizing:border-box;width:20px;border:2px solid'");
    // The grid respects the content floor; the cell's own width remains a
    // pre-existing difference (20px here against Chromium's 24px).
    assert(js.eval("result()").to_string() == "0px|20|14|28|18");
    js.eval(R"JS(
        c.style.cssText='padding:revert-layer';
        var sheet=document.createElement('style');
        sheet.textContent='#c { padding: 3px }';
        document.head.appendChild(sheet);
    )JS");
    assert(js.eval("result()").to_string() == "3px|26|16|30|20");
    js.eval("c.style.padding='revert'");
    assert(js.eval("result()").to_string() == "0px|20|10|24|14");
    js.eval("sheet.textContent='';c.style.padding='';t.setAttribute('cellpadding','65536')");
    assert(js.eval("getComputedStyle(c).paddingTop").to_string() == "65535px");
    js.eval("t.setAttribute('cellpadding','2147483648')");
    assert(js.eval("getComputedStyle(c).paddingTop").to_string() == "0px");

    // A winning variable declaration that cannot be computed resets to the
    // initial padding; it must not uncover the lower-priority HTML hint.
    js.eval("t.setAttribute('cellpadding','5');sheet.textContent='#c { padding:var(--missing) }'");
    assert(js.eval("result()").to_string() == "0px|20|10|24|14");
    js.eval("sheet.textContent='#c { padding-left:var(--missing) }'");
    assert(js.eval("result()").to_string() == "5px|25|20|29|24");
    js.eval("sheet.textContent='#c { padding:var(--missing) }';t.removeAttribute('cellpadding')");
    assert(js.eval("result()").to_string() == "0px|20|10|24|14");
    js.eval("sheet.textContent='#c { padding:var(--missing, 3px) }'");
    assert(js.eval("result()").to_string() == "3px|26|16|30|20");
    js.eval("sheet.textContent='#c { padding:var(--missing) 3px }'");
    assert(js.eval("result().split(\"|\").slice(1).join(\"|\")").to_string() == "20|10|24|14");

    // Collapsed borders are rounded to CSS pixels before taking their half.
    js.eval("sheet.textContent='';t.style.borderCollapse='collapse';c.style.border='1.5px solid black'");
    assert(js.eval("result()").to_string() == "1px|23|13|24|14");
    assert(js.eval("c.firstChild.getBoundingClientRect().left-c.getBoundingClientRect().left").to_string() == "1.5");
    js.eval("c.style.border='';t.style.border='1.5px solid black'");
    assert(js.eval("result()").to_string() == "1px|23|13|24|14");
    assert(js.eval("c.firstChild.getBoundingClientRect().left-c.getBoundingClientRect().left").to_string() == "1.5");
    js.eval("t.style.border='';t.setAttribute('cellpadding','0');c.style.border='0.5px solid black'");
    assert(js.eval("result()").to_string() == "0px|21|11|22|12");
    assert(js.eval("c.firstChild.getBoundingClientRect().left-c.getBoundingClientRect().left").to_string() == "0.5");

    // Lander's second trial: a bottom caption lies beyond the outside half of
    // a collapsed 3px border. A border=1/cellspacing=0 table also has both
    // table and cell borders; applying the cell padding without those hints
    // makes the following block accidentally 2px too low.
    js.eval(R"JS(
        document.head.innerHTML = '<style>html,body{margin:0;padding:0;font:16px/20px monospace}</style>';
        document.body.innerHTML = '<div id="host"></div>';
        var host = document.getElementById('host');
        function tableCase(markup) {
            host.innerHTML = markup + '<div id="after"></div>';
            var table=host.querySelector('table'), cell=table.querySelector('td');
            var caption=table.querySelector('caption');
            return [table.getBoundingClientRect().height,
                document.getElementById('after').getBoundingClientRect().top-host.getBoundingClientRect().top,
                caption ? caption.getBoundingClientRect().top-table.getBoundingClientRect().top : '-',
                cell ? getComputedStyle(cell).paddingTop : '-', getComputedStyle(table).borderSpacing,
                cell ? getComputedStyle(cell).borderTopWidth : '-'].join('|');
        }
    )JS");
    assert(js.eval(R"JS(tableCase('<table style="border-collapse:collapse;border:3px solid"><caption style="caption-side:bottom">c</caption><tr><td style="padding:0">x</td></tr></table>'))JS").to_string() == "46|46|26|0px|2px|0px");
    assert(js.eval(R"JS(tableCase('<table border="1" cellspacing="0"><tr><td>x</td></tr><tr></tr></table>'))JS").to_string() == "26|26|-|1px|0px|1px");
    // Author declarations override the hints; revert removes a cell border.
    assert(js.eval(R"JS(tableCase('<table border="1" cellspacing="0" style="border-spacing:4px"><tr><td style="border:0">x</td></tr></table>'))JS").to_string() == "32|32|-|1px|4px|0px");
    assert(js.eval(R"JS(tableCase('<table border="2" cellspacing="0"><tr><td style="border:revert">x</td></tr><tr></tr></table>'))JS").to_string() == "26|26|-|1px|0px|0px");
    assert(js.eval(R"JS(tableCase('<table border="2" cellspacing="0" style="all:revert-layer"><tr><td style="border:0">x</td></tr><tr></tr></table>'))JS").to_string() == "26|26|-|1px|0px|0px");
    assert(js.eval(R"JS(tableCase('<table border="2" cellspacing="0"><tr><td style="border-style:revert">x</td></tr><tr></tr></table>'))JS").to_string() == "26|26|-|1px|0px|0px");
    assert(js.eval(R"JS(tableCase('<table rules="all" border="2"><tr></tr></table>'))JS").to_string() == "0|0|-|-|2px|-");
    assert(js.eval(R"JS(tableCase('<table rules="all" border="2"><tr><td>x</td></tr><tr></tr></table>'))JS").to_string() == "25.5|25.5|-|1px|2px|1px");
}
