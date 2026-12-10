// Phase 960, finding 960: under CSS 2.1 table auto layout, a caption that
// sets a wider table width also widens the column grid. The added width is
// shared in proportion to the columns' existing widths, and source order still
// follows the table's direction, including a cell spanning both columns.
TEST(an_explicit_caption_width_expands_the_table_grid) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        document.body.style.margin = '0';
        document.body.innerHTML =
            '<table id="rtl-table" dir="rtl" style="border-collapse:separate;border-spacing:2px;margin:0">' +
              '<caption id="rtl-caption" style="width:200px;height:10px;padding:0;border:0;margin:0"></caption>' +
              '<tr><td id="rtl-first" style="width:50px;height:10px;padding:0;border:0"></td>' +
              '<td id="rtl-second" style="width:50px;height:10px;padding:0;border:0"></td></tr>' +
              '<tr><td id="rtl-span" colspan="2" style="height:10px;padding:0;border:0"></td></tr>' +
            '</table>' +
            '<table id="ltr-table" dir="ltr" style="border-collapse:separate;border-spacing:2px;margin:0">' +
              '<caption id="ltr-caption" style="caption-side:bottom;width:200px;height:10px;padding:0;border:0;margin:0"></caption>' +
              '<tr><td id="ltr-first" style="width:50px;height:10px;padding:0;border:0"></td>' +
              '<td id="ltr-second" style="width:50px;height:10px;padding:0;border:0"></td></tr>' +
              '<tr><td id="ltr-span" colspan="2" style="height:10px;padding:0;border:0"></td></tr>' +
            '</table>' +
            '<table id="unequal-table" dir="rtl" style="border-collapse:separate;border-spacing:2px;margin:0">' +
              '<caption id="unequal-caption" style="width:200px;height:10px;padding:0;border:0;margin:0"></caption>' +
              '<tr><td id="unequal-first" style="width:20px;height:10px;padding:0;border:0"></td>' +
              '<td id="unequal-second" style="width:60px;height:10px;padding:0;border:0"></td>' +
              '<td id="unequal-third" style="width:60px;height:10px;padding:0;border:0"></td></tr>' +
            '</table>' +
            '<table id="fixed-table" dir="ltr" style="table-layout:fixed;width:100px;border-collapse:separate;border-spacing:2px;margin:0">' +
              '<caption id="fixed-caption" style="width:200px;height:10px;padding:0;border:0;margin:0"></caption>' +
              '<tr><td id="fixed-first" style="width:50px;height:10px;padding:0;border:0"></td>' +
              '<td id="fixed-second" style="width:50px;height:10px;padding:0;border:0"></td></tr>' +
            '</table>';

        var failures = [];
        function eq(name, actual, expected) {
            if (Math.abs(actual - expected) > 0.02) {
                failures.push(name + ': got ' + actual + ', expected ' + expected);
            }
        }
        function rect(id) {
            return document.getElementById(id).getBoundingClientRect();
        }

        // In Chromium, a 200px caption makes the two-column grid 200px wide:
        // 6px of outside/inter-column spacing and two 97px columns. RTL keeps
        // source-first on the right; LTR keeps it on the left. The spanning
        // cell covers both columns and the gap between them.
        eq('RTL table grid width', rect('rtl-table').width, 200);
        eq('RTL caption width', rect('rtl-caption').width, 200);
        eq('RTL first column width', rect('rtl-first').width, 97);
        eq('RTL second column width', rect('rtl-second').width, 97);
        eq('RTL source-first cell starts at the right', rect('rtl-first').left, 101);
        eq('RTL source-second cell starts at the left', rect('rtl-second').left, 2);
        eq('RTL spanning cell width', rect('rtl-span').width, 196);
        eq('RTL spanning cell starts at the left', rect('rtl-span').left, 2);

        eq('LTR table grid width', rect('ltr-table').width, 200);
        eq('LTR caption width', rect('ltr-caption').width, 200);
        eq('LTR first column width', rect('ltr-first').width, 97);
        eq('LTR second column width', rect('ltr-second').width, 97);
        eq('LTR source-first cell starts at the left', rect('ltr-first').left, 2);
        eq('LTR source-second cell starts at the right', rect('ltr-second').left, 101);
        eq('LTR spanning cell width', rect('ltr-span').width, 196);
        eq('LTR spanning cell starts at the left', rect('ltr-span').left, 2);

        // A non-uniform grid grows in proportion to its existing 20:60:60
        // column widths rather than receiving an equal number of pixels each.
        eq('unequal RTL grid width', rect('unequal-table').width, 200);
        eq('unequal first column width', rect('unequal-first').width, 27.429);
        eq('unequal second column width', rect('unequal-second').width, 82.286);
        eq('unequal third column width', rect('unequal-third').width, 82.286);
        eq('unequal source-first column remains at the right', rect('unequal-first').left, 170.571);
        eq('unequal source-second column remains in the middle', rect('unequal-second').left, 86.286);
        eq('unequal source-third column remains at the left', rect('unequal-third').left, 2);

        // Fixed layout is a preservation control, not a browser-parity case:
        // its grid keeps the existing 50px assigned columns even though the
        // wrapper grows to the 200px caption. The automatic-only reference
        // page avoids turning this separate fixed-layout difference into debt.
        eq('fixed table wrapper follows caption', rect('fixed-table').width, 200);
        eq('fixed caption width', rect('fixed-caption').width, 200);
        eq('fixed first column keeps its assigned width', rect('fixed-first').width, 50);
        eq('fixed second column keeps its assigned width', rect('fixed-second').width, 50);
        eq('fixed source-first cell stays at the left', rect('fixed-first').left, 2);
        eq('fixed source-second cell stays after the first', rect('fixed-second').left, 54);

        window.__failures = failures.join('\n');
    )JS");

    const std::string failures = js.eval("window.__failures").to_string();
    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());
}
